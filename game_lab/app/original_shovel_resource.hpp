// SPDX-License-Identifier: MIT
#pragma once
// Read one public PE resource tree, not executable code. No resource bytes
// ship; the SHA-256 identifies the exact locally supplied original payload.
#include <CommonCrypto/CommonDigest.h>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <fcntl.h>
#include <optional>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

namespace game_lab {
namespace shovel_detail {
struct Bytes {
    const uint8_t* data=nullptr;
    size_t size=0;
    bool has(size_t at,size_t n) const {return at<=size&&n<=size-at;}
    uint16_t u16(size_t at) const {return uint16_t(data[at])|(uint16_t(data[at+1])<<8);}
    uint32_t u32(size_t at) const {return uint32_t(u16(at))|(uint32_t(u16(at+2))<<16);}
    Bytes sub(size_t at,size_t n) const {return has(at,n)?Bytes{data+at,n}:Bytes{};}
};

// Confine offsets to the declared resource directory. Only the three
// numeric levels type/name/language are followed, never strings or cycles.
inline std::optional<uint32_t> child(Bytes tree,uint32_t dir,uint16_t id,bool directory) {
    if(!tree.has(dir,16))return {};
    const size_t named=tree.u16(dir+12), count=tree.u16(dir+14);
    const size_t start=size_t(dir)+16;
    if(named+count>4096||!tree.has(start,(named+count)*8))return {};
    std::optional<uint32_t> found;
    for(size_t i=named;i<named+count;++i){
        const size_t at=start+i*8;
        if(tree.u32(at)!=id)continue;
        const auto v=tree.u32(at+4);
        if(found||bool(v&0x80000000u)!=directory)return {};
        found=v&0x7fffffffu;
    }
    return found;
}

inline Bytes extract(Bytes file) {
    if(!file.has(0,64)||file.u16(0)!=0x5a4d)return {};
    const size_t pe=file.u32(60);
    if(pe<64||!file.has(pe,24)||file.u32(pe)!=0x4550)return {};
    const size_t opt=pe+24, optSize=file.u16(pe+20);
    const size_t nSections=file.u16(pe+6);
    if(optSize<2||!file.has(opt,optSize)||!nSections||nSections>96)return {};
    const auto magic=file.u16(opt);
    const size_t directories=magic==0x10b?96:magic==0x20b?112:0;
    if(!directories||optSize<directories+24||file.u32(opt+directories-4)<3)return {};
    const auto base=file.u32(opt+directories+16), nBytes=file.u32(opt+directories+20);
    const size_t sections=opt+optSize;
    if(!base||nBytes<16||nBytes>8*1024*1024||!file.has(sections,nSections*40))return {};
    Bytes tree;
    for(size_t i=0;i<nSections;++i){
        const size_t at=sections+i*40;
        const auto address=file.u32(at+12), rawSize=file.u32(at+16), raw=file.u32(at+20);
        if(base<address||base-address>=rawSize)continue;
        const size_t delta=base-address;
        if(tree.data||nBytes>rawSize-delta||raw<sections+nSections*40||
            !file.has(raw,rawSize))return {};
        tree=file.sub(size_t(raw)+delta,nBytes);
    }
    if(!tree.data)return {};
    const auto resource=[&](uint16_t type,uint16_t id,uint32_t size)->Bytes{
        const auto t=child(tree,0,type,true);
        const auto n=t?child(tree,*t,id,true):std::nullopt;
        const auto d=n?child(tree,*n,1033,false):std::nullopt;
        if(!d||!tree.has(*d,16))return {};
        const auto rva=tree.u32(*d);
        if(rva<base||tree.u32(*d+4)!=size||tree.u32(*d+12)!=0)return {};
        return tree.sub(rva-base,size);
    };
    // One language-1033 cursor group containing one 32×32, 1-bit resource.
    const auto group=resource(12,130,20);
    if(!group.data||group.u16(0)!=0||group.u16(2)!=2||group.u16(4)!=1||
        group.u16(6)!=32||group.u16(8)!=64||group.u16(10)!=1||group.u16(12)!=1||
        group.u32(14)!=308||group.u16(18)!=1)return {};
    return resource(1,1,308);
}

inline bool matchesOriginal(Bytes resource) {
    if(resource.size!=308)return false;
    constexpr std::array<uint8_t,32> expected={
        0x53,0xfa,0x30,0x31,0x26,0xb6,0xd3,0x85,0x28,0x1a,0xe7,0x32,0x28,0xfe,0xea,0xba,
        0x0e,0x7a,0xd7,0x09,0xef,0xa4,0x74,0xa8,0xf8,0xa5,0x00,0x89,0xe2,0x31,0xe0,0x9e
    };
    std::array<uint8_t,32> actual{};
    CC_SHA256(resource.data,CC_LONG(resource.size),actual.data());
    return actual==expected;
}

inline std::vector<uint8_t> readFile(const char* path) {
    if(!path||path[0]!='/')return {};
    struct Fd {int value;~Fd(){if(value>=0)close(value);}} fd{open(path,O_RDONLY|O_CLOEXEC|O_NONBLOCK)};
    struct stat info{};
    if(fd.value<0||fstat(fd.value,&info)!=0||!S_ISREG(info.st_mode)||info.st_size<64||
        info.st_size>64*1024*1024)return {};
    std::vector<uint8_t> bytes(size_t(info.st_size));
    size_t pos=0;
    while(pos<bytes.size()){
        const auto count=read(fd.value,bytes.data()+pos,bytes.size()-pos);
        if(count<=0)return {};
        pos+=size_t(count);
    }
    return bytes;
}
} // namespace shovel_detail

struct OriginalShovelPixels {
    uint16_t hotX=0,hotY=0;
    std::array<uint8_t,32*32*4> rgba{};
};

inline std::optional<OriginalShovelPixels> decodeShovelPixels(shovel_detail::Bytes dib) {
    if(dib.size!=308||dib.u16(0)>=32||dib.u16(2)>=32||
        dib.u32(4)!=40||dib.u32(8)!=32||dib.u32(12)!=64||
        dib.u16(16)!=1||dib.u16(18)!=1||dib.u32(20)!=0||
        dib.u32(44)!=0||dib.u32(48)!=0x00ffffff)return {};
    OriginalShovelPixels out;
    out.hotX=dib.u16(0);out.hotY=dib.u16(2);
    for(size_t y=0;y<32;++y){
        for(size_t x=0;x<32;++x){
            const size_t i=(31-y)*4+(x>>3);
            const uint8_t m=uint8_t(0x80>>(x&7));
            const bool bitX=(dib.data[52+i]&m)!=0,bitA=(dib.data[180+i]&m)!=0;
            // (AND=1, XOR=1) needs destination inversion, not RGBA. The
            // verified original shovel has no such pixels; reject otherwise.
            if(bitA&&bitX)return {};
            const size_t p=(y*32+x)*4;
            out.rgba[p]=out.rgba[p+1]=out.rgba[p+2]=bitX?255:0;
            out.rgba[p+3]=bitA?0:255;
        }
    }
    return out;
}

inline std::optional<OriginalShovelPixels> loadOriginalShovelPixels(const char* absolutePath) {
    const auto bytes=shovel_detail::readFile(absolutePath);
    const auto resource=shovel_detail::extract({bytes.data(),bytes.size()});
    if(!shovel_detail::matchesOriginal(resource))return {};
    return decodeShovelPixels(resource);
}
} // namespace game_lab
