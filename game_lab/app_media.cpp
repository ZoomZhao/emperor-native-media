#include "app_media.hpp"
#include <stdexcept>
#include "asset_bytes.hpp"
#include "movie_session.hpp"
#include "../stream_lab/movie_io.hpp"
#include <cstring>
#include <algorithm>

namespace game_lab {
void AppMedia::setStatus(PlaybackState state, const char* message) {
    status_ = {state, message};
    if (statusChanged_) {
        // Both copies survive a callback that changes status or unregisters itself.
        const auto callback = statusChanged_;
        const PlaybackStatus snapshot = status_;
        callback(snapshot);
    }
}
DecodedImage AppMedia::jpeg(const std::string& relative) const {
    const auto path = resourcePath(relative);
    return path.empty() ? DecodedImage{} : loadJPEG(path);
}
Raw555Image AppMedia::raw555(const std::string& relative, uint32_t width, uint32_t height) const {
    const auto path = resourcePath(relative);
    return path.empty() ? Raw555Image{} : loadRaw555(path, width, height);
}
CityMap AppMedia::cityMap(const std::string& relative) const {
    const auto path = resourcePath(relative);
    return path.empty() ? CityMap{} : loadCityMap(path);
}
std::vector<std::string> AppMedia::originalMapFiles() const {
    std::vector<std::string> files;std::error_code error;
    for(std::filesystem::recursive_directory_iterator it(root_.configuredDirectory(),error),end;!error && it!=end;it.increment(error)) {
        if(!it->is_regular_file(error))continue;
        auto ext=it->path().extension().string();for(char& c:ext)if(c>='A' && c<='Z')c=char(c-'A'+'a');
        if(ext!=".map")continue;
        auto relative=it->path().lexically_relative(root_.configuredDirectory()).generic_string();
        if(!resourcePath(relative).empty())files.push_back(relative);
    }
    std::sort(files.begin(),files.end());return files;
}
OriginalMapResult AppMedia::originalMap(const std::string& relative) const {
    const auto path=resourcePath(relative);return path.empty()?OriginalMapResult{}:loadOriginalMapTerrain(path);
}
SG3Archive AppMedia::sg3(const std::string& relative) const {
    const auto path = resourcePath(relative);
    return path.empty() ? SG3Archive{} : loadSG3(path);
}
std::vector<std::string> AppMedia::sg3Packages() const {
    std::vector<std::string> result;
    std::error_code error;
    auto directory=std::filesystem::path(root_.configuredDirectory())/"DATA";
    for(std::filesystem::directory_iterator it(directory,error),end;!error && it!=end;it.increment(error)) {
        auto ext=it->path().extension().string();
        for(char& c:ext)if(c>='A' && c<='Z')c=char(c-'A'+'a');
        if(ext!=".sg3")continue;
        auto relative=(std::filesystem::path("DATA")/it->path().filename()).generic_string();
        if(!resourcePath(relative).empty())result.push_back(relative);
    }
    std::sort(result.begin(),result.end());return result;
}
SG3DecodeResult AppMedia::sprite(const SG3Archive& archive,size_t index,const std::string& companionRelative) const {
    // The internal file may be absent while this record has a valid external
    // dependency. A validated SG path fixes its parent inside the selected root.
    auto sgPath=std::filesystem::path(companionRelative);sgPath.replace_extension(".sg3");
    auto path=resourcePath(sgPath.generic_string());
    if(path.empty())return {};
    auto internal=std::filesystem::path(path);internal.replace_extension(".555");
    return decodeSG3Sprite(archive,index,internal.string());
}
DecodedImage AppMedia::sprite(const SG3Sprite& spriteRecord, const std::string& companionRelative) const {
    const auto path = resourcePath(companionRelative);
    return path.empty() ? DecodedImage{} : extractSprite(spriteRecord, path);
}
TextLoadResult AppMedia::textWithStatus(const std::string& relative) const {
    const auto path = resourcePath(relative);
    return path.empty() ? TextLoadResult{} : loadEmperorTextResult(path);
}
std::vector<std::string> AppMedia::text(const std::string& relative) const {
    return textWithStatus(relative).lines;
}
DecodedImage readMoviePosterBytes(const std::string& path, std::shared_ptr<stream_lab::OpenControl> control) {
    if (path.empty()) {
        throw std::runtime_error("missing poster or fixed first-frame layout mismatch");
    }
        stream_lab::MovieReader reader;
        reader.open(path, 0, control);
        video_lab::Frame frame;
        if (!reader.nextFrame(frame,control)) {
            throw std::runtime_error("missing poster or fixed first-frame layout mismatch");
        }
        if (frame.pts != 0) {
            throw std::runtime_error("missing poster or fixed first-frame layout mismatch");
        }
        const auto meta = reader.metadata();
        if (!meta.width || !meta.height || meta.stride < size_t(meta.width)*4 || meta.stride > 8u*1024u*1024u/meta.height) {
            throw std::runtime_error("missing poster or fixed first-frame layout mismatch");
        }
        if (frame.bgra.size() != meta.stride * meta.height) {
            throw std::runtime_error("missing poster or fixed first-frame layout mismatch");
        }
        DecodedImage image;
        image.width = meta.width;
        image.height = meta.height;
        image.pixelsBGRA.resize(size_t(image.width) * size_t(image.height));
        for (uint32_t y = 0; y < image.height; ++y) {
            const uint8_t* rowSrc = frame.bgra.data() + size_t(y) * meta.stride;
            uint8_t* rowDst = reinterpret_cast<uint8_t*>(image.pixelsBGRA.data()) + size_t(y) * size_t(image.width) * 4;
            std::memcpy(rowDst, rowSrc, size_t(image.width) * 4);
        }
        for (auto& pixel : image.pixelsBGRA) {
            pixel = (pixel & 0x00ffffffu) | 0xff000000u;
        }
        reader.close();
        return image;
}
DecodedImage AppMedia::moviePoster(const std::string& relative) const {
    try {return readMoviePosterBytes(resourcePath(relative));}
    catch (const std::exception&) {return {};}
}
std::unique_ptr<MovieSession> AppMedia::createMovieSession(const std::string& relative) const {
    auto session = std::make_unique<MovieSession>(root_);
    session->setAudioGain(policy_.gain());
    if (!relative.empty()) {
        session->openMovie(relative);
    }
    return session;
}
namespace {
// Header-only PCM16 RIFF/WAVE validation matching decodeWAV() without copying
// PCM samples into a throwaway vector.
bool validateWAVHeader(const std::vector<uint8_t>& bytes) {
    if (bytes.size() < 12 || bytes.size() > kMaxWavBytes ||
        std::memcmp(bytes.data(), "RIFF", 4) || std::memcmp(bytes.data() + 8, "WAVE", 4))
        return false;
    const uint32_t riffSize = detail::u32(bytes.data() + 4);
    if (riffSize < 4 || static_cast<uint64_t>(riffSize) + 8 != bytes.size()) return false;

    uint16_t channels = 0, bits = 0, align = 0;
    uint32_t rate = 0;
    size_t dataSize = 0;
    bool haveFormat = false, haveData = false;
    size_t cursor = 12;
    while (cursor < bytes.size()) {
        if (bytes.size() - cursor < 8) return false;
        const uint8_t* header = bytes.data() + cursor;
        const size_t length = detail::u32(header + 4);
        cursor += 8;
        if (length > bytes.size() - cursor) return false;
        const size_t pad = length & 1u;
        if (pad > bytes.size() - cursor - length) return false;
        const uint8_t* payload = bytes.data() + cursor;
        if (!std::memcmp(header, "fmt ", 4)) {
            if (haveFormat || length < 16 || detail::u16(payload) != 1) return false;
            if (length != 16 && (length < 18 || detail::u16(payload + 16) != length - 18))
                return false;
            channels = detail::u16(payload + 2);
            rate = detail::u32(payload + 4);
            const uint32_t byteRate = detail::u32(payload + 8);
            align = detail::u16(payload + 12);
            bits = detail::u16(payload + 14);
            if (channels < 1 || channels > 8 || rate < 8000 || rate > 192000 || bits != 16 ||
                align != channels * 2u || static_cast<uint64_t>(rate) * align != byteRate)
                return false;
            haveFormat = true;
        } else if (!std::memcmp(header, "data", 4)) {
            if (haveData) return false;
            dataSize = length;
            haveData = true;
        }
        cursor += length + pad;
    }
    return haveFormat && haveData && dataSize && dataSize % align == 0;
}
} // namespace

bool AppMedia::hasResource(const std::string& relative) const {
    if (relative.empty()) return false;
    auto it = resourceExistsCache_.find(relative);
    // A missing resource may be created later while the app is running (for
    // example after a user supplies an optional music pack). Cache only
    // successful resolutions so a transient miss cannot hide the resource for
    // the rest of the session.
    if (it != resourceExistsCache_.end() && it->second) return true;
    const bool exists = !resourcePath(relative).empty();
    if (exists) {
        if (resourceExistsCache_.size() < 256 || it != resourceExistsCache_.end())
            resourceExistsCache_[relative] = true;
    } else {
        resourceExistsCache_.erase(relative);
    }
    return exists;
}
bool AppMedia::anySfxPlaying() const {
    for (const auto& player : sfxPool_) {
        if (player && player->playing()) return true;
    }
    return false;
}
bool AppMedia::readAudio(const std::string& relative, bool wav, std::vector<uint8_t>& bytes) {
    const auto path = resourcePath(relative);
    if (path.empty() || !detail::readFile(path, wav ? kMaxWavBytes : kMaxAssetBytes, bytes) || bytes.empty()) {
        setStatus(PlaybackState::ResourceFailure, "音频资源不可读取或超出大小限制");
        return false;
    }
    if (wav && !validateWAVHeader(bytes)) {
        setStatus(PlaybackState::DecodeFailure, "音效不是受支持的完整 PCM16 WAV");
        return false;
    }
    return true;
}
const std::vector<uint8_t>* AppMedia::loadCachedSfx(const std::string& relative) {
    const auto evict = [&](const std::string& key) {
        const auto cached = sfxCache_.find(key);
        if (cached == sfxCache_.end()) return;
        sfxCacheBytes_ -= std::min(sfxCacheBytes_, cached->second.bytes.size());
        sfxCache_.erase(cached);
    };
    const auto path = resourcePath(relative);
    if (path.empty()) {
        // Cache entries are keyed by the validated relative name. This also
        // evicts a previously valid sound when the file is removed or becomes
        // inaccessible, keeping the byte accounting exact.
        evict(relative);
        setStatus(PlaybackState::ResourceFailure, "音频资源不可读取或超出大小限制");
        return nullptr;
    }
    std::error_code ec;
    const auto fileSize = std::filesystem::file_size(path, ec);
    const auto writeTime = ec ? std::filesystem::file_time_type{} : std::filesystem::last_write_time(path, ec);
    if (ec || fileSize == 0 || fileSize > kMaxWavBytes) {
        evict(relative);
        setStatus(PlaybackState::ResourceFailure, "音频资源不可读取或超出大小限制");
        return nullptr;
    }
    auto cached = sfxCache_.find(relative);
    if (cached != sfxCache_.end() && cached->second.fileSize == fileSize &&
        cached->second.writeTime == writeTime) {
        return &cached->second.bytes;
    }
    if (cached != sfxCache_.end()) {
        evict(relative);
    }
    std::vector<uint8_t> bytes;
    if (!detail::readFile(path, kMaxWavBytes, bytes) || bytes.empty()) {
        setStatus(PlaybackState::ResourceFailure, "音频资源不可读取或超出大小限制");
        return nullptr;
    }
    if (!validateWAVHeader(bytes)) {
        setStatus(PlaybackState::DecodeFailure, "音效不是受支持的完整 PCM16 WAV");
        return nullptr;
    }
    if (bytes.size() <= kMaxSfxCacheBytes && sfxCacheBytes_ + bytes.size() > kMaxSfxCacheBytes) {
        sfxCache_.clear();
        sfxCacheBytes_ = 0;
    }
    sfxCacheBytes_ += bytes.size();
    auto [inserted, ok] = sfxCache_.emplace(relative, CachedWav{std::move(bytes), fileSize, writeTime});
    (void)ok;
    return &inserted->second.bytes;
}
void AppMedia::selectMusic(const std::string& relative) {
    musicTicket_ = 0;
    retirePlayer(music_);
    selectedMusic_ = relative;
    startMusic();
}
void AppMedia::startMusic() {
    if (!policy_.permitsPlayback()) {
        setStatus(PlaybackState::Muted, "请取消静音并设置音量，然后点击播放");
        return;
    }
    const auto path = resourcePath(selectedMusic_);
    std::error_code ec;
    const auto fileSize = path.empty() ? uintmax_t(0) : std::filesystem::file_size(path, ec);
    if (path.empty() || ec || fileSize == 0 || fileSize > kMaxAssetBytes) {
        setStatus(PlaybackState::ResourceFailure, "音频资源不可读取或超出大小限制");
        return;
    }
    std::unique_ptr<AudioPlayback> player = factory_.createFromFile(path);
    if (!player) {
        std::vector<uint8_t> bytes;
        if (!readAudio(selectedMusic_, false, bytes)) return;
        player = factory_.create(bytes);
    }
    if (!player) { setStatus(PlaybackState::DecodeFailure, "无法解码音乐资源"); return; }
    player->setLoops(-1);
    player->setGain(channelGain(AudioChannel::Music));
    const uint64_t ticket = ++nextTicket_;
    musicTicket_ = ticket;
    player->setListener(this, ticket);
    music_ = std::move(player);
    playCurrent(music_, musicTicket_, "音乐正在播放", "音乐播放未启动");
}
void AppMedia::toggleMusic() {
    if (musicPlaying()) {
        music_->pause();
        setStatus(PlaybackState::Paused, "音乐已暂停");
        return;
    }
    if (!policy_.permitsPlayback()) {
        setStatus(PlaybackState::Muted, "请取消静音并设置音量，然后点击播放");
        return;
    }
    if (!music_) { startMusic(); return; }
    music_->setGain(channelGain(AudioChannel::Music));
    playCurrent(music_, musicTicket_, "音乐正在播放", "音乐播放未启动");
}
void AppMedia::playSfx(const std::string& relative) {
    playSfxAt(relative,nullptr);
}
void AppMedia::previewSfx(const std::string& relative,ChannelVolume preview) {
    preview.percent=std::clamp(preview.percent,0,100);
    playSfxAt(relative,&preview);
}
void AppMedia::playSfxAt(const std::string& relative,const ChannelVolume* preview) {
    const auto channel=relative.rfind("Audio/Voice/",0)==0 ? AudioChannel::Voice :
        relative.rfind("Audio/Ambient/",0)==0 ? AudioChannel::Ambient : AudioChannel::Effects;
    const auto& setting=preview?*preview:mix_[size_t(channel)];
    if (!setting.enabled || !setting.percent) return;
    if (!policy_.permitsPlayback()) {
        retireAllSfx(); // Failed replacement must not leave a previous sound playing.
        setStatus(PlaybackState::Muted, "请取消静音并设置音量，再播放音效");
        return;
    }
    const std::vector<uint8_t>* bytes = loadCachedSfx(relative);
    if (!bytes) {
        retireAllSfx();
        return;
    }
    auto player = factory_.create(*bytes);
    if (!player) {
        retireAllSfx();
        setStatus(PlaybackState::DecodeFailure, "无法解码音效资源");
        return;
    }
    const size_t slot = nextSfxSlot_ % kSfxPoolSize;
    nextSfxSlot_ = (slot + 1) % kSfxPoolSize;
    sfxTickets_[slot] = 0;
    retirePlayer(sfxPool_[slot]);
    player->setLoops(0);
    sfxChannels_[slot]=channel;
    player->setGain(policy_.gain()*(double(setting.percent)/100.0));
    const uint64_t ticket = ++nextTicket_;
    sfxTickets_[slot] = ticket;
    player->setListener(this, ticket);
    sfxPool_[slot] = std::move(player);
    const bool keepMusicStatus = musicPlaying();
    playCurrent(sfxPool_[slot], sfxTickets_[slot], "音效正在播放", "音效播放未启动", keepMusicStatus);
}
void AppMedia::retirePlayer(std::unique_ptr<AudioPlayback>& player) {
    auto retiring = std::move(player);
    if (!retiring) return;
    retiring->stop();
    // A synchronous event or a reentrant control operation may retire the
    // backend while its play() is still on the stack.
    if (inPlayDepth_ > 0) retiredPlayers_.push_back(std::move(retiring));
}
void AppMedia::retireAllSfx() {
    for (size_t i = 0; i < kSfxPoolSize; ++i) {
        sfxTickets_[i] = 0;
        retirePlayer(sfxPool_[i]);
    }
}
void AppMedia::collectRetiredPlayers() {
    if (inPlayDepth_ == 0) retiredPlayers_.clear();
}
void AppMedia::playCurrent(std::unique_ptr<AudioPlayback>& player, uint64_t& currentTicket,
                           const char* playingMessage, const char* failureMessage,
                           bool preserveStatusOnSuccess) {
    const uint64_t ticket = currentTicket;
    ++inPlayDepth_;
    const bool started = player->play();
    --inPlayDepth_;
    // A terminal callback, stop, or replacement owns the resulting state.
    // The return value can only update the playback that invoked play().
    if (currentTicket == ticket) {
        if (started) {
            if (!preserveStatusOnSuccess) setStatus(PlaybackState::Playing, playingMessage);
        } else {
            currentTicket = 0;
            retirePlayer(player);
            setStatus(PlaybackState::StartFailure, failureMessage);
        }
    }
    collectRetiredPlayers();
}
double AppMedia::channelGain(AudioChannel channel) const {
    const auto& setting=mix_.at(size_t(channel));
    return setting.enabled ? policy_.gain()*(double(setting.percent)/100.0) : 0.0;
}
void AppMedia::setAudioMix(AudioMix mix) {
    for(auto& channel:mix)channel.percent=std::clamp(channel.percent,0,100);
    mix_=mix;
    applyPolicy();
    collectRetiredPlayers();
}
void AppMedia::applyPolicy() {
    if (music_) music_->setGain(channelGain(AudioChannel::Music));
    for (size_t i=0;i<sfxPool_.size();++i) {
        if (!sfxPool_[i]) continue;
        if(!mix_[size_t(sfxChannels_[i])].enabled){
            sfxTickets_[i]=0;
            retirePlayer(sfxPool_[i]);
        }else sfxPool_[i]->setGain(channelGain(sfxChannels_[i]));
    }
    if (!policy_.permitsPlayback()) {
        if (music_) music_->pause();
        retireAllSfx();
        setStatus(PlaybackState::Muted, "音乐和音效已静音；设置音量后点击播放");
    }
}
void AppMedia::setMuted(bool muted) {
    policy_.setMuted(muted);
    applyPolicy();
    if (policy_.permitsPlayback() && !musicPlaying())
        setStatus(PlaybackState::Paused, "已取消静音；点击播放以启动音频");
}
void AppMedia::setSfxEnabled(bool enabled) {
    auto mix=mix_;
    mix[size_t(AudioChannel::Effects)].enabled=enabled;
    setAudioMix(mix);
}
void AppMedia::setVolume(double volume) {
    policy_.setVolume(volume);
    applyPolicy();
}
void AppMedia::stopAll() {
    musicTicket_ = 0;
    retirePlayer(music_);
    retireAllSfx();
    collectRetiredPlayers();
    setStatus(PlaybackState::Stopped, "音频已停止");
}
void AppMedia::onPlaybackEvent(uint64_t ticket, PlaybackEvent event) {
    if (!ticket) return;
    for (size_t i = 0; i < kSfxPoolSize; ++i) {
        if (ticket == sfxTickets_[i]) {
            sfxTickets_[i] = 0;
            retirePlayer(sfxPool_[i]);
            if (event == PlaybackEvent::Finished) {
                if (musicPlaying()) {
                    setStatus(PlaybackState::Playing, "音乐正在播放");
                } else if (anySfxPlaying()) {
                    setStatus(PlaybackState::Playing, "音效正在播放");
                } else {
                    setStatus(PlaybackState::Stopped, "音效播放完成");
                }
            } else {
                setStatus(PlaybackState::DecodeFailure, "音效播放过程中解码失败");
            }
            return;
        }
    }
    if (ticket == musicTicket_) {
        musicTicket_ = 0;
        retirePlayer(music_);
        if (event == PlaybackEvent::Finished) {
            if (anySfxPlaying()) {
                setStatus(PlaybackState::Playing, "音效正在播放");
            } else {
                setStatus(PlaybackState::Stopped, "音乐播放完成");
            }
        } else {
            setStatus(PlaybackState::DecodeFailure, "音乐播放过程中解码失败");
        }
    }
}
} // namespace game_lab
