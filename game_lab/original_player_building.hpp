// SPDX-License-Identifier: MIT
#pragma once
#include "original_building_update.hpp"
#include "original_ground.hpp"

namespace game_lab {
// HYPOTHESIS(saved-collapse-retirement): the October Xia III SAV was
// written between footprint replacement and the phase-40 retirement.
// Require four distinct, live replacements at their own coordinates.
// Do not infer a demolition from an inactive slot alone.
inline bool originalSavedCollapsedHouse(const OriginalBuildingUpdateContext& c,
        const OriginalBuildingFootprint& house,const OriginalBuildingUpdateInputs& input){
    if(input.alive!=4||input.residents||!originalBuildingIsHouse(house.type)||house.size!=2||
       !c.cropBase||!c.terrainOwners||!c.buildings||!c.buildingInputs)return false;
    for(unsigned y=house.y;y<house.y+2u;++y)for(unsigned x=house.x;x<house.x+2u;++x){
        const size_t at=size_t(*c.cropBase)+228u*y+x;
        if(at>=c.terrainOwners->size())return false;
        const auto owner=c.terrainOwners->at(at);
        if(!owner||owner==house.slot)return false;
        const auto f=c.buildings->find(owner);
        const auto i=c.buildingInputs->find(owner);
        if(f==c.buildings->end()||i==c.buildingInputs->end()||
           (i->second.alive!=1&&i->second.alive!=3))return false;
        const auto& ruin=f->second;
        if(ruin.slot!=owner||ruin.type!=161||ruin.size!=1||ruin.x!=x||ruin.y!=y)return false;
    }
    return true;
}

// HYPOTHESIS(xia-homage-stock): the Xia III offering list includes mill
// food and warehouse goods. The SAV load can precede the first 5D3CB0
// accounting pass. Run its stock selection on a private copy for both the
// preview and the debit. Never advance the simulation to refresh a panel.
inline std::optional<OriginalFigureGoodsServices> originalPlayerOfferingStock(
        const OriginalBuildingUpdateContext& source,const OriginalFigureUpdateContext& figures) {
    if(!figures.goods||!figures.buildings||!source.goodsRecords||!source.buildingInputs||
       !source.storageRoadStatus)return std::nullopt;
    auto scratch=std::make_unique<OriginalBuildingUpdateContext>(OriginalBuildingUpdateScope::AdmittedTicks,true);
    scratch->goods=figures.goods;
    scratch->buildingLinks=figures.buildings;
    scratch->goodsRecords=source.goodsRecords;
    scratch->buildingInputs=source.buildingInputs;
    scratch->storageRoadStatus=source.storageRoadStatus;
    if(originalBuildingStorageStep(*scratch)!=OriginalBuildingUpdateBlocker::None)return std::nullopt;
    return std::move(scratch->goods);
}
inline bool originalPlayerOfferingSource(size_t slot,const OriginalFigureBuildingLink& b,
        const OriginalBuildingUpdateContext& c) {
    if(!slot||(b.alive!=1&&b.alive!=3)||(b.type!=53&&b.type!=54&&b.type!=58)||
       !b.storagePolicy||!c.goodsRecords||!*b.storagePolicy||*b.storagePolicy>=c.goodsRecords->size()||
       !c.storageRoadStatus)return false;
    const auto& g=c.goodsRecords->at(*b.storagePolicy);
    auto road=c.storageRoadStatus->find(slot);
    return g.alive&&g.owner==int(slot)&&road!=c.storageRoadStatus->end()&&road->second;
}
// 5D4090 changes Goods1 accept mode; 5D5380 uses 5D3FD0's
// 100/400-unit arrows and caps at the building's eight 400-unit bays.
inline bool originalPlayerWarehouseSetPolicy(OriginalFigureGoodsServices& goods,
    std::vector<OriginalBuildingGoodsRecord>& records,size_t index,unsigned resource,uint8_t mode,unsigned limit){
    if(index>=goods.policies.size()||index>=records.size()||!records[index].alive||
       (resource!=19&&resource!=25)||mode>3||limit>3200||
       (limit<=1200?limit%100!=0:limit%400!=0))return false;
    goods.policies[index].accept[resource]=mode;goods.policies[index].limit[resource]=int16_t(limit);
    records[index].mode[resource]=mode;return true;
}
// 5D3FD0/5D5380: station limit arrows use 100 up to 1200 and
// 400 above it, clamped to the station's fifteen 400-unit bays.
inline bool originalPlayerStationLimitValid(unsigned amount){
    return amount<=6000&&(amount<=1200?amount%100==0:amount%400==0);
}
// Mill exposes food and spices; the warehouse also exposes non-food
// resources. Live mission flags or a stocked bay identify a listed row.
inline bool originalPlayerStorageLists(const OriginalBuildingUpdateContext& c,
    const OriginalFigureBuildingLink& link,unsigned resource){
    if((link.type!=53&&link.type!=54)||resource==0||resource>(link.type==53?9u:27u))return false;
    if(link.storage&&std::any_of(link.storage->begin(),link.storage->end(),[&](const auto& bay){
        return bay.amount&&bay.resource==resource;
    }))return true;
    return (resource<=9&&c.warehouseFoodFlags&&c.warehouseFoodFlags->at(resource))||
        (link.type==54&&c.warehouseResourceFlags&&c.warehouseResourceFlags->at(resource));
}
// Only expose the Get subset with a complete native route and the playable
// capacity guard. Strict/replay sessions must not opt into a new order.
inline bool originalPlayerStorageCanGet(const OriginalBuildingUpdateContext& c,const OriginalFigureGoodsServices& goods,
    bool playable,
    const OriginalFigureBuildingLink& link,unsigned resource){
    return playable&&originalPlayerStorageLists(c,link,resource)&&
        originalStorageGetResource(link.type,resource)&&link.storage&&link.storage->size()==8&&
        link.storagePolicy&&originalStorageGetRoom(link,goods,resource,false).has_value();
}
inline bool originalPlayerStorageIntakeSet(OriginalFigureGoodsServices& goods,
    std::vector<OriginalBuildingGoodsRecord>& records,size_t index,size_t slot,
    const OriginalBuildingUpdateContext& context,const OriginalFigureBuildingLink& link,
    unsigned resource,uint8_t mode,unsigned limit,bool playable=false){
    // Zero stock is a valid standing Empty order. The dispatch hook
    // requires a non-empty matching bay before it can allocate a cart.
    if(mode>3||(mode>=2&&((mode==2&&!limit)||link.storagePolicy!=index||
       !originalPlayerStorageCanGet(context,goods,playable,link,resource)))||
       limit>3200||!originalPlayerStationLimitValid(limit)||
       !originalPlayerStorageLists(context,link,resource)||
       index>=goods.policies.size()||index>=records.size()||!records[index].alive||
       records[index].owner!=int(slot))return false;
    goods.policies[index].accept[resource]=mode;
    goods.policies[index].limit[resource]=int16_t(limit);
    records[index].mode[resource]=mode;
    return true;
}
inline bool originalPlayerStationSetTrade(OriginalFigureGoodsServices& goods,size_t index,
    const std::vector<OriginalStorageCompartment>& bays,unsigned resource,uint8_t mode,unsigned limit){
    if(index>=goods.policies.size()||!resource||resource>=29||mode<5||mode>8||!originalPlayerStationLimitValid(limit))return false;
    auto& p=goods.policies[index];const uint8_t old=p.trade[resource];uint32_t stock=0;
    for(const auto& bay:bays)if(bay.resource==resource){if(bay.amount>UINT32_MAX-stock)return false;stock+=bay.amount;}
    const bool sameDirection=mode<=6?(old==5||old==6):(old==7||old==8);
    if(old!=mode&&!sameDirection&&stock)return false;
    // 5D4200 calls station +288 (5DEF20) before changing the mode.
    if(old!=mode){if(old==5)goods.trade5[resource]-=stock;else if(old==7)goods.trade7[resource]-=stock;}
    p.trade[resource]=mode;p.limit[resource]=int16_t(limit);return true;
}
// 5DB960 -> 441640/440470 lists a live non-player partner with an
// established relation. 5DB9C0 -> 443E80 disables the station entry when
// none of its offered resources has a positive quota. This local-city path
// covers land stations; sea routes use a different building type.
inline bool originalPlayerTradePartnerListed(const OriginalBuildingUpdateContext& c,size_t index,bool sea){
    if(!c.trade||!c.statistics||c.statistics->currentFaction<0||c.statistics->currentFaction>=22||index>=c.trade->partners.size())return false;
    const auto& p=c.trade->partners[index];const int current=c.statistics->currentFaction;
    return p.alive&&p.enabled&&(p.sea==1)==sea&&p.kind!=5&&p.kind!=6&&
        !(p.kind==0&&p.faction==current)&&int(index)!=current&&!(p.blocked&4)&&p.relationship==0;
}
inline bool originalPlayerLandTradePartnerListed(const OriginalBuildingUpdateContext& c,size_t index){
    return originalPlayerTradePartnerListed(c,index,false);
}
inline bool originalPlayerTradePartnerHasQuota(const OriginalBuildingUpdateContext& c,size_t index,bool sea=false){
    if(!originalPlayerTradePartnerListed(c,index,sea)||!c.stationNetworkMode||*c.stationNetworkMode!=0)return false;
    const auto& p=c.trade->partners[index];
    for(unsigned r:p.buys)if(r>0&&r<p.quota.size()&&p.quota[r])return true;
    for(unsigned r:p.sells)if(r>0&&r<p.quota.size()&&p.quota[r])return true;
    return false;
}
inline bool originalPlayerLandTradePartnerHasQuota(const OriginalBuildingUpdateContext& c,size_t index){
    return originalPlayerTradePartnerHasQuota(c,index);
}
// Academy and Tax Office use the same empire paper availability selector.
inline std::optional<int16_t> originalPlayerAcademyInput(const OriginalBuildingUpdateContext& c){return originalBuildingPaperInput(c);}
// 5DC790 uses the chosen type-26 resource after flag 0x100 is set.
// Earlier records expose all three resource choices at +6, +8 and +A.
inline std::array<bool,29> originalPlayerEventResources(const OriginalBuildingScenarioMessages& events){
    std::array<bool,29> resources{};
    for(size_t n=0;n<events.count;++n){
        const auto& event=events.records.at(n);
        if(event[2]!=26)continue;
        const auto record=[&](unsigned offset){
            const int resource=detail::i16(event.data()+offset);
            if(resource>0&&size_t(resource)<resources.size())resources[resource]=true;
        };
        if(detail::u32(event.data()+40)&0x100)record(4);
        else {record(6);record(8);record(10);}
    }
    // 5DC84C redirects the four manufactured goods to their inputs.
    resources[21]=resources[21]||resources[11];resources[22]=resources[22]||resources[11];
    resources[23]=resources[23]||resources[14];resources[24]=resources[24]||resources[12];
    return resources;
}
// 56B270 reads relative coordinates and a descriptor per part. In view zero
// 570180/568D94 applies the offsets directly to the player's chosen center.
struct OriginalPalacePart { int x=0,y=0; uint8_t size=0; bool foundation=false,requiresTimber=false; uint8_t position=8; };
inline std::optional<std::vector<OriginalPalacePart>> originalPlayerPalaceParts(const std::string& text){
    const auto kinds=originalMonumentPartKinds(text);
    if(!kinds||kinds->size()!=153)return std::nullopt;
    std::vector<OriginalPalacePart> parts;
    std::set<std::pair<int,int>> foundation;
    size_t pos=0;
    for(auto kind:*kinds){
        const auto open=text.find('{',pos),close=text.find('}',open);
        if(open==std::string::npos||close==std::string::npos||close-open>256)return std::nullopt;
        std::istringstream row(text.substr(open+1,close-open-1));
        int x,y;char comma;
        if(!(row>>x>>comma)||comma!=','||!(row>>y>>comma)||comma!=',')return std::nullopt;
        // +1C of the five installed palace descriptors returns either 1 or 2.
        const int size=originalPalacePartSize(kind);
        if(!size||x< -7||y< -3||x+size>9||y+size>5)return std::nullopt;
        // 5640EC omits parts 64..88 while the root stage is below five.
        const bool visible=parts.size()<64||parts.size()>88;
        if(visible&&(kind!=1||!foundation.emplace(x,y).second))return std::nullopt;
        std::string descriptor,elevation,position;
        int entrance;
        if(!std::getline(row,descriptor,',')||!std::getline(row,elevation,',')||
           !std::getline(row,position,',')||!(row>>entrance>>comma)||comma!=',')return std::nullopt;
        std::istringstream facing(position);std::string name,extra;
        if(!(facing>>name)||(facing>>extra))return std::nullopt;
        // 5742B0/574360: center steps with no entrance request neither a
        // carpenter nor timber. The other phase-zero steps request both.
        static constexpr std::array<const char*,9> positions{{"NORTH","NE","EAST","SE","SOUTH","SW","WEST","NW","CENTER"}};
        const auto positionIt=std::find_if(positions.begin(),positions.end(),[&](const char* p){return name==p;});
        if(positionIt==positions.end())return std::nullopt;
        parts.push_back({x,y,uint8_t(size),visible,visible&&(name!="CENTER"||entrance!=0),uint8_t(positionIt-positions.begin())});pos=close+1;
    }
    if(foundation.size()!=128)return std::nullopt;
    return parts;
}
// 56C95C visits each independent phase interval in file order.
inline bool originalPlayerPalaceFoundationPlan(const std::string& text){
    std::vector<std::array<int,7>> stage;
    size_t pos=0;
    while((pos=text.find('<',pos))!=std::string::npos){
        const auto end=text.find('>',++pos);
        if(end==std::string::npos||end-pos>256)return false;
        std::istringstream line(text.substr(pos,end-pos));std::array<int,7> fields;
        for(auto& value:fields){char comma;if(!(line>>value>>comma)||comma!=',')return false;}
        char extra;if(line>>extra)return false;
        if(fields[0]==0)stage.push_back(fields);
        pos=end+1;
    }
    return stage==std::vector<std::array<int,7>>{{0,0,0,0,63,0,1},{0,0,0,89,152,0,1}};
}
// 428AC0 stores the registry slot at +B4 and the allocation serial's low
// word at +1A. The two counters can differ after slot reuse.
inline void originalPlayerBuildingIdentity(OriginalBuildingUpdateInputs& input,size_t slot,uint32_t serial){
    input.identity=uint32_t(slot);input.serialLowWord=uint16_t(serial);
}
// 42B090 selects the closest natural element in the surrounding 8×8
// square. Equal distances favor earth, then metal, then wood.
inline std::optional<unsigned> originalPlayerLandElement(const std::vector<uint32_t>& terrain,size_t cell){
    if(terrain.size()!=51984||cell>=terrain.size()||cell%228<4||cell%228+3>=228||
       cell/228<4||cell/228+3>=228)return std::nullopt;
    int earth=INT_MAX,metal=INT_MAX,wood=INT_MAX;
    for(int y=-4;y<4;++y)for(int x=-4;x<4;++x){
        const auto flags=terrain[size_t(int(cell)+228*y+x)];
        if(flags&0x80000)continue;
        const int distance=x*x+y*y;
        const auto ore=flags&0x300002;
        if(flags&1)wood=std::min(wood,distance);
        else if(ore==0x100002||ore==0x200002)metal=std::min(metal,distance);
        else if((flags&0xc20000)||ore==2)earth=std::min(earth,distance);
    }
    if(earth==INT_MAX&&metal==INT_MAX&&wood==INT_MAX)return terrain[cell]&0x4000084?3u:5u;
    if(earth<=metal&&earth<=wood)return 1u;
    return metal<=wood?2u:4u;
}
// 428B82 -> 4BAEE0: scan the 820038 perimeter for terrain bit 4.
inline std::optional<bool> originalPlayerPerimeterBonus(const std::vector<uint32_t>& terrain,size_t origin,unsigned side){
    if(terrain.size()!=51984||side<1||side>6||origin>=terrain.size()||origin%228==0||
       origin%228+side>=228||origin/228==0||origin/228+side>=228)return std::nullopt;
    for(unsigned n=0;n<side;++n){
        for(int offset:{-228+int(n),int(side)+228*int(n),228*int(side)+int(n),-1+228*int(n)})
            if(terrain[size_t(int(origin)+offset)]&4u)return true;
    }
    return false;
}
// 4B2516 -> 42B250 evaluates the installed model's element over the
// ordinary square footprint and stores the signed result at building+A0.
inline std::optional<int> originalPlayerPlacementWeight(const std::vector<uint32_t>& terrain,size_t origin,
        unsigned side,int element){
    if(element==0)return 0;
    if(element==6)return -1;
    if(element==7)return 1;
    if(element<1||element>5||(side<1||side>5)||origin>=51984)return std::nullopt;
    constexpr unsigned conflicts[][2]={{3,4},{4,5},{1,5},{1,2},{3,2}};
    for(unsigned y=0;y<side;++y)for(unsigned x=0;x<side;++x){
        const auto local=originalPlayerLandElement(terrain,origin+228*y+x);
        if(!local)return std::nullopt;
        if(*local==conflicts[element-1][0]||*local==conflicts[element-1][1])return -1;
    }
    return 1;
}
// 4B204B -> 5AC450: the clay-pit 2x2 footprint needs at least one
// fertility byte equal to 100, and no cell may fail the terrain mask.
// HYPOTHESIS(player-clay-dry-subset): placement currently admits only the
// already-supported dry 0x80 subset of that broader original mask.
inline bool originalPlayerClaySite(const OriginalBuildingUpdateContext& city,uint16_t x,uint16_t y){
    if(!city.activeSide||!city.cropBase||!city.terrain||!city.terrainOwners||!city.resourceGrowth||
       unsigned(x)+2>*city.activeSide||unsigned(y)+2>*city.activeSide)return false;
    const auto& fertility=city.resourceGrowth->surface.fertility;
    if(city.terrain->size()!=51984||city.terrainOwners->size()!=51984||fertility.size()!=51984)return false;
    bool clay=false;
    for(unsigned dy=0;dy<2;++dy)for(unsigned dx=0;dx<2;++dx){
        const uint64_t cell=uint64_t(*city.cropBase)+x+dx+228u*(y+dy);
        if(cell>=51984||city.terrain->at(cell)!=0x80||city.terrainOwners->at(cell))return false;
        clay|=fertility[cell]==100;
    }
    return clay;
}
// 5F3DD0's raft allocation calls 4BA9E0, which scans the 2x2 perimeter for a
// water cell (terrain bit2 set, building bit3 clear) and accepts it when
// 4BC140 reports a river body.  HYPOTHESIS(player-fishing-quay-site): the
// player footprint itself is the already-supported dry 0x80 square and one
// perimeter cell must be water.  The 4BC140 river-depth threshold and the
// orientation-anchor offsets written by 0x5F3D40 still need an original
// placement trace.
inline bool originalPlayerFishingQuaySite(const OriginalBuildingUpdateContext& city,uint16_t x,uint16_t y){
    if(!city.activeSide||!city.cropBase||!city.terrain||!city.terrainOwners||
       unsigned(x)+2>*city.activeSide||unsigned(y)+2>*city.activeSide)return false;
    if(city.terrain->size()!=51984||city.terrainOwners->size()!=51984)return false;
    for(unsigned dy=0;dy<2;++dy)for(unsigned dx=0;dx<2;++dx){
        const uint64_t cell=uint64_t(*city.cropBase)+x+dx+228u*(y+dy);
        if(cell>=51984||city.terrain->at(cell)!=0x80||city.terrainOwners->at(cell))return false;
    }
    for(int dy=-1;dy<=2;++dy)for(int dx=-1;dx<=2;++dx){
        if(dx>=0&&dx<2&&dy>=0&&dy<2)continue;
        const int xx=int(x)+dx,yy=int(y)+dy;
        if(xx<0||yy<0||xx>=int(*city.activeSide)||yy>=int(*city.activeSide))continue;
        const uint64_t cell=uint64_t(*city.cropBase)+unsigned(xx)+228u*unsigned(yy);
        if(cell>=51984)continue;
        const auto flags=city.terrain->at(size_t(cell));
        if((flags&0x4000004u)&&!(flags&8u))return true;
    }
    return false;
}
// 8574A8 / 5428B0: the common market has four active type-62 stall
// origins and twelve pavement cells. 542C9E also creates an entertainment
// object; 544930 selects descriptor row 8 as its final origin.
struct OriginalPlayerMarketLayout {
    uint8_t width=0,height=0;
    std::array<std::pair<uint8_t,uint8_t>,4> stalls{};
    std::pair<uint8_t,uint8_t> entertainment{};
};
// 42CDB0 -> 857828: six stalls around a 6x3 paved centre.
struct OriginalPlayerGrandMarketLayout {
    uint8_t width=0,height=0;
    std::array<std::pair<uint8_t,uint8_t>,6> stalls{};
    std::pair<uint8_t,uint8_t> entertainment{};
};
inline std::optional<OriginalPlayerGrandMarketLayout> originalPlayerGrandMarketLayout(unsigned orientation){
    if(orientation>1)return std::nullopt;
    if(!orientation)return OriginalPlayerGrandMarketLayout{6,7,{{{0,0},{2,0},{4,0},{0,5},{2,5},{4,5}}},{1,2}};
    return OriginalPlayerGrandMarketLayout{7,6,{{{0,0},{0,2},{0,4},{5,0},{5,2},{5,4}}},{2,1}};
}
inline bool originalPlayerGrandMarketStamp(OriginalBuildingUpdateContext& city,uint16_t x,uint16_t y,
    uint16_t parent,const std::array<uint16_t,6>& stalls,unsigned orientation,const std::array<uint32_t,42>& images){
    const auto layout=originalPlayerGrandMarketLayout(orientation);
    if(!layout||!parent||!city.activeSide||!city.cropBase||!city.terrain||!city.terrainOwners||!city.resourceGrowth||
       unsigned(x)+layout->width>*city.activeSide||unsigned(y)+layout->height>*city.activeSide)return false;
    auto& surface=city.resourceGrowth->surface;auto& owners=*city.terrainOwners;auto& terrain=*city.terrain;
    if(terrain.size()!=51984||owners.size()!=51984||surface.terrain.size()!=51984||surface.image.size()!=51984||
       surface.subTile.size()!=51984||surface.draw.size()!=51984||city.resourceGrowth->owners.size()!=51984)return false;
    for(size_t n=0;n<stalls.size();++n){if(!stalls[n]||stalls[n]==parent)return false;
        for(size_t j=0;j<n;++j)if(stalls[n]==stalls[j])return false;}
    for(unsigned dy=0;dy<layout->height;++dy)for(unsigned dx=0;dx<layout->width;++dx){
        const size_t at=size_t(*city.cropBase)+x+dx+228u*(y+dy);
        if(at>=51984||!originalMarketSiteCell(60,orientation!=0,dx,dy,terrain[at],owners[at])||!images[dy*layout->width+dx])return false;}
    for(unsigned dy=0;dy<layout->height;++dy)for(unsigned dx=0;dx<layout->width;++dx){
        const size_t at=size_t(*city.cropBase)+x+dx+228u*(y+dy);unsigned child=6,localX=0,localY=0;
        for(unsigned n=0;n<6;++n){const auto [sx,sy]=layout->stalls[n];
            if(dx>=sx&&dx<sx+2&&dy>=sy&&dy<sy+2){child=n;localX=dx-sx;localY=dy-sy;break;}}
        const uint16_t owner=child<6?stalls[child]:parent;terrain[at]|=8;surface.terrain[at]=terrain[at];
        owners[at]=city.resourceGrowth->owners[at]=owner;surface.image[at]=images[dy*layout->width+dx];
        if(child<6){surface.subTile[at]=uint8_t((surface.subTile[at]&0xe0)|1);
            surface.draw[at]=uint8_t(localX+8*localY+(localX==0&&localY==1?0x40:0));}
        else {surface.subTile[at]&=0xe0;surface.draw[at]|=0x40;}}
    return true;
}
inline std::optional<OriginalPlayerMarketLayout> originalPlayerMarketLayout(unsigned orientation){
    if(orientation>1)return std::nullopt;
    if(!orientation)return OriginalPlayerMarketLayout{4,7,{{{0,0},{2,0},{0,5},{2,5}}},{0,2}};
    return OriginalPlayerMarketLayout{7,4,{{{0,0},{0,2},{5,0},{5,2}}},{2,0}};
}
// 542BCB stamps pavement and 542B6F -> 4B72B0 stamps the 2x2 stalls.
// The caller resolves each image before this atomic dry-ground write.
inline bool originalPlayerMarketStamp(OriginalBuildingUpdateContext& city,uint16_t x,uint16_t y,
    uint16_t parent,const std::array<uint16_t,4>& stalls,unsigned orientation,
    const std::array<uint32_t,28>& images){
    const auto layout=originalPlayerMarketLayout(orientation);
    if(!layout||!parent||!city.activeSide||!city.cropBase||!city.terrain||!city.terrainOwners||!city.resourceGrowth||
       unsigned(x)+layout->width>*city.activeSide||unsigned(y)+layout->height>*city.activeSide)return false;
    auto& surface=city.resourceGrowth->surface;auto& owners=*city.terrainOwners;auto& terrain=*city.terrain;
    if(terrain.size()!=51984||owners.size()!=51984||surface.terrain.size()!=51984||surface.image.size()!=51984||
       surface.subTile.size()!=51984||surface.draw.size()!=51984||city.resourceGrowth->owners.size()!=51984)return false;
    for(size_t n=0;n<stalls.size();++n){if(!stalls[n]||stalls[n]==parent)return false;
        for(size_t j=0;j<n;++j)if(stalls[n]==stalls[j])return false;}
    for(unsigned dy=0;dy<layout->height;++dy)for(unsigned dx=0;dx<layout->width;++dx){
        const size_t at=size_t(*city.cropBase)+x+dx+228u*(y+dy);
        if(at>=51984||!originalMarketSiteCell(59,orientation!=0,dx,dy,terrain[at],owners[at])||!images[dy*layout->width+dx])return false;}
    for(unsigned dy=0;dy<layout->height;++dy)for(unsigned dx=0;dx<layout->width;++dx){
        const size_t at=size_t(*city.cropBase)+x+dx+228u*(y+dy);unsigned child=4,localX=0,localY=0;
        for(unsigned n=0;n<4;++n){const auto [sx,sy]=layout->stalls[n];
            if(dx>=sx&&dx<sx+2&&dy>=sy&&dy<sy+2){child=n;localX=dx-sx;localY=dy-sy;break;}}
        const uint16_t owner=child<4?stalls[child]:parent;
        terrain[at]|=8;surface.terrain[at]=terrain[at];owners[at]=city.resourceGrowth->owners[at]=owner;
        surface.image[at]=images[dy*layout->width+dx];
        if(child<4){surface.subTile[at]=uint8_t((surface.subTile[at]&0xe0)|1);
            surface.draw[at]=uint8_t(localX+8*localY+(localX==0&&localY==1?0x40:0));}
        else {surface.subTile[at]&=0xe0;surface.draw[at]|=0x40;}
    }
    return true;
}
// 558B50 selects the deposit for the shared smelter class.
// HYPOTHESIS(player-dynasty-ore-site): require a matching unowned deposit
// along the dry footprint perimeter. The staffed search has a wider radius.
inline bool originalPlayerSmelterSite(const OriginalBuildingUpdateContext& city,
        uint16_t x,uint16_t y,unsigned type,unsigned side){
    if(!city.activeSide||!city.cropBase||!city.terrain||!city.terrainOwners||
       unsigned(x)+side>*city.activeSide||unsigned(y)+side>*city.activeSide)return false;
    for(int dy=-1;dy<=int(side);++dy)for(int dx=-1;dx<=int(side);++dx){
        if(dx>=0&&dx<int(side)&&dy>=0&&dy<int(side))continue;
        const int xx=x+dx,yy=y+dy;
        if(xx<0||yy<0||xx>=int(*city.activeSide)||yy>=int(*city.activeSide))continue;
        const size_t cell=*city.cropBase+size_t(xx)+228u*size_t(yy);
        if(!city.terrainOwners->at(cell)&&(city.terrain->at(cell)&0x380002u)==originalOreTerrain(type))return true;
    }
    return false;
}
// 4B8200 uses two water cells and two clear land cells, with the same
// water continuing across the seaward edge and both of its corners.
inline bool originalPlayerShoreSite(const OriginalBuildingUpdateContext& c,
        int x,int y,unsigned orientation){
    if(orientation>=4||!c.activeSide||!c.cropBase||!c.terrain||!c.terrainOwners)return false;
    constexpr int inland[][4]={{0,1,1,1},{0,0,0,1},{0,0,1,0},{1,0,1,1}};
    constexpr int shoreX[][6]={{0,1,-1,2,0,1},{1,1,1,1,2,2},{0,1,-1,2,0,1},{0,0,0,0,-1,-1}};
    constexpr int shoreY[][6]={{0,0,0,0,-1,-1},{0,1,-1,2,0,1},{1,1,1,1,2,2},{0,1,-1,2,0,1}};
    constexpr int endX[][2]={{-1,2},{2,2},{-1,2},{-1,-1}};
    constexpr int endY[][2]={{-1,-1},{-1,2},{2,2},{-1,2}};
    const auto matches=[&](int dx,int dy,bool wet){
        const int xx=x+dx,yy=y+dy;
        if(xx<0||yy<0||xx>=int(*c.activeSide)||yy>=int(*c.activeSide))return false;
        const size_t cell=*c.cropBase+size_t(xx)+228u*size_t(yy);
        const auto flags=c.terrain->at(cell);
        return !c.terrainOwners->at(cell)&&(wet?(flags&0x1004c)==4:flags==0x80);
    };
    for(unsigned n=0;n<6;++n)if(!matches(shoreX[orientation][n],shoreY[orientation][n],true))return false;
    for(unsigned n=0;n<2;++n)if(!matches(endX[orientation][n],endY[orientation][n],true)||
        !matches(inland[orientation][2*n],inland[orientation][2*n+1],false))return false;
    return true;
}

// 4C62C0 and 4C6C70 test a water route before linking both landings.
// HYPOTHESIS(player-ferry-crossing): a single backend click picks the first
// straight opposite landing within the original preview's 30-cell search.
inline std::optional<std::pair<uint16_t,uint16_t>> originalPlayerFerryOpposite(
        const OriginalBuildingUpdateContext& c,int x,int y,unsigned orientation){
    if(!originalPlayerShoreSite(c,x,y,orientation))return std::nullopt;
    const auto [dx,dy]=originalShoreOutward[orientation];
    for(int n=3;n<=30;++n){
        const int xx=x+dx*n,yy=y+dy*n;
        if(originalPlayerShoreSite(c,xx,yy,(orientation+2)%4))return std::make_pair(uint16_t(xx),uint16_t(yy));
        const int px=xx+(dx<0),py=yy+(dy<0);
        if(px<0||py<0||px>=int(*c.activeSide)||py>=int(*c.activeSide))break;
        const size_t cell=*c.cropBase+size_t(px)+228u*size_t(py);
        if((c.terrain->at(cell)&0x1004c)!=4||c.terrainOwners->at(cell))break;
    }
    return std::nullopt;
}
// 4B72B0: observed dry square placements. The image word is resolved
// from installed assets by the caller. Checks precede every write.
inline bool originalPlayerBuildingDryFootprint(OriginalBuildingUpdateContext& city,
        uint16_t x,uint16_t y,uint16_t slot,uint32_t image,unsigned side=2,bool saltMine=false){
    if(!slot||!image||(side<1||side>5)||!city.activeSide||!city.cropBase||!city.terrain||
       !city.terrainOwners||!city.resourceGrowth||unsigned(x)+side>*city.activeSide||unsigned(y)+side>*city.activeSide)return false;
    auto& surface=city.resourceGrowth->surface;
    if(city.terrain->size()!=51984||city.terrainOwners->size()!=51984||
       surface.terrain.size()!=51984||surface.image.size()!=51984||
       surface.subTile.size()!=51984||surface.draw.size()!=51984||
       city.resourceGrowth->owners.size()!=51984)return false;
    std::array<size_t,25> cells{};
    for(unsigned dy=0;dy<side;++dy)for(unsigned dx=0;dx<side;++dx){
        const uint64_t cell=uint64_t(*city.cropBase)+x+dx+228u*(y+dy);
        if(cell>=51984||city.terrainOwners->at(cell)!=0)return false;
        const uint32_t terrain=city.terrain->at(cell);
        // 5AC760 requires salt bit 0x40000 on every cell, excludes
        // road, occupied cells, and terrain bit 0x1000.
        if(saltMine?((terrain&0x41048u)!=0x40000u):terrain!=0x80)return false;
        cells[dy*side+dx]=size_t(cell);
    }
    for(unsigned dy=0;dy<side;++dy)for(unsigned dx=0;dx<side;++dx){
        const auto cell=cells[dy*side+dx];
        city.terrain->at(cell)|=8;surface.terrain[cell]=city.terrain->at(cell);
        city.terrainOwners->at(cell)=slot;city.resourceGrowth->owners[cell]=slot;
        surface.image[cell]=image;surface.subTile[cell]=uint8_t((surface.subTile[cell]&0xe0)|(side-1));
        surface.draw[cell]=uint8_t(dx+8*dy+(dy+1==side&&dx==0?0x40:0));
    }
    return true;
}
// 51DE5F..51DEAB -> 4B72B0: a roadblock stamps one road cell with
// flags 0x48, keeping the road bit for destination-directed movement.
// HYPOTHESIS(player-roadblock-site): admit only an unowned ordinary road;
// other original placement predicates and road variants remain unverified.
inline bool originalPlayerRoadblockFootprint(OriginalBuildingUpdateContext& city,
        uint16_t x,uint16_t y,uint16_t slot,uint32_t image){
    if(!slot||!image||!city.activeSide||!city.cropBase||!city.terrain||!city.terrainOwners||!city.resourceGrowth||
       x>=*city.activeSide||y>=*city.activeSide)return false;
    auto& surface=city.resourceGrowth->surface;
    if(city.terrain->size()!=51984||city.terrainOwners->size()!=51984||surface.terrain.size()!=51984||
       surface.image.size()!=51984||surface.subTile.size()!=51984||surface.draw.size()!=51984||
       city.resourceGrowth->owners.size()!=51984)return false;
    const uint64_t cell=uint64_t(*city.cropBase)+x+228u*y;if(cell>=51984||city.terrain->at(cell)!=0xc0||city.terrainOwners->at(cell))return false;
    const uint32_t terrain=(city.terrain->at(cell)&0x93872790u)|0x48u;
    city.terrain->at(cell)=surface.terrain[cell]=terrain;city.terrainOwners->at(cell)=city.resourceGrowth->owners[cell]=slot;
    surface.image[cell]=image;surface.subTile[cell]&=0xe0;surface.draw[cell]=0x40;return true;
}
// 42CEC0/852660: the administrative city is two adjacent 4x4
// pieces under one owner. Validate both before stamping either piece.
// HYPOTHESIS(admin-city-dry-stamp): reuse the ordinary 4x4 dry-cell
// transaction for each descriptor piece; compare with an original placement.
inline bool originalPlayerAdminCityStamp(OriginalBuildingUpdateContext& city,
        uint16_t x,uint16_t y,uint16_t slot,unsigned orientation,const std::array<uint32_t,2>& images){
    if(orientation>1||!slot||!images[0]||!images[1]||!city.activeSide||!city.cropBase||!city.terrain||
       !city.terrainOwners||!city.resourceGrowth)return false;
    const unsigned width=orientation?8:4,height=orientation?4:8;
    if(unsigned(x)+width>*city.activeSide||unsigned(y)+height>*city.activeSide||
       city.terrain->size()!=51984||city.terrainOwners->size()!=51984)return false;
    for(unsigned dy=0;dy<height;++dy)for(unsigned dx=0;dx<width;++dx){
        const uint64_t cell=uint64_t(*city.cropBase)+x+dx+228u*(y+dy);
        if(cell>=51984||city.terrain->at(size_t(cell))!=0x80||city.terrainOwners->at(size_t(cell)))return false;
    }
    // The shared primitive validates all surface planes before any writes.
    const auto& surface=city.resourceGrowth->surface;
    if(surface.terrain.size()!=51984||surface.image.size()!=51984||surface.subTile.size()!=51984||
       surface.draw.size()!=51984||city.resourceGrowth->owners.size()!=51984)return false;
    return originalPlayerBuildingDryFootprint(city,x,y,slot,images[0],4)&&
           originalPlayerBuildingDryFootprint(city,uint16_t(x+(orientation?4:0)),uint16_t(y+(orientation?0:4)),slot,images[1],4);
}
// 4B0B65 / 4B1367 -> 59A180: test the pre-action balance, not
// the model price. A permitted charge can cross the debt floor.
inline bool originalPlayerConstructionFunds(int32_t treasury){return treasury> -2000;}
// 592D60 -> 591AA0(1): the emissary fee uses credit and a strict comparison.
inline bool originalPlayerEmissaryFunds(int32_t treasury,int32_t price){
    return price>=0&&int64_t(treasury)+2000>price;
}
// 4B25CF -> 591AC0(price,4) -> 591BC0. The caller determines the price
// from the installed building model and applies this to a private candidate.
// Missing ledger inputs and negative prices publish no writes.
inline bool originalPlayerBuildingCharge(OriginalBuildingUpdateContext& city,int32_t price){
    if(price<0||!city.treasury||!city.accounting||!city.accounting->buckets)return false;
    auto accounting=*city.accounting;
    auto& bucket=accounting.buckets->expense10534;
    bucket=originalBuildingAdd32(bucket,price);
    accounting.expensesOther=originalBuildingAdd32(accounting.expensesOther,price);
    originalCityRefreshActualBudget(accounting);
    const auto treasury=originalBuildingSub32(*city.treasury,price);
    *city.accounting=std::move(accounting);*city.treasury=treasury;
    return true;
}
struct OriginalGardenTile {size_t at;uint32_t image;uint8_t sub,draw;};
using OriginalGardenPlan=std::vector<OriginalGardenTile>;
// Called after placement or demolition has validated the city layers.
template<class SelectImage>
inline std::optional<OriginalGardenPlan> originalPlayerPlanGarden(const OriginalBuildingUpdateContext& c,
        size_t cell,bool planting,SelectImage&& selectImage){
    const auto& t=*c.terrain;
    const auto& s=c.resourceGrowth->surface;
    // HYPOTHESIS(garden-redraw-extent): redraw the connected patch in
    // map order. An isolated 2x2 and an expanding 3x3 match Xia III.
    // Leave disjoint gardens alone even when they are within two cells.
    const size_t base=*c.cropBase,side=*c.activeSide;
    if(base+(side-1)*228+side>t.size())return std::nullopt;
    std::vector<size_t> patch{cell};
    std::set<size_t> unused{cell};
    for(size_t k=0;k<patch.size();++k){
        const size_t at=patch[k],col=(at-base)%228,row=(at-base)/228;
        const auto visit=[&](size_t n){
            if(t[n]==0xa0&&s.terrain[n]==0xa0&&unused.insert(n).second)patch.push_back(n);
        };
        if(col)visit(at-1);
        if(col+1<side)visit(at+1);
        if(row)visit(at-228);
        if(row+1<side)visit(at+228);
    }
    if(!planting)unused.erase(cell);
    std::sort(patch.begin(),patch.end());
    OriginalGardenPlan plan;
    plan.reserve(patch.size());
    for(const auto origin:patch){
        if(!unused.count(origin))continue;
        const unsigned col=(origin-base)%228,row=(origin-base)/228;
        const auto fits=[&](unsigned width){
            if(col+width>side||row+width>side)return false;
            for(unsigned dy=0;dy<width;++dy)for(unsigned dx=0;dx<width;++dx)
                if(!unused.count(origin+228*dy+dx))return false;
            return true;
        };
        const unsigned width=fits(3)?3:fits(2)?2:1;
        if(width==2&&s.randomByte.size()!=t.size())return std::nullopt;
        const auto variant=originalGardenVariant(col,row,width,width==2?s.randomByte[origin]:0);
        const auto image=selectImage(variant);
        if(!image)return std::nullopt;
        for(unsigned dy=0;dy<width;++dy)for(unsigned dx=0;dx<width;++dx){
            const auto at=origin+228*dy+dx;
            unused.erase(at);
            const auto sub=uint8_t((s.subTile[at]&(width==1?0xf0:0xe0))|(width-1));
            const auto draw=uint8_t(dy*8+dx+((dx==0&&dy+1==width)?0x40:0));
            plan.push_back({at,*image,sub,draw});
        }
    }
    return plan;
}
inline void originalPlayerDrawGarden(OriginalBuildingUpdateContext& c,const OriginalGardenPlan& plan){
    auto& s=c.resourceGrowth->surface;
    for(const auto& tile:plan){
        s.image[tile.at]=c.irrigation->image[tile.at]=tile.image;
        s.subTile[tile.at]=c.irrigation->subTile[tile.at]=tile.sub;
        s.draw[tile.at]=tile.draw;
    }
}

// 4B36F0 lays the new cell. Reuse the same 540140 variants as map
// loading, including the 4B72B0 draw origin at the lower left.
template<class SelectImage>
inline bool originalPlayerPlaceGarden(OriginalBuildingUpdateContext& c,uint16_t x,uint16_t y,
        SelectImage&& selectImage,std::vector<size_t>* changed=nullptr){
    if(!c.activeSide||!c.cropBase||!c.terrain||!c.terrainOwners||!c.resourceGrowth||!c.irrigation||
       !c.movement||!c.buildingModels||!c.buildingModels->count(115)||c.buildingModels->at(115).empty()||
       !c.treasury||!c.accounting||!c.accounting->buckets)return false;
    auto& s=c.resourceGrowth->surface;auto& t=*c.terrain;
    if(t.size()!=51984||c.terrainOwners->size()!=51984||c.resourceGrowth->owners.size()!=51984||
       s.terrain.size()!=51984||s.image.size()!=51984||s.subTile.size()!=51984||s.draw.size()!=51984||
       s.gBEBF3A.size()!=51984||c.irrigation->image.size()!=51984||c.irrigation->subTile.size()!=51984||
       c.irrigation->owners.size()!=51984||c.movement->cells.size()!=51984)return false;
    if(*c.activeSide>228||x<2||y<2||unsigned(x)+2>=*c.activeSide||unsigned(y)+2>=*c.activeSide)return false;
    const size_t cell=size_t(*c.cropBase)+x+228u*y;
    if(cell>=51984||t[cell]!=0x80||s.terrain[cell]!=0x80||c.terrainOwners->at(cell)||
       c.resourceGrowth->owners[cell]||c.irrigation->owners[cell]||c.movement->cells[cell]!=0x10)return false;
    for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx){
        const auto n=size_t(int64_t(cell)+228*dy+dx);
        if(n>=51984||s.gBEBF3A[n]!=s.gBEBF3A[cell])return false;
    }
    const auto plan=originalPlayerPlanGarden(c,cell,true,selectImage);
    if(!plan)return false;
    std::vector<size_t> patch;
    if(changed)for(const auto& tile:*plan)patch.push_back(tile.at);
    if(!originalPlayerConstructionFunds(*c.treasury)||!originalPlayerBuildingCharge(c,c.buildingModels->at(115)[0]))return false;
    t[cell]=s.terrain[cell]=0xa0;
    originalPlayerDrawGarden(c,*plan);
    if(changed)*changed=std::move(patch);
    return true;
}
enum class OriginalPlayerTreeClearRefusal:uint8_t {
    None,MissingContext,OutsideMap,NotTree,RedrawExpands,WaterOrWall,Elevation,Normalisation,Ground,Funds
};
enum class OriginalPlayerRoadRefusal:uint8_t {
    None,MissingContext,OutsideMap,NotPlain,WaterOrWall,Elevation,Ground,Funds
};
// 53EC90 outcome for one cell of the road redraw rectangle. `image` is a new
// 0x00FE9880 word; `keep` is the proven determinate no-write gate (0x8C008
// skip, 4B6F90's subTile-0x80 decline), which leaves the loaded art in place.
struct OriginalPlayerRoadArt {
    std::optional<uint32_t> image;
    bool keep=false;
};
// 4B1250 type 22 uses the same 4B29C0(0) -> 4B2D00 single-cell transaction as
// clearing. The supplied single-cell road pair changes only terrain 0x80->0xC0
// and charges model 22's price (2); the other five parsed arrays are equal.
// FUN_00540300/4B6F90 then selects 0x61E-family road art from the neighbouring
// 0x40 bits, so the new cell and adjacent road cells are reselected together.
// A neighbour whose own 53ECB2 gate declines keeps its art; that is not a
// placement refusal (observed at Qin (46,71) and (46,68), 0x100000C8).
// HYPOTHESIS(road-placement-checks): the dry 0x80 cell, zero owner, passable
// 0x10 movement and flat 3x3 height with no water/wall ring are the bounded
// player checks. A new road may begin as an isolated segment. The exact
// original refusals beyond the saved terrain delta remain untraced.
template<class SelectImage>
inline OriginalPlayerRoadRefusal originalPlayerPlaceRoad(OriginalBuildingUpdateContext& city,
        uint16_t x,uint16_t y,SelectImage&& selectImage){
    using Refusal=OriginalPlayerRoadRefusal;
    if(!city.activeSide||!city.cropBase||!city.terrain||!city.terrainOwners||!city.resourceGrowth||
       !city.irrigation||!city.movement||!city.buildingModels||!city.buildingModels->count(22)||
       !city.treasury||!city.accounting||!city.accounting->buckets)return Refusal::MissingContext;
    auto& growth=*city.resourceGrowth;auto& surface=growth.surface;auto& terrain=*city.terrain;
    if(surface.terrain.size()!=51984||surface.image.size()!=51984||surface.subTile.size()!=51984||
       surface.draw.size()!=51984||surface.gBEBF3A.size()!=51984||
       terrain.size()!=51984||city.terrainOwners->size()!=51984||growth.owners.size()!=51984||
       city.irrigation->image.size()!=51984||city.irrigation->subTile.size()!=51984||
       city.irrigation->owners.size()!=51984||city.movement->cells.size()!=51984)return Refusal::MissingContext;
    const unsigned side=*city.activeSide;
    if(side>228||x==0||y==0||unsigned(x)+1>=side||unsigned(y)+1>=side)return Refusal::OutsideMap;
    const size_t cell=size_t(*city.cropBase)+x+228u*y;
    const uint32_t before=terrain[cell];
    // Older native cities allowed a dry market. Let the player extend the
    // road through its aisle at normal cost, preserving all pavement art,
    // owners, stalls and orders. Loading the city never performs this edit.
    const auto owner=city.terrainOwners->at(cell);
    if(before==0x88&&surface.terrain[cell]==before&&growth.owners[cell]==owner&&
       city.irrigation->owners[cell]==owner&&originalOwnedMarketAisle(city.buildings?&*city.buildings:nullptr,owner,x,y)){
        const int32_t price=city.buildingModels->at(22)[0];
        if(price<0||!originalPlayerConstructionFunds(*city.treasury))return Refusal::Funds;
        if(!originalPlayerBuildingCharge(city,price))return Refusal::MissingContext;
        terrain[cell]=surface.terrain[cell]=before|0x40;
        city.movement->cells[cell]=4;
        return Refusal::None;
    }
    if(before!=0x80||surface.terrain[cell]!=before||city.terrainOwners->at(cell)||growth.owners[cell]||
       city.irrigation->owners[cell]||city.movement->cells[cell]!=0x10)return Refusal::NotPlain;
    const int height=int8_t(surface.gBEBF3A[cell]);
    for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx){
        if(!dx&&!dy)continue;
        const size_t n=size_t(int64_t(cell)+228*dy+dx);
        if(surface.gBEBF3A[n]!=uint8_t(height)||(terrain[n]&0x94800u))return
            (terrain[n]&0x94800u)?Refusal::WaterOrWall:Refusal::Elevation;
    }
    const uint32_t after=(before&0x93872790u)|0x40u;
    auto planned=surface;planned.terrain[cell]=after;planned.subTile[cell]&=0xe0;
    std::vector<std::pair<size_t,OriginalPlayerRoadArt>> images;
    images.emplace_back(cell,OriginalPlayerRoadArt{});
    for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx){
        if(!dx&&!dy)continue;
        const size_t n=size_t(int64_t(cell)+228*dy+dx);
        if(planned.terrain[n]&0x40)images.emplace_back(n,OriginalPlayerRoadArt{});
    }
    for(auto& entryImage:images){
        auto art=selectImage(static_cast<const OriginalTerrainState&>(planned),entryImage.first);
        // The new road itself must receive art. An adjacent road whose 53EC90
        // chain determinately writes nothing keeps the art it already has.
        if(!art.image&&(!art.keep||entryImage.first==cell))return Refusal::Ground;
        entryImage.second=art;
    }
    const int32_t price=city.buildingModels->at(22)[0];
    if(price<0||!originalPlayerConstructionFunds(*city.treasury))return Refusal::Funds;
    if(!originalPlayerBuildingCharge(city,price))return Refusal::MissingContext;
    terrain[cell]=surface.terrain[cell]=after;
    surface.subTile[cell]=city.irrigation->subTile[cell]=uint8_t(planned.subTile[cell]);
    surface.draw[cell]|=0x40;
    surface.image[cell]=city.irrigation->image[cell]=*images.front().second.image;
    for(size_t n=1;n<images.size();++n)if(images[n].second.image)
        surface.image[images[n].first]=city.irrigation->image[images[n].first]=*images[n].second.image;
    city.movement->cells[cell]=4;
    return Refusal::None;
}
// 4B1250 type 23 -> 4B29C0(0) -> 4B2D00 for one unowned dry tree cell:
// 4B3640 clears the tree bit and adjusts the cell bytes, 53E870(rect,3)
// redraws the cell through 53EAA0/53EC90, and 4B25CF charges
// count*44CC50(23) to the construction bucket. 5AD440 gives 0x10 to the
// tree and the cleared cell alike, so movement is unchanged.
// selectImage(cleared,cell) returns the 53EC90 image word for the cleared
// surface or nullopt. Every check precedes the first write.
// HYPOTHESIS(clear-land-snapshot-current): 4B2D00 first restores terrain,
// feature, owners and unowned images from the 5EF2C0 drag snapshot and
// redraws walls map-wide (4BC160/4B67B0); with no preview that snapshot is
// the committed state, so those passes and the 8C7270/8C7258 manager
// refresh write nothing. Neighbour redraw cases that would write beyond the
// cleared cell are refused instead of approximated.
// HYPOTHESIS(clear-land-funds-gate): like player placement, clearing is
// refused when the pre-action treasury is at or below the debt floor.
template<class SelectImage>
inline OriginalPlayerTreeClearRefusal originalPlayerClearTree(OriginalBuildingUpdateContext& city,
        uint16_t x,uint16_t y,SelectImage&& selectImage){
    using Refusal=OriginalPlayerTreeClearRefusal;
    if(!city.activeSide||!city.cropBase||!city.terrain||!city.terrainOwners||!city.resourceGrowth||!city.irrigation||
       !city.movement||!city.buildingModels||!city.buildingModels->count(23)||!city.treasury||
       !city.accounting||!city.accounting->buckets)return Refusal::MissingContext;
    auto& growth=*city.resourceGrowth;auto& surface=growth.surface;auto& terrain=*city.terrain;
    if(surface.terrain.size()!=51984||surface.image.size()!=51984||surface.subTile.size()!=51984||
       surface.draw.size()!=51984||surface.gBEBF3A.size()!=51984||
       terrain.size()!=51984||city.terrainOwners->size()!=51984||growth.owners.size()!=51984||
       city.irrigation->image.size()!=51984||city.irrigation->subTile.size()!=51984||
       city.irrigation->owners.size()!=51984||city.movement->cells.size()!=51984)return Refusal::MissingContext;
    const unsigned side=*city.activeSide;
    if(side>228||x==0||y==0||unsigned(x)+1>=side||unsigned(y)+1>=side)return Refusal::OutsideMap;
    const uint64_t at=uint64_t(*city.cropBase)+x+228u*y;
    if(at<229||at+229>=51984||uint64_t(*city.cropBase)+229u*(side-1)>=51984)return Refusal::OutsideMap;
    const size_t cell=size_t(at);const uint32_t before=terrain[cell];
    if((before&~0x80u)!=1||city.terrainOwners->at(cell)||growth.owners[cell]||city.irrigation->owners[cell]||
       city.movement->cells[cell]!=0x10)return Refusal::NotTree;
    // 53E6C0 grows the redraw rectangle across an orthogonal edge cell.
    for(const int offset:{-228,228,-1,1}){const size_t n=size_t(int64_t(cell)+offset);const uint32_t t=terrain[n];
        if(!(t&0x80000)&&((t&0x80101022)||((t&0x200)&&(surface.draw[n]==1||(t&0x800000)))))return Refusal::RedrawExpands;}
    // 5251D0 and 4B64F0 redraw channels and walls in the rectangle plus one.
    for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx)
        if(terrain[size_t(int64_t(cell)+228*dy+dx)]&0x4800)return Refusal::WaterOrWall;
    // 53EAE0/4740D0/53EBFE leave a cell with no higher neighbour flat and
    // keep its height when the default-mode clamp is already satisfied.
    {
        const int height=int8_t(surface.gBEBF3A[cell]);int low=16,high=0;
        for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx){if(!dx&&!dy)continue;
            const int h=int8_t(surface.gBEBF3A[size_t(int64_t(cell)+228*dy+dx)]);
            if(h>height)return Refusal::Elevation;low=std::min(low,h);high=std::max(high,h);}
        if(std::max(std::min(height,low+2),high-2)!=height)return Refusal::Elevation;
    }
    // 53E870 flag 1 runs 473C00 over the whole active map first.
    for(unsigned yy=0;yy<side;++yy)for(unsigned xx=0;xx<side;++xx){
        const uint32_t t=terrain[size_t(*city.cropBase)+xx+228u*yy];
        if((t&0x200)?(t&0x80):(t&0x800400))return Refusal::Normalisation;}
    // 4B3640: tree mask, 471D20 is false without terrain bit 2.
    const uint32_t after=before&0x93872792u;
    const uint8_t subTile=uint8_t(surface.subTile[cell]&0x70);
    const uint8_t draw=uint8_t(((surface.subTile[cell]&0xf)?0:surface.draw[cell])|0x40);
    auto cleared=surface;cleared.terrain=terrain;cleared.terrain[cell]=after;
    cleared.subTile[cell]=subTile;cleared.draw[cell]=draw;
    const std::optional<uint32_t> image=selectImage(static_cast<const OriginalTerrainState&>(cleared),cell);
    if(!image)return Refusal::Ground;
    const int32_t price=city.buildingModels->at(23)[0];
    if(price<0||!originalPlayerConstructionFunds(*city.treasury))return Refusal::Funds;
    if(!originalPlayerBuildingCharge(city,price))return Refusal::MissingContext;
    terrain[cell]=surface.terrain[cell]=after;
    surface.subTile[cell]=city.irrigation->subTile[cell]=subTile;surface.draw[cell]=draw;
    surface.image[cell]=city.irrigation->image[cell]=*image;
    return Refusal::None;
}
enum class OriginalPlayerDemolishRefusal:uint8_t {
    None,MissingContext,OutsideMap,NothingToClear,Indestructible,EndpointRoad,Ground,Funds
};
struct OriginalPlayerDemolishResult {
    OriginalPlayerDemolishRefusal refusal=OriginalPlayerDemolishRefusal::None;
    uint16_t clearedCells=0;
    std::vector<size_t> retiredSlots;
};
// 4B1250 type 23 -> 4B2D00 -> 4B3640 / 42D70E: Clear Land / Demolish tool.
// HYPOTHESIS(player-demolish-cell): clears unowned gardens (0xA0), unowned
// ordinary roads (0xC0, excluding entry/exit endpoints), roadblocks (126,
// restoring road 0xC0), ruins (161), and ordinary player buildings (including
// houses, fields, industries, services, markets and administrative city).
// Monument roots/parts (76..84, 92..93, 253..268) are refused as
// indestructible. Charges model 23 price (2) per cleared cell on dry land.
inline bool originalPlayerIsMonumentType(uint16_t type){
    return (type>=76&&type<=84)||type==92||type==93||(type>=253&&type<=268);
}
// Shared with the UI: clicking a stall (including an empty one) selects
// its entire market. Callers only pass a validated owner with live records.
inline size_t originalPlayerDemolishRoot(const OriginalBuildingUpdateContext& city,size_t owner){
    const auto& b=city.buildings->at(owner);
    const auto& in=city.buildingInputs->at(owner);
    if((b.type==62||(b.type>=64&&b.type<=71))&&in.parentSlot&&*in.parentSlot&&
       city.buildings->count(*in.parentSlot)&&city.buildingInputs->count(*in.parentSlot))return *in.parentSlot;
    return owner;
}
inline std::set<size_t> originalPlayerDemolishSlots(const OriginalBuildingUpdateContext& city,size_t root){
    std::set<size_t> slots{root};
    const uint16_t type=city.buildings->at(root).type;
    if(type==59||type==60)
        for(const auto& [s,in]:*city.buildingInputs)
            if(s!=root&&in.alive&&in.parentSlot&&*in.parentSlot==uint32_t(root))slots.insert(s);
    return slots;
}
template<class SelectGroundImage,class SelectRoadArt>
inline OriginalPlayerDemolishResult originalPlayerDemolishCell(OriginalBuildingUpdateContext& city,
        uint16_t x,uint16_t y,SelectGroundImage&& selectGroundImage,SelectRoadArt&& selectRoadArt,
        const std::function<std::optional<uint32_t>(uint8_t)>& gardenArt={}){
    using Refusal=OriginalPlayerDemolishRefusal;
    OriginalPlayerDemolishResult res;
    if(!city.activeSide||!city.cropBase||!city.terrain||!city.terrainOwners||!city.resourceGrowth||
       !city.irrigation||!city.movement||!city.buildingModels||!city.buildingModels->count(23)||
       !city.treasury||!city.accounting||!city.accounting->buckets){
        res.refusal=Refusal::MissingContext;return res;
    }
    auto& growth=*city.resourceGrowth;auto& surface=growth.surface;auto& terrain=*city.terrain;
    if(surface.terrain.size()!=51984||surface.image.size()!=51984||surface.subTile.size()!=51984||
       surface.draw.size()!=51984||surface.gBEBF3A.size()!=51984||
       terrain.size()!=51984||city.terrainOwners->size()!=51984||growth.owners.size()!=51984||
       city.irrigation->image.size()!=51984||city.irrigation->subTile.size()!=51984||
       city.irrigation->owners.size()!=51984||city.movement->cells.size()!=51984){
        res.refusal=Refusal::MissingContext;return res;
    }
    const unsigned side=*city.activeSide;
    if(side>228||x==0||y==0||unsigned(x)+1>=side||unsigned(y)+1>=side){
        res.refusal=Refusal::OutsideMap;return res;
    }
    const uint64_t at=uint64_t(*city.cropBase)+x+228u*y;
    if(at>=51984){res.refusal=Refusal::OutsideMap;return res;}
    const size_t cell=size_t(at);
    const int32_t unitPrice=city.buildingModels->at(23)[0];
    if(unitPrice<0||!originalPlayerConstructionFunds(*city.treasury)){
        res.refusal=Refusal::Funds;return res;
    }
    const uint16_t owner=city.terrainOwners->at(cell);
    // Case 1: Unowned cell — garden (0xA0) or ordinary road (0xC0).
    if(!owner){
        const uint32_t before=terrain[cell];
        if(before==0xA0u){
            // Removing the draw origin must neither erase surviving cells
            // nor leave a multi-tile picture spanning the cleared square.
            const auto remaining=originalPlayerPlanGarden(city,cell,false,[&](uint8_t v){
                return gardenArt?gardenArt(v):std::nullopt;
            });
            if(!remaining){res.refusal=Refusal::Ground;return res;}
            auto planned=surface;planned.terrain=terrain;
            planned.terrain[cell]=0x80u;planned.subTile[cell]&=0xe0u;planned.draw[cell]=0x40u;
            const std::optional<uint32_t> img=selectGroundImage(static_cast<const OriginalTerrainState&>(planned),cell);
            if(!img){res.refusal=Refusal::Ground;return res;}
            if(!originalPlayerBuildingCharge(city,unitPrice)){res.refusal=Refusal::MissingContext;return res;}
            terrain[cell]=surface.terrain[cell]=0x80u;
            surface.subTile[cell]=city.irrigation->subTile[cell]=planned.subTile[cell];
            surface.draw[cell]=planned.draw[cell];
            surface.image[cell]=city.irrigation->image[cell]=*img;
            city.movement->cells[cell]=0x10;
            originalPlayerDrawGarden(city,*remaining);
            res.clearedCells=1;return res;
        }
        if(before==0xC0u){
            if(city.roadEndpoints){
                if((int(x)==city.roadEndpoints->at(0)&&int(y)==city.roadEndpoints->at(1))||
                   (int(x)==city.roadEndpoints->at(2)&&int(y)==city.roadEndpoints->at(3))){
                    res.refusal=Refusal::EndpointRoad;return res;
                }
            }
            auto planned=surface;planned.terrain=terrain;
            planned.terrain[cell]=0x80u;planned.subTile[cell]&=0xe0u;planned.draw[cell]|=0x40u;
            const std::optional<uint32_t> img=selectGroundImage(static_cast<const OriginalTerrainState&>(planned),cell);
            if(!img){res.refusal=Refusal::Ground;return res;}
            std::vector<std::pair<size_t,OriginalPlayerRoadArt>> adjRoads;
            for(int dy=-1;dy<=1;++dy)for(int dx=-1;dx<=1;++dx){
                if(!dx&&!dy)continue;
                const size_t n=size_t(int64_t(cell)+228*dy+dx);
                if(n<51984&&(planned.terrain[n]&0x40u)){
                    auto art=selectRoadArt(static_cast<const OriginalTerrainState&>(planned),n);
                    if(!art.image&&!art.keep){res.refusal=Refusal::Ground;return res;}
                    adjRoads.emplace_back(n,art);
                }
            }
            if(!originalPlayerBuildingCharge(city,unitPrice)){res.refusal=Refusal::MissingContext;return res;}
            terrain[cell]=surface.terrain[cell]=0x80u;
            surface.subTile[cell]=city.irrigation->subTile[cell]=planned.subTile[cell];
            surface.draw[cell]=planned.draw[cell];
            surface.image[cell]=city.irrigation->image[cell]=*img;
            for(const auto& [n,art]:adjRoads)if(art.image)
                surface.image[n]=city.irrigation->image[n]=*art.image;
            city.movement->cells[cell]=0x10;
            res.clearedCells=1;return res;
        }
        res.refusal=Refusal::NothingToClear;return res;
    }
    // Case 2: Owned building cell.
    if(!city.buildings||!city.buildingInputs||!city.buildings->count(owner)||!city.buildingInputs->count(owner)){
        res.refusal=Refusal::MissingContext;return res;
    }
    const auto& b=city.buildings->at(owner);
    if(originalPlayerIsMonumentType(b.type)){res.refusal=Refusal::Indestructible;return res;}
    // Subcase 2a: Roadblock (type 126) restores ordinary road 0xC0.
    if(b.type==126){
        auto planned=surface;planned.terrain=terrain;
        planned.terrain[cell]=0xC0u;planned.subTile[cell]&=0xe0u;planned.draw[cell]|=0x40u;
        const auto art=selectRoadArt(static_cast<const OriginalTerrainState&>(planned),cell);
        if(!art.image){res.refusal=Refusal::Ground;return res;}
        if(!originalPlayerBuildingCharge(city,unitPrice)){res.refusal=Refusal::MissingContext;return res;}
        city.buildingInputs->at(owner).alive=0;
        if(city.buildingLinks)city.buildingLinks->erase(owner);
        if(city.disasters)city.disasters->destroyedBuildings.push_back(owner);
        city.terrainOwners->at(cell)=growth.owners[cell]=city.irrigation->owners[cell]=0;
        terrain[cell]=surface.terrain[cell]=0xC0u;
        surface.subTile[cell]=city.irrigation->subTile[cell]=planned.subTile[cell];
        surface.draw[cell]=planned.draw[cell];
        surface.image[cell]=city.irrigation->image[cell]=*art.image;
        city.movement->cells[cell]=4;
        city.buildingRedraws.insert(owner);
        res.clearedCells=1;res.retiredSlots.push_back(owner);return res;
    }
    // Subcase 2b: Ordinary building (including houses, farms, fields, industries, services, ruins, admin city, markets).
    // Collect all slots belonging to this building (if a market or stall, collect parent + children).
    const size_t root=originalPlayerDemolishRoot(city,owner);
    const auto slotSet=originalPlayerDemolishSlots(city,root);
    std::vector<size_t> slotsToRetire{root};
    for(const auto slot:slotSet)if(slot!=root)slotsToRetire.push_back(slot);
    std::vector<size_t> cells;
    for(size_t idx=0;idx<51984;++idx){
        if(slotSet.count(city.terrainOwners->at(idx)))cells.push_back(idx);
    }
    if(cells.empty()){res.refusal=Refusal::NothingToClear;return res;}
    auto planned=surface;planned.terrain=terrain;
    for(size_t cidx:cells){
        if(terrain[cidx]&4u){res.refusal=Refusal::Indestructible;return res;}
        planned.terrain[cidx]=0x80u;planned.subTile[cidx]&=0xe0u;planned.draw[cidx]|=0x40u;
    }
    std::vector<uint32_t> groundImages;groundImages.reserve(cells.size());
    for(size_t cidx:cells){
        const std::optional<uint32_t> img=selectGroundImage(static_cast<const OriginalTerrainState&>(planned),cidx);
        if(!img){res.refusal=Refusal::Ground;return res;}
        groundImages.push_back(*img);
    }
    const int64_t totalPrice=int64_t(unitPrice)*int64_t(cells.size());
    if(totalPrice>INT32_MAX||!originalPlayerBuildingCharge(city,int32_t(totalPrice))){
        res.refusal=Refusal::MissingContext;return res;
    }
    for(size_t s:slotsToRetire){
        auto& inp=city.buildingInputs->at(s);
        const auto& bf=city.buildings->at(s);
        if(originalBuildingIsHouse(bf.type)&&inp.residents&&city.populationTotal){
            *city.populationTotal=std::max(0,originalBuildingSub32(*city.populationTotal,inp.residents));
            if(city.populationPeak)*city.populationPeak=std::max(*city.populationPeak,*city.populationTotal);
            inp.residents=0;inp.houseInUse=0;
        }
        inp.alive=0;
        if(city.buildingLinks)city.buildingLinks->erase(s);
        if(city.houses)city.houses->erase(s);
        if(city.disasters)city.disasters->destroyedBuildings.push_back(s);
        city.buildingRedraws.insert(s);
    }
    for(size_t k=0;k<cells.size();++k){
        const size_t cidx=cells[k];
        city.terrainOwners->at(cidx)=growth.owners[cidx]=city.irrigation->owners[cidx]=0;
        terrain[cidx]=surface.terrain[cidx]=0x80u;
        surface.subTile[cidx]=city.irrigation->subTile[cidx]=planned.subTile[cidx];
        surface.draw[cidx]=planned.draw[cidx];
        surface.image[cidx]=city.irrigation->image[cidx]=groundImages[k];
        city.movement->cells[cidx]=0x10;
    }
    res.clearedCells=uint16_t(cells.size());
    res.retiredSlots=std::move(slotsToRetire);
    return res;
}
} // namespace game_lab
