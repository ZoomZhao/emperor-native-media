// SPDX-License-Identifier: MIT
#include "original_shovel_resource.hpp"
#include <cassert>
#include <iostream>

namespace {
using namespace game_lab;
using shovel_detail::Bytes;
using Vec=std::vector<uint8_t>;
constexpr size_t raw=512,extent=1024,pe=64,opt=88;
constexpr uint32_t base=0x4000,dir=0x80000000;
void put(Vec& v,size_t at,uint32_t n,size_t width=4){
    for(size_t i=0;i<width;++i)v.at(at+i)=uint8_t(n>>(8*i));
}
Vec synthetic(bool plus=false){
    Vec v(raw+extent);
    put(v,0,0x5a4d,2);put(v,60,pe);put(v,pe,0x4550);put(v,pe+6,1,2);
    const size_t optSize=plus?240:224, d=opt+(plus?112:96), sec=opt+optSize;
    put(v,pe+20,optSize,2);put(v,opt,plus?0x20b:0x10b,2);
    put(v,d-4,16);put(v,d+16,base);put(v,d+20,extent);
    put(v,sec+12,base);put(v,sec+16,extent);put(v,sec+20,raw);
    auto node=[&](size_t at,uint16_t id,uint32_t next){
        put(v,raw+at+14,1,2);put(v,raw+at+16,id);put(v,raw+at+20,next);
    };
    node(0,1,dir|0x20);put(v,raw+14,2,2);
    put(v,raw+24,12);put(v,raw+28,dir|0x40);
    node(0x20,1,dir|0x60);node(0x40,130,dir|0x80);
    node(0x60,1033,0xa0);node(0x80,1033,0xb0);
    put(v,raw+0xa0,base+0x100);put(v,raw+0xa4,308);
    put(v,raw+0xb0,base+0xc0);put(v,raw+0xb4,20);
    const auto group=raw+0xc0;
    put(v,group+2,2,2);put(v,group+4,1,2);put(v,group+6,32,2);put(v,group+8,64,2);
    put(v,group+10,1,2);put(v,group+12,1,2);put(v,group+14,308);put(v,group+18,1,2);
    const auto dib=raw+0x100;
    put(v,dib,5,2);put(v,dib+2,26,2);put(v,dib+4,40);put(v,dib+8,32);put(v,dib+12,64);
    put(v,dib+16,1,2);put(v,dib+18,1,2);put(v,dib+48,0x00ffffff);
    // Synthetic pixels only: top pixel 2 white, top left transparent, rest black.
    v[dib+52+31*4]=0x20;v[dib+180+31*4]=0x80;
    return v;
}
Bytes view(const Vec& v){return {v.data(),v.size()};}
void expectNoResource(Vec v,size_t at,uint32_t value){
    put(v,at,value);
    assert(!shovel_detail::extract(view(v)).data);
}
} // namespace

int main(int argc,char** argv){
    const auto v=synthetic();
    for(bool plus:{false,true}){
        const auto image=synthetic(plus);
        const auto resource=shovel_detail::extract(view(image));
        assert(resource.size==308&&!shovel_detail::matchesOriginal(resource));
        const auto p=decodeShovelPixels(resource);
        assert(p&&p->hotX==5&&p->hotY==26);
        assert(p->rgba[3]==0&&p->rgba[8]==255&&p->rgba[11]==255&&
            p->rgba[4*32*31]==0&&p->rgba[4*32*31+3]==255);
    }
    for(size_t cut=0;cut<v.size();++cut)assert(!shovel_detail::extract({v.data(),cut}).data);
    expectNoResource(v,60,0xffffffff);                // invalid PE offset
    expectNoResource(v,opt+92,2);                     // absent resource data directory
    expectNoResource(v,opt+112,0);                    // missing resource RVA
    expectNoResource(v,opt+116,0xffffffff);           // resource size limit
    expectNoResource(v,312+20,0xfffffff0);             // section data out of file
    expectNoResource(v,raw+14,0xffff);                 // impossible child count
    expectNoResource(v,raw+20,0x20);                   // type is not a directory
    expectNoResource(v,raw+24,1);                     // duplicate type
    expectNoResource(v,raw+0x40+20,0xffffffff);        // invalid name offset
    expectNoResource(v,raw+0x80+20,dir|0xb0);          // invalid language child
    expectNoResource(v,raw+0xa0,0x100);               // cursor data outside section
    expectNoResource(v,raw+0xa4,307);                 // wrong cursor size
    expectNoResource(v,raw+0xb0,base+extent-10);       // group overruns section
    expectNoResource(v,raw+0xc0+14,309);               // incompatible group entry
    auto bad=v;
    bad[raw+0x100+52+31*4]|=0x80;                    // destination inversion
    assert(!decodeShovelPixels(shovel_detail::extract(view(bad))));
    bad=v;put(bad,raw+0x100,32,2);                    // hotspot outside image
    assert(!decodeShovelPixels(shovel_detail::extract(view(bad))));
    bad=v;put(bad,raw+0x100+8,0xffffffff);            // invalid width
    assert(!decodeShovelPixels(shovel_detail::extract(view(bad))));
    assert(!loadOriginalShovelPixels(nullptr));
    assert(!loadOriginalShovelPixels("relative.exe"));
    assert(!loadOriginalShovelPixels("/"));
    assert(!loadOriginalShovelPixels("/dev/null"));
    for(int i=1;i<argc;++i){
        const auto p=loadOriginalShovelPixels(argv[i]);
        assert(p&&p->hotX==5&&p->hotY==26);
    }
    std::cout<<"PASS: bounded PE32/PE32+ cursor extraction, original authentication, absent input and malformed resources\n";
}
