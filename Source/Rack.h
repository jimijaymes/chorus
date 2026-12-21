#pragma once
#include <cmath>
#include <cstdint>
#include <algorithm>
#include <initializer_list>

// Faceplate artwork is drawn at the host display scale, without bitmap assets.
namespace rack
{
using RGB = unsigned;
constexpr RGB edge=0xff101117, face=0xff292936, well=0xff10141b, milk=0xfff6edda,
              silver=0xffb8bac8, mint=0xff73ffe1, gold=0xffffba54, rose=0xffff607c,
              dark=0xff08090e, dim=0xff474859;
constexpr float pi=3.14159265f;

template<class C>
void digits(C& c,int x,int y,int value)
{
    constexpr int masks[]={63,6,91,79,102,109,125,7,127,111};
    for(int j=0;j<2;++j,x+=31){
        const int bits=masks[j==0?value/10:value%10];
        auto bar=[&](int i,int a,int b,int w,int h){
            if(bits&(1<<i))c.box(x+a-2,y+b-2,w+4,h+4,3,0x25ff6353);
            c.box(x+a,y+b,w,h,1,bits&(1<<i)?0xffff7158:0xff3c2427);
        };
        bar(0,4,0,17,4);bar(1,21,4,4,15);bar(2,21,23,4,15);
        bar(3,4,38,17,4);bar(4,0,23,4,15);bar(5,0,4,4,15);bar(6,4,19,17,4);
    }
}

template<class C>
void plate(C& c,int slot,bool second,bool dual,bool synced)
{
    c.fade(0,0,1056,536,0,0xff383948,0xff1b1c26);
    for(int x:{0,1026}){
        c.fade(x,0,30,536,0,0xff242633,0xff13141c);
        c.box(x==0?28:1026,0,2,536,0,dark);
        for(int y:{27,509}){
            c.disc(x+15,y,9,dark);c.disc(x+15,y,7,0xff60616a);
            c.disc(x+15,y+1,6,0xff363641);c.line(x+12,y+3,x+18,y-3,2,dark);
        }
        for(int y=214;y<=322;y+=9)c.box(x+10,y,10,4,2,dark);
    }
    c.box(30,0,996,2,0,0xff626372);
    c.box(30,108,996,2,0,dark);
    c.text("J I M I J A Y M E S",52,13,270,18,13,milk,false,false);
    c.text("CHORUS",48,27,245,56,53,milk,false,true);
    c.text("ULTIMATE CHORUS COLLECTION",53,82,280,16,12,silver,false,false);
    // Slanted screen-printed stripes.
    for(int i=0;i<3;++i)
        c.line(282+i*14,36,265+i*14,74,10,i==0?gold:i==1?rose:mint);
    c.box(341,16,486,76,6,0xff565767);
    c.box(341,15,486,76,6,dark);
    c.fade(345,19,478,68,4,0xff172228,0xff080e12);
    digits(c,361,32,slot);
    c.box(433,27,1,51,0,0xff31454a);
    c.text(second?"B   /   MODEL":"A   /   MODEL",449,24,170,17,12,mint,false,false);
    c.text("SIGNAL PATH",850,20,151,19,13,silver,false,false);
    c.box(30,111,996,94,0,0xff20212d);
    c.box(30,205,996,2,0,dark);
    c.text("STAGE A",53,121,160,18,13,second?silver:mint,false,false);
    c.text("STAGE B",266,121,160,18,13,second?mint:silver,false,false);
    c.line(242,164,257,164,2,dual?mint:dim);
    c.line(251,159,257,164,2,dual?mint:dim);c.line(251,169,257,164,2,dual?mint:dim);
    c.box(468,127,1,60,0,dim);
    c.text("MODULATION SYNC",490,121,162,18,13,dual?silver:0xff898995,false,false);
    c.text("B PHASE OFFSET",660,121,190,18,13,synced?mint:silver,false,false);
    c.text("LFO SWAP",875,121,120,18,13,silver,false,false);
    c.box(48,301,960,2,0,edge);
    c.box(48,303,960,1,0,dim);
    c.box(30,485,996,2,0,dark);
    c.box(30,487,996,49,0,0xff181923);
    for(int i=0;i<3;++i)c.box(53+i*15,507,13,6,0,i==0?gold:i==1?rose:mint);
    c.text("UCC   /   04",900,496,102,26,14,silver,true,true);
}

// Both channels use the same vertical scale, with longer times higher up.
// A dashed right trace keeps both colours visible when the sweeps coincide.
template<class C>
void sweep(C& c,const uint32_t* data,int count)
{
    for(int x=754;x<=994;x+=40)c.box(x,240,1,46,0,0xff223039);
    for(int y=241;y<=285;y+=11)c.box(754,y,241,1,0,0xff223039);
    if(count<1)return;
    float lo=65535.f,hi=0.f;
    auto timeAt=[&](int i,int ch){return float((data[i]>>(16*ch))&65535u);};
    for(int ch=0;ch<2;++ch)for(int i=0;i<count;++i){
        const float t=timeAt(i,ch);
        lo=std::min(lo,t);hi=std::max(hi,t);
    }
    const float scale=39.f/std::max(hi-lo,250.f);
    for(int ch=0;ch<2;++ch){
        const auto color=ch==0?mint:gold;
        const auto y=[&](int i){return 263.f-(timeAt(i,ch)-.5f*(lo+hi))*scale;};
        const float dx=240.f/255;
        for(int i=1;i<count;++i){
            const float x=994-(count-i-1)*dx;
            if(ch==0 || (count-i)%9<6)c.line(x-dx,y(i-1),x,y(i),2.f,color);
        }
        c.disc(994,y(count-1),ch==0?3.f:2.f,color);
    }
}

template<class C>
void dial(C& c,float x,float y,float r,float value,float start,float end,RGB colour)
{
    const float angle=start+value*(end-start);
    auto radial=[&](float a,float inner,float outer,float thickness,RGB rgb){
        const auto dx=std::sin(a),dy=-std::cos(a);
        c.line(x+dx*inner,y+dy*inner,x+dx*outer,y+dy*outer,thickness,rgb);
    };
    for(int i=0;i<=40;++i){
        const float t=i/40.f;
        radial(start+(end-start)*t,r+5,r+(i%5?9:13),i%5?1.6f:2.6f,
               t<=value?colour:(i%5?0xff616171:0xffa4a4b1));
    }
    c.disc(x,y+4,r+2,0x88000000);
    c.disc(x,y,r+2,0xff555564);c.disc(x,y,r+1,dark);
    for(int i=0;i<44;++i)radial(i*2*pi/44,r-6,r-1,2,0xff393943);
    c.disc(x,y-1,r-5,0xff737483);c.disc(x,y,r-5,0xff171822);
    c.disc(x,y-1,r-7,0xff353643);c.disc(x,y,r-8,0xff2a2b37);
    c.disc(x,y,r-12,0xff30313e);
    radial(angle,0.34f*r,r-4,6,dark);
    radial(angle,0.34f*r,r-4,3.5f,colour);
}
}
