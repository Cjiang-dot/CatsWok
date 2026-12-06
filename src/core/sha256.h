#pragma once
#include <array>
#include <cstdint>
#include <string>
#include <string_view>

namespace plugins {
inline std::string sha256_hex(std::string_view input){
    constexpr uint32_t k[]={
        0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
        0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
        0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
        0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
        0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
        0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
        0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
        0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2};
    std::array<uint32_t,8> h={0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};
    auto r=[](uint32_t x,int s){return (x>>s)|(x<<(32-s));};
    std::string bytes(input);bytes+=char(128);
    while(bytes.size()%64!=56)bytes+=char(0);
    for(int i=7;i>=0;--i)bytes+=char((uint64_t(input.size())*8)>>(8*i));
    for(size_t block=0;block<bytes.size();block+=64){
        uint32_t w[64]{};
        for(int i=0;i<64;++i)w[i/4]=(w[i/4]<<8)|(unsigned char)bytes[block+i];
        for(int i=16;i<64;++i){
            auto x=w[i-15],y=w[i-2];
            w[i]=w[i-16]+(r(x,7)^r(x,18)^(x>>3))+w[i-7]+(r(y,17)^r(y,19)^(y>>10));
        }
        auto v=h;
        for(int i=0;i<64;++i){
            auto a=v[0],b=v[1],c=v[2],e=v[4],f=v[5],g=v[6];
            uint32_t t=v[7]+(r(e,6)^r(e,11)^r(e,25))+((e&f)^(~e&g))+k[i]+w[i];
            uint32_t u=(r(a,2)^r(a,13)^r(a,22))+((a&b)^(a&c)^(b&c));
            for(int j=7;j>0;--j)v[j]=v[j-1];
            v[4]+=t;v[0]=t+u;
        }
        for(int i=0;i<8;++i)h[i]+=v[i];
    }
    std::string hex;
    for(auto n:h)for(int i=28;i>=0;i-=4)hex+="0123456789abcdef"[(n>>i)&15];
    return hex;
}
}
