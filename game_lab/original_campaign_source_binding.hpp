// SPDX-License-Identifier: MIT
#pragma once
#include "original_world_snapshot.hpp"
#include "original_campaign_fresh_city.hpp"
#include <cctype>

namespace game_lab {
struct OriginalCampaignEntryServices {
    uint8_t waterMode=0;
    uint32_t allocationSerial=0;
    std::vector<uint32_t> serviceGrid;
};
struct OriginalCampaignOpeningBinding {
    OriginalWorldSourceBinding assets;
    unsigned mission=0,difficulty=2;
    uint32_t missionClock=0;
    AppCitySessionState initialSession;
    std::optional<OriginalCampaignEntryServices> transition;
};

// Only these outgoing services are consumed by the fresh MAP initializer.
inline std::optional<OriginalCampaignFreshCity> originalCampaignBoundTransitionCity(
    const OriginalCampaignMission& mission,const OriginalCampaignOpeningBinding& binding){
    if(!binding.transition||!binding.mission||binding.mission>=10||binding.difficulty>4||
       binding.initialSession.randomHistory.cursor>=100)return std::nullopt;
    const auto& carry=*binding.transition;
    OriginalFigureSavedServices services;
    services.serviceGrid=carry.serviceGrid;services.randomHistory=binding.initialSession.randomHistory;
    services.allocationSerial=carry.allocationSerial;
    return originalCampaignFreshCity(mission,binding.difficulty,binding.missionClock,carry.waterMode,services);
}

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
    std::vector<uint8_t>& package,std::string& error,
    const std::optional<OriginalCampaignEntryServices>& transition=std::nullopt){
    namespace binding=original_world_binding_detail;
    const std::filesystem::path path(relative);
    if(!originalWorldRelative(relative)||path.parent_path()!="Campaigns"||path.extension()!=".pak"||
       mission>=10||bool(mission)!=bool(transition)||difficulty>4||session.randomHistory.cursor>=100||
       (transition&&(transition->serviceGrid.size()!=51984||transition->waterMode!=0))){error="campaign_source_identity";return std::nullopt;}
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
    for(const std::string name:{"Model/SB_CANAL.txt","Model/EmperorTaxSentimentModel.txt","DATA/China_Mon_Tumulus.sg3",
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
    out.mission=mission;out.difficulty=difficulty;out.missionClock=clock;out.initialSession=session;out.transition=transition;
    package=std::move(sourceBytes);error.clear();return out;
}
inline bool verifyOriginalCampaignOpening(const ResourceRoot& root,const OriginalCampaignOpeningBinding& expected,std::string& error){
    std::vector<uint8_t> bytes;
    auto actual=bindOriginalCampaignOpening(root,expected.assets.source.relative,expected.mission,expected.difficulty,
        expected.missionClock,expected.initialSession,bytes,error,expected.transition);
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
