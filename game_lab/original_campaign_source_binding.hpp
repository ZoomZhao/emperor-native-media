// SPDX-License-Identifier: MIT
#pragma once
#include "original_world_snapshot.hpp"
#include <cctype>

namespace game_lab {
struct OriginalCampaignOpeningBinding {
    OriginalWorldSourceBinding assets;
    unsigned mission=0,difficulty=2;
    uint32_t missionClock=0;
    AppCitySessionState initialSession;
};

// 564880 opens Model files case-insensitively on the original file system.
inline std::string originalCampaignModelRelative(const ResourceRoot& root,const std::string& name){
    const auto relative="Model/"+name;
    if(!root.resolve(relative).empty())return relative;
    const auto anchor=root.resolve("Model/EmperorBuildingModels.txt");
    if(anchor.empty())return {};
    const auto lower=[](std::string value){for(auto& ch:value)ch=char(std::tolower(static_cast<unsigned char>(ch)));return value;};
    const auto expected=lower(name);
    std::error_code error;
    for(std::filesystem::directory_iterator it(std::filesystem::path(anchor).parent_path(),error),end;!error&&it!=end;it.increment(error)){
        const auto leaf=it->path().filename().string();
        if(lower(leaf)==expected)return "Model/"+leaf;
    }
    return {};
}
inline std::optional<OriginalCampaignOpeningBinding> bindOriginalCampaignOpening(const ResourceRoot& root,
    const std::string& relative,unsigned mission,unsigned difficulty,uint32_t clock,const AppCitySessionState& session,
    std::vector<uint8_t>& package,std::string& error){
    namespace binding=original_world_binding_detail;
    const std::filesystem::path path(relative);
    if(!originalWorldRelative(relative)||path.parent_path()!="Campaigns"||path.extension()!=".pak"||
       mission!=0||difficulty>4){error="campaign_source_identity";return std::nullopt;}
    OriginalCampaignOpeningBinding out;
    std::vector<uint8_t> sourceBytes;
    const auto file=binding::file(root,relative,error,&sourceBytes,128u<<20);
    if(!file)return std::nullopt;
    auto& assets=out.assets;
    assets.schema=2;assets.contract="campaign-opening-1";assets.source=*file;assets.payloadDigest=file->digest;
    // Same FNV-1a source revision used by OriginalSaveResult. Integrity uses the full digest.
    assets.legacyRevision=14695981039346656037ull;
    for(const auto byte:sourceBytes)assets.legacyRevision=(assets.legacyRevision^byte)*1099511628211ull;
    auto names=binding::resources();
    for(const std::string name:{"Model/EmperorTaxSentimentModel.txt","DATA/China_Mon_Tumulus.sg3",
        "DATA/China_Mon_Tumulus.555","DATA/China_Mon_Grand_Canal.sg3","DATA/China_Mon_Grand_Canal.555"})
        if(!root.resolve(name).empty())names.push_back(name);
    for(const auto& model:originalMonumentSubsFiles()){
        auto name=originalCampaignModelRelative(root,model.second);
        if(!name.empty())names.push_back(std::move(name));
    }
    for(const auto& name:names){
        const auto resource=binding::file(root,name,error);
        if(!resource)return std::nullopt;
        assets.resources.push_back(*resource);
    }
    out.mission=mission;out.difficulty=difficulty;out.missionClock=clock;out.initialSession=session;
    package=std::move(sourceBytes);error.clear();return out;
}
inline bool verifyOriginalCampaignOpening(const ResourceRoot& root,const OriginalCampaignOpeningBinding& expected,std::string& error){
    std::vector<uint8_t> bytes;
    auto actual=bindOriginalCampaignOpening(root,expected.assets.source.relative,expected.mission,expected.difficulty,
        expected.missionClock,expected.initialSession,bytes,error);
    if(!actual)return false;
    const auto& a=actual->assets;const auto& b=expected.assets;
    const auto same=[](const auto& x,const auto& y){return x.relative==y.relative&&x.bytes==y.bytes&&x.digest==y.digest;};
    if(a.schema!=b.schema||a.contract!=b.contract||!same(a.source,b.source)||a.payloadDigest!=b.payloadDigest||
        a.legacyRevision!=b.legacyRevision||!std::equal(a.resources.begin(),a.resources.end(),b.resources.begin(),b.resources.end(),same)){
        error="campaign_source_changed";return false;
    }
    error.clear();return true;
}
}
