#pragma once
#include "original_figure_update.hpp"
#include "original_map.hpp"

namespace game_lab {
struct OriginalCampaignFigurePool {
    std::vector<OriginalFigure> figures;
    std::vector<uint16_t> cellHeads;
};
// HYPOTHESIS(campaign-fish-allocation): 4EB3E0 uses the eight Scenario6
// pairs from the MAP, the ordinary allocator and 418759's frame draw. This
// returns represented figure fields only; unrepresented constructor bytes and
// nonempty pre-existing pools still require their own factory bindings.
inline std::optional<OriginalCampaignFigurePool> originalCampaignFishFromMap(
    const std::vector<uint8_t>& map,unsigned side,OriginalFigureSavedServices& services){
    constexpr size_t xOffset=56+0x280,yOffset=56+0x290;
    if(map.size()<yOffset+16||!side||side>228||!services.allocationSerial||
       (services.randomHistory&&services.randomHistory->cursor>=100))return std::nullopt;
    auto next=services;OriginalCampaignFigurePool out;out.cellHeads.assign(51984,0);
    const size_t crop=(228-side)/2*229;
    for(unsigned i=0;i<8;++i){const int x=detail::i16(map.data()+xOffset+2*i),y=detail::i16(map.data()+yOffset+2*i);
        if(x<=0||y<=0)continue;const size_t cell=crop+size_t(x)+228u*size_t(y);
        if(x>=int(side)||y>=int(side)||cell+229>=51984)return std::nullopt;
        OriginalFigure f;f.slot=out.figures.size()+1;f.type=f.alive=f.freeMovement=1;f.progress=f.effectFrame=20;
        f.x=f.priorX=f.homeX=f.destinationX=int16_t(x);f.y=f.priorY=f.homeY=f.destinationY=int16_t(y);
        f.cell=uint32_t(cell);f.subX=int16_t(x*20);f.subY=int16_t(y*20);
        f.allocationSerial=uint16_t((*next.allocationSerial)++);
        f.allocationPhase=f.allocationPhaseCopy=uint8_t(originalFigureRandomNext(next)&3);
        f.effectKind=13;f.effectFlags=36;f.effectX=f.effectY=64;f.frame=uint8_t(originalFigureRandomNext(next)&31);
        auto& head=out.cellHeads[cell+229];if(!head)head=uint16_t(f.slot);
        else{size_t tail=head;while(out.figures[tail-1].next)tail=out.figures[tail-1].next;out.figures[tail-1].next=uint16_t(f.slot);}
        out.figures.push_back(f);
    }
    services=std::move(next);return out;
}
}
