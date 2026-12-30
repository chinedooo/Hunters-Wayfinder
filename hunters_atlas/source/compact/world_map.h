// SPDX-License-Identifier: GPL-2.0-or-later
// Hunter's Atlas for Lantern Engine: the world map. Where every place lies, which of them the hunter has unlocked, and the passages
// between places that do not touch. Drawn by bbport_map.cpp when the map is zoomed out far enough. "World" metres are those of
// Yharnam; a place that does not touch Yharnam has an offset of its own.
// Every place also has a turn, so that the world map stands the way Yharnam's streets run, with Yahar'gul at the top. Data: maps/world.json, pictures: art/world.bbra.
#pragma once
#include "map_finds.h"
#include "bbport_map_art.h"
#include "bbport_map_features.h"
#include "imgui.h"
#include <nlohmann/json.hpp>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>

namespace BbWorld {
struct Box {float x0=0,z0=0,x1=0,z1=0;};
struct Place {
    std::string id,area,name,label;
    float ox=0,oz=0,left=0,top=0,width=0,height=0;   // offset to world metres; the picture's rectangle in the area's own metres
    float turn=0,tc=1,ts=0;Box box;                  // how far it is turned, clockwise in radians, with its cosine and sine; what it covers, in world metres
    ImVec2 uv0,uv1,label_at,shade0,shade1;float margin=0;int colour[3]{}; // shade, margin: the blurred blot shown until the place is unlocked, and how far it reaches past the picture
    bool seen=false;                                 // a lamp of it is lit, or the hunter is there
    float front=0;                                   // 1: the place the map is about, 0: any other; moves smoothly
    ImVec2 Out(float x,float z)const{return ImVec2(x*tc+z*ts+ox,z*tc-x*ts+oz);}               // the area's own metres to world metres
    ImVec2 In(float x,float z)const{x-=ox;z-=oz;return ImVec2(x*tc-z*ts,x*ts+z*tc);}          // and back
};
struct Way {int from=0,to=0;ImVec2 start,goal;float bend=0;std::string text;char side='r';}; // world metres. With text the goal is where the text stands
inline std::vector<Place> places;
inline std::vector<Way> ways;
inline std::vector<std::string> boss_lamps;

inline bool Ready(){return !places.empty()&&BbMapArt::WorldReady();}
inline int Find(const std::string& id){for(size_t i=0;i<places.size();++i)if(places[i].id==id)return int(i);throw std::runtime_error("unknown place "+id);}
inline ImVec2 Point(const nlohmann::json& j){if(!j.is_array()||j.size()!=2)throw std::runtime_error("point");const ImVec2 p(j[0].get<float>(),j[1].get<float>());if(!(std::abs(p.x)<1e5f&&std::abs(p.y)<1e5f))throw std::runtime_error("point");return p;}
inline void Init(const std::filesystem::path& maps) {
    places.clear();ways.clear();boss_lamps.clear();
    try {
        std::ifstream f(maps/"world.json");nlohmann::json j;f>>j;
        if(j.at("schema")!=2||j.at("places").size()>64||j.at("ways").size()>64)throw std::runtime_error("schema");
        for(const auto& p:j["places"]) {
            Place q;q.id=p.at("id");q.area=p.at("area");q.name=p.at("name");q.label=p.at("label");const auto o=Point(p.at("offset"));q.ox=o.x;q.oz=o.y;
            q.left=p.at("left");q.top=p.at("top");q.width=p.at("width");q.height=p.at("height");q.label_at=Point(p.at("label_at"));
            q.turn=p.at("turn").get<float>()*3.14159265f/180;if(!(std::abs(q.turn)<6.3f))throw std::runtime_error("turn");q.tc=std::cos(q.turn);q.ts=std::sin(q.turn);
            const auto& b=p.at("box");if(b.size()!=4)throw std::runtime_error("box");q.box={b[0],b[1],b[2],b[3]};if(!(q.box.x0<q.box.x1&&q.box.z0<q.box.z1&&q.box.x0>-1e4f&&q.box.z0>-1e4f&&q.box.x1<1e4f&&q.box.z1<1e4f))throw std::runtime_error("box");
            const auto& u=p.at("uv");if(u.size()!=4)throw std::runtime_error("uv");q.uv0=ImVec2(u[0],u[1]);q.uv1=ImVec2(u[2],u[3]);
            if(!(q.width>0&&q.width<4000&&q.height>0&&q.height<4000&&q.uv0.x>=0&&q.uv0.y>=0&&q.uv1.x<=1&&q.uv1.y<=1&&q.uv0.x<q.uv1.x&&q.uv0.y<q.uv1.y))throw std::runtime_error("place "+q.id);
            for(int k=0;k<3;++k)q.colour[k]=std::clamp(p.at("colour").at(k).get<int>(),0,255);
            const auto& s=p.at("shade");const auto& g=s.at("uv");if(g.size()!=4)throw std::runtime_error("shade");q.shade0=ImVec2(g[0],g[1]);q.shade1=ImVec2(g[2],g[3]);q.margin=s.at("margin");
            if(!(q.margin>=0&&q.margin<1000&&q.shade0.x>=0&&q.shade0.y>=0&&q.shade1.x<=1&&q.shade1.y<=1&&q.shade0.x<q.shade1.x&&q.shade0.y<q.shade1.y))throw std::runtime_error("shade "+q.id);
            places.push_back(std::move(q));
        }
        for(const auto& w:j["ways"]) {
            Way q;q.from=Find(w.at("from"));q.to=Find(w.at("to"));const auto a=Point(w.at("at"));q.start=places[q.from].Out(a.x,a.y);q.bend=w.value("bend",0.f);
            if(w.contains("text")){q.text=w["text"];q.goal=Point(w.at("tip"));q.side=w.at("side").get<std::string>().at(0);}
            else{const auto g=Point(w.at("goal"));q.goal=places[q.to].Out(g.x,g.y);}
            ways.push_back(std::move(q));
        }
        boss_lamps=j.at("boss_lamps").get<std::vector<std::string>>();
    }catch(const std::exception& e){places.clear();ways.clear();std::printf("World map: not available (%s)\n",e.what());}
}
inline bool Boss(const BbMapFeatures::Destination& lamp){return std::find(boss_lamps.begin(),boss_lamps.end(),lamp.id)!=boss_lamps.end();}
// The place that a spot of an area belongs to. Byrgenwerth and the Lecture Building are one area of the game but two places.
inline int PlaceOf(const std::string& area,float x,float z) {
    int best=-1;float least=std::numeric_limits<float>::infinity();
    for(size_t i=0;i<places.size();++i){const auto& p=places[i];if(p.area!=area)continue;
        const float d=std::hypot(std::max({p.left-x,x-p.left-p.width,0.f}),std::max({z-p.top,p.top-p.height-z,0.f}));if(d<least){least=d;best=int(i);}}
    return best;
}
inline void Look(int here){for(auto& p:places)p.seen=false;for(const auto& d:BbMapFeatures::Destinations())if(d.discovered)if(const int i=PlaceOf(d.area,d.x,d.z);i>=0)places[i].seen=true;if(here>=0)places[here].seen=true;for(auto& p:places)if(BbFinds::Hidden(p.id))p.seen=BbFinds::Have(p.id);}
inline Box Bounds(){Box b{1e9f,1e9f,-1e9f,-1e9f};for(const auto& p:places){b.x0=std::min(b.x0,p.box.x0);b.x1=std::max(b.x1,p.box.x1);b.z1=std::max(b.z1,p.box.z1);b.z0=std::min(b.z0,p.box.z0);
    b.x0=std::min(b.x0,p.label_at.x-85);b.x1=std::max(b.x1,p.label_at.x+85);b.z0=std::min(b.z0,p.label_at.y-34);b.z1=std::max(b.z1,p.label_at.y+34);}return b.x0<b.x1?b:Box{-1,-1,1,1};}
// The unlocked place whose floor is nearest to a spot, and that piece of floor. The one in front keeps it where two lie close together.
inline int Nearest(ImVec2 at,int front,ImVec2* floor=nullptr) {
    if(floor)*floor=at;int best=front;float least=std::numeric_limits<float>::infinity();
    for(size_t i=0;i<places.size();++i){const auto& p=places[i];if(!p.seen)continue;const auto own=p.In(at.x,at.y);const float x=own.x-p.left,y=p.top-own.y,keep=int(i)==front?6.f:0.f;
        if(std::hypot(std::max({-x,x-p.width,0.f}),std::max({-y,y-p.height,0.f}))-keep>=least)continue;
        for(float v=2;v<p.height;v+=4)for(float u=2;u<p.width;u+=4){const float d=std::hypot(u-x,v-y)-keep;if(d<least&&BbMapArt::WorldFloor(p.uv0.x+(p.uv1.x-p.uv0.x)*u/p.width,p.uv0.y+(p.uv1.y-p.uv0.y)*v/p.height)){least=d;best=int(i);if(floor)*floor=std::hypot(u-x,v-y)<5?at:p.Out(p.left+u,p.top-v);}}}
    return best;
}

// 0 at "from" units per metre and nearer, 1 at "to" and farther away.
inline float Far(float zoom,float from,float to){const float t=std::clamp(std::log(from/std::max(zoom,.001f))/std::log(from/to),0.f,1.f);return t*t*(3-2*t);}
constexpr float kPicture=1.6f,kWorld=1.2f,kWhole=.72f; // the place becomes its picture between the first two, the world appears between the last two

inline ImU32 Fade(ImU32 colour,float by){const int a=int(((colour>>IM_COL32_A_SHIFT)&255)*std::clamp(by,0.f,1.f)+.5f);return (colour&~IM_COL32_A_MASK)|(ImU32(a)<<IM_COL32_A_SHIFT);}
// Text with a soft dark rim, readable on every floor.
inline void Text(ImDrawList* draw,ImFont* font,float size,ImVec2 at,ImU32 colour,const char* text,float alpha,float scale) {
    const float r=1.25f*scale;const float seen=alpha*float((colour>>IM_COL32_A_SHIFT)&255)/255;const ImU32 rim=Fade(IM_COL32(6,7,8,120),seen*seen); // eight layers: they have to fade sooner than the text
    for(int i=0;i<8;++i){const float a=.7853982f*i;draw->AddText(font,size,ImVec2(at.x+std::cos(a)*r,at.y+std::sin(a)*r),rim,text);}
    draw->AddText(font,size,at,Fade(colour,alpha),text);
}
inline void Name(ImDrawList* draw,ImFont* font,float size,ImVec2 middle,ImU32 colour,const std::string& text,float alpha,float scale) {
    std::vector<std::string> lines;for(size_t from=0;from<=text.size();){const size_t to=std::min(text.find('\n',from),text.size());lines.push_back(text.substr(from,to-from));from=to+1;}
    float y=middle.y-size*.52f*lines.size();for(const auto& l:lines){Text(draw,font,size,ImVec2(middle.x-font->CalcTextSizeA(size,FLT_MAX,0,l.c_str()).x*.5f,y),colour,l.c_str(),alpha,scale);y+=size*1.04f;}
}
// A thin red arrow, slightly bent; "short_by" pixels are left free before its goal.
inline ImVec2 Arrow(ImDrawList* draw,ImVec2 a,ImVec2 b,float bend,float short_by,float alpha,float scale) {
    const float dx=b.x-a.x,dy=b.y-a.y;const ImVec2 c((a.x+b.x)*.5f-dy*bend,(a.y+b.y)*.5f+dx*bend);
    auto on=[&](float t){const float u=1-t;return ImVec2(u*u*a.x+2*u*t*c.x+t*t*b.x,u*u*a.y+2*u*t*c.y+t*t*b.y);};
    float end=1;while(end>.3f){const auto p=on(end);if(std::hypot(p.x-b.x,p.y-b.y)>=short_by)break;end-=.01f;}
    ImVec2 line[25];for(int i=0;i<25;++i)line[i]=on(end*i/24);
    const ImVec2 tip=line[24],back=on(std::max(0.f,end-.04f));const float way=std::atan2(tip.y-back.y,tip.x-back.x),head=7.5f*scale;
    const ImVec2 barb[3]={ImVec2(tip.x-head*std::cos(way-.48f),tip.y-head*std::sin(way-.48f)),tip,ImVec2(tip.x-head*std::cos(way+.48f),tip.y-head*std::sin(way+.48f))};
    for(const bool under:{true,false}){const ImU32 colour=Fade(under?IM_COL32(8,6,6,150):IM_COL32(214,34,30,255),alpha);const float width=(under?3.4f:1.35f)*scale;draw->AddPolyline(line,25,colour,0,width);draw->AddPolyline(barb,3,colour,0,width);}
    return tip;
}
} // namespace BbWorld
