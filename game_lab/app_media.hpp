#pragma once
#include "audio_policy.hpp"
#include "emperor_assets.hpp"
#include "original_map.hpp"
#include "resource_root.hpp"
#include <array>
#include <cstdint>
#include <memory>
#include <functional>
#include <unordered_map>

namespace stream_lab { struct OpenControl; }

namespace game_lab {
// Worker-only helper preserves the Reader reason; legacy facade returns invalid.
DecodedImage readMoviePosterBytes(const std::string&, std::shared_ptr<stream_lab::OpenControl> = {});
class MovieSession;
enum class PlaybackEvent { Finished, DecodeError };

class PlaybackListener {
public:
    virtual ~PlaybackListener() = default;
    virtual void onPlaybackEvent(uint64_t ticket, PlaybackEvent event) = 0;
};

// AppKit-independent control path shared by the real delegate and integration tests.
class AudioPlayback {
public:
    virtual ~AudioPlayback() = default;
    virtual void setGain(double gain) = 0;
    virtual void setLoops(int loops) = 0;
    virtual bool play() = 0;
    virtual void pause() = 0;
    virtual void stop() = 0;
    virtual bool playing() const = 0;
    virtual double duration() const = 0;
    virtual void setListener(PlaybackListener* listener, uint64_t ticket) {
        (void)listener; (void)ticket;
    }
};
class AudioFactory {
public:
    virtual ~AudioFactory() = default;
    virtual std::unique_ptr<AudioPlayback> create(const std::vector<uint8_t>& bytes) = 0;
    virtual std::unique_ptr<AudioPlayback> createFromFile(const std::string& path) {
        (void)path;
        return {};
    }
};
enum class PlaybackState { Muted, Paused, Playing, ResourceFailure, DecodeFailure, StartFailure, Stopped };
enum class AudioChannel : size_t { Music, Voice, Effects, Ambient };
struct ChannelVolume {
    bool enabled=true;
    int percent=100;
};
using AudioMix=std::array<ChannelVolume,4>;
struct PlaybackStatus {
    PlaybackState state = PlaybackState::Muted;
    std::string message = "默认静音；取消静音后点击播放";
};
struct OriginalMapCatalog;
struct OriginalMapSource;
struct OriginalMapSelection;
class AppMedia final : public PlaybackListener {
public:
    AppMedia(ResourceRoot root, AudioFactory& factory) : root_(std::move(root)), factory_(factory) {}
    ~AppMedia() override { setStatusChangedCallback({}); stopAll(); }
    AppMedia(const AppMedia&) = delete;
    AppMedia& operator=(const AppMedia&) = delete;
    std::string resourcePath(const std::string& relative) const { return root_.resolve(relative); }
    DecodedImage jpeg(const std::string& relative) const;
    Raw555Image raw555(const std::string& relative, uint32_t width, uint32_t height) const;
    CityMap cityMap(const std::string& relative) const;
    std::vector<std::string> originalMapFiles() const;
    OriginalMapCatalog originalMapCatalog() const;
    OriginalMapSelection originalMapSource(const OriginalMapSource&) const;
    OriginalMapResult originalMap(const std::string& relative) const;
    SG3Archive sg3(const std::string& relative) const;
    std::vector<std::string> sg3Packages() const;
    SG3DecodeResult sprite(const SG3Archive&, size_t index, const std::string& companionRelative) const;
    DecodedImage sprite(const SG3Sprite& sprite, const std::string& companionRelative) const;
    TextLoadResult textWithStatus(const std::string& relative) const;
    std::vector<std::string> text(const std::string& relative) const;
    DecodedImage moviePoster(const std::string& relative) const;
    std::unique_ptr<MovieSession> createMovieSession(const std::string& relative = "") const;
    void selectMusic(const std::string& relative);
    void toggleMusic();
    void playSfx(const std::string& relative);
    void previewSfx(const std::string& relative,ChannelVolume preview);
    void setMuted(bool muted);
    void setSfxEnabled(bool enabled);
    bool sfxEnabled() const { return mix_[size_t(AudioChannel::Effects)].enabled; }
    const AudioMix& audioMix() const { return mix_; }
    void setAudioMix(AudioMix mix);
    double channelGain(AudioChannel channel) const;
    void setVolume(double volume);
    void stopAll();
    bool hasResource(const std::string& relative) const;
    bool muted() const { return policy_.muted(); }
    double audioGain() const { return policy_.gain(); }
    bool musicPlaying() const { return music_ && music_->playing(); }
    bool anySfxPlaying() const;
    const PlaybackStatus& status() const { return status_; }
    // Controls and events use one serialized context. The callback runs inline;
    // replacing/clearing it takes effect for subsequent status notifications.
    void setStatusChangedCallback(std::function<void(const PlaybackStatus&)> callback) {
        statusChanged_ = std::move(callback);
    }
    void onPlaybackEvent(uint64_t ticket, PlaybackEvent event) override;
private:
    static constexpr size_t kSfxPoolSize = 4;
    static constexpr size_t kMaxSfxCacheBytes = 16u * 1024u * 1024u;
    struct CachedWav {
        std::vector<uint8_t> bytes;
        uintmax_t fileSize = 0;
        std::filesystem::file_time_type writeTime{};
    };
    bool readAudio(const std::string& relative, bool wav, std::vector<uint8_t>& bytes);
    const std::vector<uint8_t>* loadCachedSfx(const std::string& relative);
    void startMusic();
    void playSfxAt(const std::string& relative,const ChannelVolume* preview);
    void applyPolicy();
    void setStatus(PlaybackState state, const char* message);
    void retirePlayer(std::unique_ptr<AudioPlayback>& player);
    void retireAllSfx();
    void collectRetiredPlayers();
    void playCurrent(std::unique_ptr<AudioPlayback>& player, uint64_t& currentTicket,
                     const char* playingMessage, const char* failureMessage,
                     bool preserveStatusOnSuccess = false);
    ResourceRoot root_;
    AudioFactory& factory_;
    AudioPolicy policy_;
    AudioMix mix_{};
    std::string selectedMusic_ = "Audio/Music/MENU1-San_Xuan.mp3";
    std::unique_ptr<AudioPlayback> music_;
    std::array<std::unique_ptr<AudioPlayback>, kSfxPoolSize> sfxPool_{};
    std::array<AudioChannel,kSfxPoolSize> sfxChannels_{};
    uint64_t nextTicket_ = 0;
    uint64_t musicTicket_ = 0;
    std::array<uint64_t, kSfxPoolSize> sfxTickets_{};
    size_t nextSfxSlot_ = 0;
    int inPlayDepth_ = 0;
    std::vector<std::unique_ptr<AudioPlayback>> retiredPlayers_;
    std::unordered_map<std::string, CachedWav> sfxCache_;
    size_t sfxCacheBytes_ = 0;
    mutable std::unordered_map<std::string, bool> resourceExistsCache_;
    PlaybackStatus status_;
    std::function<void(const PlaybackStatus&)> statusChanged_;
};
} // namespace game_lab
