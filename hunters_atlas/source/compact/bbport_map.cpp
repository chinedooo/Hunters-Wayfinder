// SPDX-License-Identifier: GPL-2.0-or-later
// Changed 2026-12-28 for Hunter's Atlas for Lantern Engine (turning view, footer, compass, level control, place line, smooth zoom, world map). See build/CHANGES.txt.
#include "bbport_map.h"
#include "illustrated_legend.h"
#include "lamp_travel.h"
#include "map_filter.h"
namespace BbMapStatic {bool Illustrated();bool PassageMarkerVisible(float,float,float);bool Shows(const std::string&);}
#include "bbport_map_static.h"
#include "../atlas2/measure.h"
#include "bbport_map_art.h"
#include "bbport_atlas_style.h"
#include "bbport_atlas_interiors.h"
#include "bbport_map_direction.h"
#include "bbport_map_controller.h"
#include "bbport_map_features.h"
#include "world_map.h"
#include "bbport_atlas_menu.h"
#include "bbport_atlas_paths.h"
#include "../native/src/runtime_map.h"
#include "../native/src/runtime_menu_sound.h"
#include "imgui.h"
#include <SDL3/SDL.h>
#include <nlohmann/json.hpp>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <limits>
#include <mutex>
#include <sstream>
#include <string>
#include <vector>
#ifdef _WIN32
#include <windows.h>
#endif

namespace BbMap {
bool UsesControllerGlyphs(); // Input ownership/state is maintained by the map integration.
namespace {
using Json=nlohmann::json;
Json qa_layout;
Json atlas2_render_state=Json::object();
Atlas2Measure::Recorder measurement;
struct Rect {float x,z,w,h;};
struct Point {float x,z;};
struct Triangle {float v[6];float y[3]{};};
struct Segment {Point a,b;};
struct Layer {float height=0,span=6,anchor=0,min_y=0,max_y=0;bool has_vertex_heights=false;std::vector<Rect> rects;std::vector<Triangle> triangles;std::vector<std::vector<Point>> outlines;std::vector<Segment> walls;};
struct Lamp {float x,y,z;std::string name;};
struct Marker {float x,y,z;std::string kind,name;int entity=0;};
struct NamedLandmark {float x,y,z,max_horizontal=60,max_vertical=6;std::string name,prefix="Near ";};
struct NamedRegion {std::string name;float min_y=-1e9f,max_y=1e9f;bool main_location=false;std::vector<Triangle> triangles;};
struct Area {std::string id,name;float bounds[4]{};std::vector<Layer> layers;std::vector<Lamp> lamps;std::vector<Marker> markers;std::vector<NamedLandmark> named_landmarks;std::vector<NamedRegion> named_regions;bool loaded=false;std::string error;BbAtlasStyle::CutCache cut_cache;BbAtlasInteriors::Cache interior_cache;};
std::recursive_mutex map_mutex;
std::vector<Area> areas;
Area reference_area; // Lazy, single-area V1 reference; original source remains identifiable.
std::filesystem::path directory,config;
std::filesystem::path name_catalog;
bool enabled=true,follow=true,preview_active=false,elevation_shading=true;
BbMapControllerChord controller_chord;
ImFont* title_font=nullptr;
std::atomic<bool> open{false};
int keyboard=0,chord=1,selected=-1,preview_area=-1;
// Turning view: the way the hunter faces is up. map_turn is how far the map is turned now, clockwise in radians.
bool facing_up=false,turn_snap=true;
float map_turn=0;
float cx=0,cz=0,zoom=3.0f,padx=0,pady=0;
float zoom_ui_scale=0;
std::atomic<float> pointer_x{0},pointer_y{0};
std::atomic<int> cycle_request{0};
std::atomic<bool> confirm_request{false},back_request{false};
std::atomic<bool> pad_armed{false};
// Zoom: "zoom" follows zoom_to, so every way of zooming is one smooth movement. zoom_push: single steps, zoom_held: a trigger (how
// far it is pulled) or a key held down, both as natural logarithms, above 0 for nearer.
std::atomic<float> zoom_push{0},zoom_held{0};
std::atomic<int> zoom_key{0};
std::atomic<uint64_t> zoom_key_since{0};
unsigned char trigger_out=0,trigger_in=0;
float zoom_to=3.0f,zoom_drive=0;
bool zoom_at_pointer=false;  // what is under the cursor or the mouse stays there; otherwise the middle, or the hunter
// World map: the place the map is about, and whether Recenter is on its way back to the hunter from another place.
int place=-1;
bool fly_home=false;struct{float t,x,z,zoom;}flight{}; // back to the hunter from another place: up to the world map, across, and down
float detail=1;              // how far the place's own drawing has come in after its picture
constexpr float kNear=9.0f;  // pixels a metre when the map opens, at the interface's scale
float cursor_u=.5f,cursor_v=.5f;
// The cursor shows once the left stick has moved it. cursor_on: it is on something that has a name.
bool cursor_active=false,cursor_on=false;
int selected_destination=-1,travel_dialog=-1;
bool travel_monitor=false;
bool map_dragged=false;
std::string travel_message;
std::string atlas_error;
BbMapLocation location{};
SDL_Keycode map_keys[]={SDLK_M,SDLK_F9,SDLK_F10};
const char* key_names[] = {"M","F9","F10"};

void Save() {
    try {
        std::filesystem::create_directories(config.parent_path());
        auto temp=config;temp+=".tmp";
        {std::ofstream f(temp);if(!std::getenv("BB_ATLAS_ENABLED"))f<<"enabled="<<enabled<<"\n";f<<"keyboard="<<keyboard<<"\ncontroller="<<chord<<"\nfacing_up="<<facing_up<<"\n";for(const auto& k:BbFilter::kinds)f<<"show_"<<k.key<<"="<<k.on<<"\n";f<<"lamp_travel="<<BbTravel::on<<"\n";if(!f)throw std::runtime_error("settings write failed");}
        // Atomic replacement on Windows. Only this feature's settings are touched.
#ifdef _WIN32
        if (!MoveFileExW(temp.c_str(),config.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))throw std::runtime_error("settings replacement failed");
#else
        std::filesystem::rename(temp,config);
#endif
    }catch(const std::exception& e){std::printf("Map: %s\n",e.what());}
}
bool Load(Area& a) {
    if(a.loaded)return a.error.empty();
    a.loaded=true;
    try {
        std::filesystem::path source=directory;
        if(&a==&reference_area){const char* ref=std::getenv("BB_ATLAS2_REFERENCE_DIR");if(!ref)throw std::runtime_error("Reference maps unavailable");source=ref;}
        std::ifstream f(source/(a.id+".json"));Json j;f>>j;
        const int version=j.at("version");
        if((version!=1 && version!=2) || j.at("id")!=a.id)throw std::runtime_error("Map data version mismatch");
        for(const auto& l:j.at("layers")) {
            Layer layer;
            if(version==1) {
                layer.height=l.at("height");layer.anchor=layer.height+3;
                for(const auto& r:l.at("rects")) {
                    if(r.size()!=4)throw std::runtime_error("Invalid map rectangle");
                    Rect rect{r[0],r[1],r[2],r[3]};
                    if(!std::isfinite(rect.x)||!std::isfinite(rect.z)||rect.w<=0||rect.h<=0)throw std::runtime_error("Invalid map geometry");
                    layer.rects.push_back(rect);
                }
            } else {
                layer.height=l.at("height");layer.span=l.at("span");layer.anchor=l.at("anchor");
                if(!std::isfinite(layer.height)||!std::isfinite(layer.span)||layer.span<=0||!std::isfinite(layer.anchor))throw std::runtime_error("Invalid map layer height");
                for(const auto& t:l.at("triangles")) {
                    if(t.size()!=6)throw std::runtime_error("Invalid floor triangle");
                    Triangle tri{};for(size_t k=0;k<6;++k){tri.v[k]=t[k];if(!std::isfinite(tri.v[k]))throw std::runtime_error("Invalid floor triangle");}
                    layer.triangles.push_back(tri);
                }
                if(l.contains("heights")) {
                    const auto& heights=l.at("heights");
                    if(!heights.is_array() || heights.size()!=layer.triangles.size())throw std::runtime_error("Invalid floor vertex heights");
                    layer.min_y=std::numeric_limits<float>::infinity();layer.max_y=-layer.min_y;
                    for(size_t i=0;i<heights.size();++i) {
                        if(heights[i].size()!=3)throw std::runtime_error("Invalid floor vertex heights");
                        for(size_t k=0;k<3;++k){const float y=heights[i][k];if(!std::isfinite(y))throw std::runtime_error("Invalid floor vertex heights");layer.triangles[i].y[k]=y;layer.min_y=std::min(layer.min_y,y);layer.max_y=std::max(layer.max_y,y);}
                    }
                    layer.has_vertex_heights=!layer.triangles.empty();
                }
                for(const auto& ring:l.at("outlines")) {
                    std::vector<Point> outline;outline.reserve(ring.size());
                    for(const auto& p:ring){if(p.size()!=2)throw std::runtime_error("Invalid floor outline");Point pt{p[0],p[1]};if(!std::isfinite(pt.x)||!std::isfinite(pt.z))throw std::runtime_error("Invalid floor outline");outline.push_back(pt);}
                    if(outline.size()>1)layer.outlines.push_back(std::move(outline));
                }
                for(const auto& w:l.at("walls")) {
                    if(w.size()!=4)throw std::runtime_error("Invalid wall segment");
                    Segment wall{{w[0],w[1]},{w[2],w[3]}};
                    if(!std::isfinite(wall.a.x)||!std::isfinite(wall.a.z)||!std::isfinite(wall.b.x)||!std::isfinite(wall.b.z))throw std::runtime_error("Invalid wall segment");
                    layer.walls.push_back(wall);
                }
            }
            a.layers.push_back(std::move(layer));
        }
        for(const auto& l:j.at("lamps")){const auto& p=l.at("pos");a.lamps.push_back({p[0],p[1],p[2],l.at("name")});}
        if(j.contains("markers"))for(const auto& m:j.at("markers")) {
            const auto& p=m.at("pos");const auto kind=m.at("kind").get<std::string>();
            if(p.size()==3 && (kind=="ladder" || kind=="npc" || kind=="gate") && std::isfinite(float(p[0])) && std::isfinite(float(p[1])) && std::isfinite(float(p[2])))
                a.markers.push_back({p[0],p[1],p[2],kind,m.at("name"),m.value("entity_id",0)});
        }
    }catch(const std::exception& e){a.error=e.what();}
    return a.error.empty();
}
std::string BlockId(uint32_t block) {
    char id[24];std::snprintf(id,sizeof(id),"m%02u_%02u_%02u_%02u",block>>24,(block>>16)&255,(block>>8)&255,block&255);return id;
}
int CurrentArea() {
    if(!location.valid)return -1;
    const auto id=BlockId(location.block);
    for(size_t i=0;i<areas.size();++i)if(areas[i].id==id)return int(i);
    return -1;
}
bool InTriangle(const Triangle& t,float x,float z) {
    if(x<std::min({t.v[0],t.v[2],t.v[4]})||x>std::max({t.v[0],t.v[2],t.v[4]})||z<std::min({t.v[1],t.v[3],t.v[5]})||z>std::max({t.v[1],t.v[3],t.v[5]}))return false;
    auto cross=[&](int u,int v){return (t.v[v]-t.v[u])*(z-t.v[u+1])-(t.v[v+1]-t.v[u+1])*(x-t.v[u]);};
    const float ab=cross(0,2),bc=cross(2,4),ca=cross(4,0);
    return (ab>=-.0001f&&bc>=-.0001f&&ca>=-.0001f)||(ab<=.0001f&&bc<=.0001f&&ca<=.0001f);
}
bool TriangleHeightAt(const Triangle& triangle,float x,float z,float& y) {
    const float x0=triangle.v[0],z0=triangle.v[1],x1=triangle.v[2],z1=triangle.v[3],x2=triangle.v[4],z2=triangle.v[5];
    const float denominator=(z1-z2)*(x0-x2)+(x2-x1)*(z0-z2);
    if(std::abs(denominator)<1.0e-8f)return false;
    const float a=((z1-z2)*(x-x2)+(x2-x1)*(z-z2))/denominator;
    const float b=((z2-z0)*(x-x2)+(x0-x2)*(z-z2))/denominator;
    const float c=1.0f-a-b;
    y=a*triangle.y[0]+b*triangle.y[1]+c*triangle.y[2];
    return std::isfinite(y);
}
void LoadNameCatalog() {
    try {
        name_catalog=BbAtlasPath("BB_MAP_CATALOG",directory.parent_path()/"catalog.json");
        std::ifstream f(name_catalog);if(!f)return;
        Json j;f>>j;
        for(auto& a:areas) {
            if(!j.contains(a.id))continue;
            const auto& entry=j.at(a.id);
            if(entry.contains("landmarks"))for(const auto& item:entry.at("landmarks")) {
                if(!item.contains("name")||!item.contains("pos")||item.at("pos").size()!=3)continue;
                const auto& p=item.at("pos");NamedLandmark m;
                m.name=item.at("name");m.x=p[0];m.y=p[1];m.z=p[2];
                if(item.contains("max_horizontal_distance"))m.max_horizontal=item.at("max_horizontal_distance");
                if(item.contains("max_vertical_distance"))m.max_vertical=item.at("max_vertical_distance");
                if(item.contains("subtitle_prefix"))m.prefix=item.at("subtitle_prefix");
                if(std::isfinite(m.x)&&std::isfinite(m.y)&&std::isfinite(m.z)&&m.max_horizontal>0&&m.max_vertical>=0)a.named_landmarks.push_back(std::move(m));
            }
            if(entry.contains("regions"))for(const auto& item:entry.at("regions")) {
                if(!item.contains("name"))continue;
                NamedRegion region;region.name=item.at("name");
                if(item.contains("shape")&&item.at("shape")!="footprint")continue;
                if(item.contains("min_y"))region.min_y=item.at("min_y");
                if(item.contains("max_y"))region.max_y=item.at("max_y");
                if(!std::isfinite(region.min_y)||!std::isfinite(region.max_y)||region.min_y>region.max_y)continue;
                if(item.contains("main_location"))region.main_location=item.at("main_location");
                if(item.contains("triangles"))for(const auto& t:item.at("triangles")) {
                    if(!t.is_array()||t.size()!=6)continue;
                    Triangle tri{};bool valid=true;
                    for(size_t k=0;k<6;++k){tri.v[k]=t[k];if(!std::isfinite(tri.v[k]))valid=false;}
                    if(valid)region.triangles.push_back(tri);
                }
                if(!region.triangles.empty())a.named_regions.push_back(std::move(region));
            }
        }
    }catch(const std::exception& e){std::printf("Map names: %s\n",e.what());}
}
std::string LocationTitle(const Area& a) {
    for(const auto& region:a.named_regions)if(region.main_location&&location.y>=region.min_y-1&&location.y<=region.max_y+2)
        for(const auto& t:region.triangles)if(InTriangle(t,location.x,location.z))return region.name;
    return a.name;
}
// the same words in any order: "Forsaken Castle Cainhurst" repeats "Forsaken Cainhurst Castle"
bool SamePlace(const std::string& a,const std::string& b) {
    const auto words=[](const std::string& s) {
        std::vector<std::string> out(1);
        for(const unsigned char c:s)if(c==' '){if(!out.back().empty())out.emplace_back();}else out.back().push_back(c<128?static_cast<char>(std::tolower(c)):static_cast<char>(c));
        if(out.back().empty())out.pop_back();
        std::sort(out.begin(),out.end());return out;
    };
    return words(a)==words(b);
}
std::string LocationSubtitle(const Area& a) {
    const auto title=LocationTitle(a);
    for(const auto& region:a.named_regions)if(region.name!=title&&location.y>=region.min_y-1&&location.y<=region.max_y+2)
        for(const auto& t:region.triangles)if(InTriangle(t,location.x,location.z))return region.name;
    const NamedLandmark* nearest=nullptr;float best=std::numeric_limits<float>::infinity();
    for(const auto& landmark:a.named_landmarks) {
        const float dx=landmark.x-location.x,dz=landmark.z-location.z,dy=std::abs(landmark.y-location.y);
        const float horizontal=std::hypot(dx,dz);
        if(horizontal>landmark.max_horizontal||dy>landmark.max_vertical)continue;
        const float distance=std::hypot(horizontal,dy);if(distance<best){best=distance;nearest=&landmark;}
    }
    return nearest&&!SamePlace(nearest->name,title)?nearest->prefix+nearest->name:std::string{};
}
float MapUiScale() {
    const auto size=ImGui::GetIO().DisplaySize;
    return BbAtlasStyle::Layout(size.x,size.y).scale;
}
void Fit() {
    if(selected<0)return;
    const auto& a=areas[selected];cx=(a.bounds[0]+a.bounds[2])*0.5f;cz=(a.bounds[1]+a.bounds[3])*0.5f;
    const auto size=ImGui::GetIO().DisplaySize;
    const auto canvas=BbAtlasStyle::Layout(size.x,size.y).Canvas();
    zoom=zoom_to=std::clamp(std::min(canvas.w/(a.bounds[2]-a.bounds[0]),canvas.h/(a.bounds[3]-a.bounds[1])),0.15f*MapUiScale(),25.0f*MapUiScale());
    zoom_ui_scale=MapUiScale();
    follow=false;
}
// Straight to the hunter, for a map that has just been opened.
void Start() {
    preview_active=false;preview_area=-1;selected_destination=-1;cursor_u=cursor_v=.5f;cursor_active=cursor_on=false;
    const int current=CurrentArea();
    selected=current;follow=true;zoom=zoom_to=kNear*MapUiScale();zoom_ui_scale=MapUiScale();
    zoom_push=0;zoom_drive=0;zoom_at_pointer=fly_home=false;place=-1;detail=1;for(auto& p:BbWorld::places)p.front=0;
    if(selected>=0){cx=location.x;cz=location.z;Load(areas[selected]);}
}
// Back to the hunter in one movement; from another place by way of the world map.
void Recenter() {
    selected_destination=-1;cursor_u=cursor_v=.5f;cursor_active=cursor_on=false;zoom_at_pointer=false;
    const int current=CurrentArea();
    if(current<0||place<0||!BbWorld::Ready()){Start();return;}
    if(const int home=BbWorld::PlaceOf(areas[current].id,location.x,location.z);home>=0&&!BbWorld::places[home].seen){follow=true;fly_home=false;zoom_to=BbWorld::kWhole*MapUiScale();return;}
    if(place==BbWorld::PlaceOf(areas[current].id,location.x,location.z)){follow=true;zoom_to=kNear*MapUiScale();}
    else if(!fly_home&&place>=0){fly_home=true;follow=false;const auto from=BbWorld::places[place].Out(cx,cz);flight={0,from.x,from.y,zoom};}
}
void ToggleFacing(){facing_up=!facing_up;Save();}
// The level shown where passages cross: one button further along the row Auto, Lower, Upper.
void StepLevel(int step){if(BbMapStatic::Illustrated()&&(!BbWorld::Ready()||zoom>BbWorld::kWorld*MapUiScale())){StepPassageView(step);runtime_audio_menu_event(0);}}
// The list of what the map shows: up and down move in it, A or Enter ticks.
std::atomic<int> filter_way{0};std::atomic<uint64_t> filter_since{0};
bool OnWorldMap(){return BbWorld::Ready()&&zoom<=BbWorld::kWorld*MapUiScale();}
std::atomic<bool> list_last{false}; // the list was used after the cursor: A ticks its row
void StepFilter(int way){list_last=true;BbFilter::Step(way,OnWorldMap(),BbTravel::Offered());runtime_audio_menu_event(0);}
void HoldFilter(int way){filter_way=way;filter_since=SDL_GetTicks()+380;if(way)StepFilter(way);}
void RepeatFilter(){const int way=filter_way.load();const uint64_t now=SDL_GetTicks();if(way&&now>=filter_since.load()){filter_since=now+85;StepFilter(way);}}
// Lamp travel is chosen in the Hunter's Dream only.
void TickTravel(){if(BbTravel::InDream(location.valid!=0,location.block)){BbTravel::on=!BbTravel::on;Save();runtime_audio_menu_event(1);}else{BbTravel::refused=1;runtime_audio_menu_event(0);}}
void TickFilter(){if(!BbFilter::row_shown){BbFilter::row_shown=true;runtime_audio_menu_event(0);return;}if(BbFilter::row<0){TickTravel();return;}if(OnWorldMap())BbFilter::row=std::min(BbFilter::row,BbFilter::kOnWorld-1);auto& k=BbFilter::kinds[BbFilter::row];k.on=!k.on;Save();runtime_audio_menu_event(1);}
// One frame of zooming, from every source at once.
void MoveZoom(float wheel,float nearest,float seconds) {
    const float scale=MapUiScale();const int key=zoom_key.load();
    const float held=std::clamp(zoom_held.load()+(key&&SDL_GetTicks()-zoom_key_since.load()>220?key:0),-1.f,1.f);
    zoom_drive+=(held-zoom_drive)*(1-std::exp(-20*seconds));if(!held&&std::abs(zoom_drive)<.01f)zoom_drive=0;
    const float push=zoom_push.exchange(0)+wheel*.25f+zoom_drive*2.1f*seconds;
    if(push!=0)fly_home=false;
    if(fly_home){zoom_to=zoom;return;}
    zoom_to=std::clamp(zoom_to*std::exp(push),nearest,25.f*scale);
    const float left=std::log(zoom_to/zoom);
    zoom=std::abs(left)<.0008f?zoom_to:zoom*std::exp(left*(1-std::exp(-13*seconds)));
}
void SetOpen(bool value) {
    std::lock_guard<std::recursive_mutex> map_guard(map_mutex);
    open=enabled && value;padx=pady=0;
    filter_way=0;pointer_x=pointer_y=0;cycle_request=0;confirm_request=false;back_request=false;
    travel_message.clear();list_last=false;BbTravel::refused=0;
    pad_armed=false;zoom_push=zoom_held=0;zoom_key=0;turn_snap=true;
    cursor_u=cursor_v=.5f;cursor_active=cursor_on=false;selected_destination=-1;travel_dialog=-1;
    if(open){runtime_map_location(&location);Start();}
}
int AutoLayerV1(const Area& a) {
    int nearest=-1,local=-1;float distance=std::numeric_limits<float>::infinity(),local_distance=std::numeric_limits<float>::infinity();
    for(size_t i=0;i<a.layers.size();++i){
        const auto& layer=a.layers[i];float d=std::abs(location.y-layer.anchor);
        if(d<distance){distance=d;nearest=int(i);}
        for(const auto& t:layer.triangles)if(InTriangle(t,location.x,location.z)){
            float surface_y=layer.anchor;
            if(layer.has_vertex_heights&&!TriangleHeightAt(t,location.x,location.z,surface_y))continue;
            const float surface_distance=std::abs(location.y-surface_y);
            if(surface_distance<local_distance){local_distance=surface_distance;local=int(i);}
        }
        if(layer.triangles.empty())for(const auto& r:layer.rects)if(location.x>=r.x && location.x<=r.x+r.w && location.z>=r.z && location.z<=r.z+r.h){
            if(d<local_distance){local_distance=d;local=int(i);}break;
        }
    }
    return local>=0?local:nearest;
}
int AutoLayer(const Area& a) {
    if(BbMapStatic::Enabled())return BbMapStatic::Select(a.id,location.x,location.y,location.z,location.valid!=0,!preview_active);
    return AutoLayerV1(a);
}
int PrimaryLayer(const Area& a) {
    if(BbMapStatic::Enabled())return BbMapStatic::Primary(a.id);
    if(a.layers.empty())return -1;
    size_t best=0;float footprint=0;
    for(size_t i=0;i<a.layers.size();++i){
        float area=0;
        for(const auto& t:a.layers[i].triangles)area+=std::abs((t.v[2]-t.v[0])*(t.v[5]-t.v[1])-(t.v[4]-t.v[0])*(t.v[3]-t.v[1]))*.5f;
        for(const auto& r:a.layers[i].rects)area+=r.w*r.h;
        if(area>footprint){best=i;footprint=area;}
    }
    return int(best);
}
}

bool Testing::AutoLayerSelectsClosestSurface() {
    Area synthetic;
    Layer stair;stair.anchor=1.0f;stair.span=3.0f;stair.has_vertex_heights=true;stair.min_y=4.0f;stair.max_y=4.0f;
    Triangle stair_surface{};stair_surface.v[0]=0;stair_surface.v[1]=0;stair_surface.v[2]=2;stair_surface.v[3]=0;stair_surface.v[4]=0;stair_surface.v[5]=2;stair_surface.y[0]=stair_surface.y[1]=stair_surface.y[2]=4.0f;stair.triangles.push_back(stair_surface);
    Layer balcony;balcony.anchor=5.0f;balcony.span=3.0f;balcony.has_vertex_heights=true;balcony.min_y=2.5f;balcony.max_y=2.5f;
    Triangle balcony_surface=stair_surface;balcony_surface.y[0]=balcony_surface.y[1]=balcony_surface.y[2]=2.5f;balcony.triangles.push_back(balcony_surface);
    synthetic.layers.push_back(std::move(stair));synthetic.layers.push_back(std::move(balcony));
    const BbMapLocation previous=location;location={.5f,3.8f,.5f,0.0f,0,1};
    const bool passed=AutoLayerV1(synthetic)==0;location=previous;return passed;
}
void Init() {
    std::lock_guard<std::recursive_mutex> map_guard(map_mutex);
    directory=BbAtlasPath("BB_MAP_DIR","navigation-map/maps");
    config=BbAtlasPath("BB_MAP_CONFIG",directory.parent_path()/"settings.ini");
    std::ifstream settings(config);std::string line;
    while(std::getline(settings,line)) {
        auto eq=line.find('=');if(eq==std::string::npos)continue;
        const auto key=line.substr(0,eq);int value=std::atoi(line.c_str()+eq+1);
        if(key=="enabled")enabled=value!=0;
        if(key=="keyboard")keyboard=std::clamp(value,0,2);
        if(key=="controller")chord=value>2?0:std::clamp(value,0,2);
        if(key=="facing_up")facing_up=value!=0;
        for(auto& k:BbFilter::kinds)if(key==std::string("show_")+k.key)k.on=value!=0;
        if(key=="lamp_travel")BbTravel::on=value!=0;
    }
    if(const char* forced=std::getenv("BB_ATLAS_ENABLED"))enabled=std::atoi(forced)!=0;
    try {
        std::ifstream f(directory/"atlas.json");Json atlas;f>>atlas;
        if(atlas.at("version")!=1)throw std::runtime_error("Map atlas version mismatch");
        for(const auto& j:atlas.at("maps")) {
            if(!j.contains("id"))continue;
            Area a;a.id=j.at("id");a.name=j.at("name");
            if(a.id.size()!=12 || a.id.find_first_not_of("m0123456789_")!=std::string::npos)continue;
            const auto& b=j.at("bounds");for(int k=0;k<4;++k)a.bounds[k]=b[k];
            if(a.bounds[2]>a.bounds[0] && a.bounds[3]>a.bounds[1])areas.push_back(std::move(a));
        }
    }catch(const std::exception& e){atlas_error=e.what();}
    LoadNameCatalog();
    BbMapFeatures::Init(directory);
    BbWorld::Init(directory);BbFinds::Load(directory);
    std::printf("Map: %zu areas, %s toggles, enabled=%d\n",areas.size(),key_names[keyboard],enabled);
    controller_chord.SetEnabled(enabled && chord==2);
}
bool IsOpen(){return open;}
bool Enabled(){return enabled;}
int ShortcutMode(){return chord;}
bool UsesControllerGlyphs(){return BbAtlasMenu::UsesControllerGlyphs();}
void OpenFromMenu(){SetOpen(true);}
void Triggers(unsigned char out,unsigned char in){trigger_out=out;trigger_in=in;}
void MappedPad(unsigned rising,unsigned char lx,unsigned char ly,unsigned char rx,unsigned char ry,unsigned held) {
    std::lock_guard<std::recursive_mutex> map_guard(map_mutex);
    if(!open)return;
    if(!pad_armed){if(!held&&std::abs(int(lx)-128)<24&&std::abs(int(ly)-128)<24&&std::abs(int(rx)-128)<24&&std::abs(int(ry)-128)<24)pad_armed=true;else return;}
    if(travel_dialog<0 && (rising&0x1000u))Recenter();
    if(travel_dialog<0 && (rising&0x8000u))ToggleFacing();
    // D-pad: up or left, down or right. A thumb that slips onto a second direction does not count twice.
    if(const unsigned way=rising&0xa0u;travel_dialog<0 && way && (held&0xa0u)==way){
        if(way==0x80u)StepLevel(-1);
        if(way==0x20u)StepLevel(1);
    }
    if(const unsigned way=rising&0x50u;travel_dialog<0 && way && (held&0xf0u)==way && way!=0x50u)HoldFilter(way==0x10u?-1:1);
    else if(filter_way.load() && !(held&(filter_way.load()<0?0x10u:0x40u)))filter_way=0;
    if((held&0xc00u)!=0xc00u && (rising&0xc00u)==0x400u)cycle_request=-1;
    if((held&0xc00u)!=0xc00u && (rising&0xc00u)==0x800u)cycle_request=1;
    // The farther a trigger is pulled, the faster the zoom. A pad without such triggers only reports the button.
    auto pull=[&](unsigned char value,unsigned button){const float v=value?std::clamp((value-20)/215.f,0.f,1.f):(held&button)?1.f:0.f;return v*(.35f+.65f*v);};
    zoom_held=pull(trigger_in,0x200u)-pull(trigger_out,0x100u);
    if(zoom_held.load()!=0)zoom_at_pointer=cursor_active;
    if(rising&runtime_map_confirm_button())confirm_request=true;
    auto axis=[](unsigned char value){const float v=(int(value)-128)/127.f;return std::abs(v)>.18f?v:0.f;};
    pointer_x=axis(lx);pointer_y=axis(ly);padx=axis(rx);pady=axis(ry);
}
bool CapturesInput(){return open || controller_chord.WantsCapture();}
void Tick(){std::lock_guard<std::recursive_mutex> map_guard(map_mutex);if(controller_chord.Tick(SDL_GetTicks()))SetOpen(!open);if(travel_monitor){const int status=runtime_atlas_travel_status();if(status<0||status==3)travel_monitor=false;if(status==-1){SetOpen(true);travel_message="You couldn't travel. Nothing was changed.";}}}
void Close(){std::lock_guard<std::recursive_mutex> map_guard(map_mutex);open=false;padx=pady=0;pointer_x=pointer_y=0;zoom_held=0;zoom_key=0;travel_dialog=-1;}
void Back(){back_request=true;}
namespace {
struct QaMouse {std::string action;float x=0,y=0,wheel=0;};
std::atomic<unsigned> qa_mouse_events{0};
void PushQaMouse(void* opaque) {
    auto* job=static_cast<QaMouse*>(opaque);
    // Run on SDL's window thread. Never send OS input or select another app's window.
    int count=0;SDL_Window** windows=SDL_GetWindows(&count);
    SDL_Window* window=windows&&count==1?windows[0]:nullptr;
    int width=0,height=0;
    const float density=window?SDL_GetWindowPixelDensity(window):0;
    if(window&&density>0&&job->action=="qa-resize"){
        if(job->x>=640&&job->x<=7680&&job->y>=360&&job->y<=4320){SDL_SetWindowSize(window,int(job->x/density),int(job->y/density));qa_mouse_events.fetch_add(1);}
        SDL_free(windows);delete job;return;
    }
    if(window && density>0 && SDL_GetWindowSizeInPixels(window,&width,&height) &&
       job->x>=0 && job->y>=0 && job->x<width && job->y<height) {
        const auto id=SDL_GetWindowID(window);SDL_Event event{};
        const float x=job->x/density,y=job->y/density;
        static bool held=false;
        if(job->action=="qa-key-insert") {
            event.type=SDL_EVENT_KEY_DOWN;event.key.windowID=id;
            event.key.key=SDLK_INSERT;event.key.scancode=SDL_SCANCODE_INSERT;event.key.down=true;
            if(SDL_PushEvent(&event))qa_mouse_events.fetch_add(1);
            event.type=SDL_EVENT_KEY_UP;event.key.down=false;
        } else if(job->action=="qa-mouse-move") {
            event.type=SDL_EVENT_MOUSE_MOTION;event.motion.windowID=id;
            event.motion.x=x;event.motion.y=y;event.motion.state=held?SDL_BUTTON_LMASK:0;
        } else if(job->action=="qa-mouse-down" || job->action=="qa-mouse-up") {
            held=job->action=="qa-mouse-down";
            event.type=held?SDL_EVENT_MOUSE_BUTTON_DOWN:SDL_EVENT_MOUSE_BUTTON_UP;
            event.button.windowID=id;event.button.x=x;event.button.y=y;
            event.button.button=SDL_BUTTON_LEFT;event.button.down=held;event.button.clicks=1;
        } else if(job->action=="qa-mouse-wheel") {
            event.type=SDL_EVENT_MOUSE_WHEEL;event.wheel.windowID=id;
            event.wheel.mouse_x=x;event.wheel.mouse_y=y;event.wheel.y=job->wheel;
        }
        if(event.type && SDL_PushEvent(&event))qa_mouse_events.fetch_add(1);
    }
    SDL_free(windows);delete job;
}
void QueueQaMouse(const std::string& command) {
    const char* qa=std::getenv("BB_ATLAS_QA");
    if(!qa || std::strcmp(qa,"1"))return;
    std::istringstream input(command);QaMouse job;std::string extra;
    if(!(input>>job.action>>job.x>>job.y) || !std::isfinite(job.x) || !std::isfinite(job.y))return;
    if(job.action=="qa-mouse-wheel") {
        if(!(input>>job.wheel) || !std::isfinite(job.wheel) || std::abs(job.wheel)>20)return;
    } else if(job.action!="qa-mouse-move" && job.action!="qa-mouse-down" && job.action!="qa-mouse-up" && job.action!="qa-resize")return;
    if(input>>extra)return;
    auto* copy=new QaMouse(job);
    if(!SDL_RunOnMainThread(PushQaMouse,copy,false))delete copy;
}
}
void PollTestCommands() {
    std::lock_guard<std::recursive_mutex> map_guard(map_mutex);
    measurement.Present();
    static const char* control=std::getenv("BB_MAP_TEST_CONTROL");
    if(!control || !*control)return;
    static uint64_t trace_sequence=0,last_request=0;
    static Json request_ack={{"id",0},{"state","none"}};
    static auto last=std::chrono::steady_clock::time_point{};
    const auto now=std::chrono::steady_clock::now();
    if(now-last<std::chrono::milliseconds(100))return;last=now;
    std::ifstream input(control);std::string command;
    if(input && std::getline(input,command)) {
        input.close();std::error_code ec;std::filesystem::remove(control,ec);
        if(BbMapStatic::Enabled()&&command.rfind("atlas2-request ",0)==0) {
            const char* qa=std::getenv("BB_ATLAS_QA");std::istringstream envelope(command.substr(15));uint64_t id=0;std::string requested;
            if(qa&&std::string(qa)=="1"&&(envelope>>id)&&id>last_request&&id>0&&std::getline(envelope>>std::ws,requested)&&!requested.empty()) {
                last_request=id;command=requested;request_ack={{"id",id},{"command",command},{"state","consumed"},{"frame",ImGui::GetFrameCount()}};
            }else {command.clear();}
        }
        if(command.rfind("atlas2-measure-",0)==0&&measurement.Enabled()) {
            if(command=="atlas2-measure-stop") {
                measurement.active=false;
                if(const char* trace=std::getenv("BB_MAP_TEST_TRACE")) {const auto result=std::string(trace)+".measurement.json",pending=result+".tmp";{std::ofstream f(pending);f<<measurement.Result().dump();}
#ifdef _WIN32
                    MoveFileExA(pending.c_str(),result.c_str(),MOVEFILE_REPLACE_EXISTING);
#else
                    std::error_code ec;std::filesystem::rename(pending,result,ec);
#endif
                }
            } else {
                const std::string start="atlas2-measure-start ",stat="atlas2-measure-open-static ",ref="atlas2-measure-open-reference ";
                if(command.rfind(start,0)==0)measurement.Start(command.substr(start.size()));
                if(command.rfind(stat,0)==0||command.rfind(ref,0)==0){const bool reference=command.rfind(ref,0)==0;measurement.Start(command.substr(reference?ref.size():stat.size()));auto setup=Atlas2Measure::Clock::now();BbMapStatic::Command(reference?"atlas2-reference":"atlas2-static");SetOpen(true);Recenter();measurement.setup_ms=std::chrono::duration<double,std::milli>(Atlas2Measure::Clock::now()-setup).count();}
            }
            request_ack["measurement_generation"]=measurement.generation;
        }
        if(command=="atlas2-audit-flags"&&BbMapStatic::Enabled()&&!measurement.active) {
            const char* qa=std::getenv("BB_ATLAS_QA");BbMapLocation fresh{};runtime_map_location(&fresh);
            if(qa&&std::string(qa)=="1"&&fresh.valid&&runtime_atlas_travel_supported()) {
                BbMapFeatures::Refresh(true);Json audit={{"schema",1},{"pose",{{"valid",true},{"block",fresh.block},{"x",fresh.x},{"y",fresh.y},{"z",fresh.z},{"yaw",fresh.yaw}}},{"areas",Json::array()}};
                for(const auto& a:areas){Json entries=Json::array();for(const auto& d:BbMapFeatures::Destinations())if(d.area==a.id){Json on=Json::array(),off=Json::array();for(unsigned i=0;i<d.native.on_count;++i)on.push_back(runtime_atlas_flag(d.native.on[i]));for(unsigned i=0;i<d.native.off_count;++i)off.push_back(runtime_atlas_flag(d.native.off[i]));entries.push_back({{"destination_id",d.native.return_point},{"unlock_required",d.native.unlock_flag!=0},{"unlock_state",d.native.unlock_flag?runtime_atlas_flag(d.native.unlock_flag):1},{"on_states",on},{"off_states",off},{"discovered",d.discovered},{"eligible",d.available}});}audit["areas"].push_back({{"area",a.name},{"destinations",entries}});}
                if(const char* trace=std::getenv("BB_MAP_TEST_TRACE")){const auto result=std::string(trace)+".flag-audit.json",pending=result+".tmp";{std::ofstream f(pending);f<<audit.dump();}
#ifdef _WIN32
                    MoveFileExA(pending.c_str(),result.c_str(),MOVEFILE_REPLACE_EXISTING);
#else
                    std::error_code ec;std::filesystem::rename(pending,result,ec);
#endif
                    request_ack["flag_audit_written"]=true;
                }
            } else request_ack["state"]="rejected";
        }
        if(command.rfind("qa-mouse-",0)==0 || command.rfind("qa-resize ",0)==0)QueueQaMouse(command);
        if(command=="qa-key-insert") {
            const char* qa=std::getenv("BB_ATLAS_QA");
            if(qa && !std::strcmp(qa,"1")) {
                auto* job=new QaMouse{"qa-key-insert"};
                if(!SDL_RunOnMainThread(PushQaMouse,job,false))delete job;
            }
        }
        if(command=="open" || command=="close") {SDL_Event e{};e.type=SDL_EVENT_KEY_DOWN;e.key.key=map_keys[keyboard];if((command=="open")!=bool(open))HandleEvent(e);}
        BbMapStatic::Command(command);
        if(BbMapStatic::Enabled()&&command.rfind("atlas2-travel ",0)==0) {
            const char* qa=std::getenv("BB_ATLAS_QA");
            request_ack["travel_request_result"]=0;request_ack["state"]="rejected";
            if(qa&&std::string(qa)=="1"&&runtime_atlas_travel_supported()) {
                try {const int point=std::stoi(command.substr(14));request_ack["return_point"]=point;BbMapLocation fresh{};runtime_map_location(&fresh);BbMapFeatures::Refresh(fresh.valid!=0);for(const auto& d:BbMapFeatures::Destinations())if(d.available&&d.native.return_point==point){const int accepted=runtime_atlas_travel_request(&d.native);request_ack["travel_request_result"]=accepted;request_ack["state"]=accepted?"accepted":"rejected";if(accepted){travel_monitor=true;travel_message.clear();Close();}break;}}catch(...){}
            }
        }
        if(command=="fit")Fit();
        if(command=="recenter")Recenter();
        if(command=="zoom-in"||command=="zoom-out")MappedPad(command=="zoom-in"?0x200:0x100,128,128);
        if(command=="pan-right"||command=="pan-stop")MappedPad(0,128,128,command=="pan-right"?205:128,128);
        if(command=="lamp-next"||command=="lamp-previous")cycle_request=command=="lamp-next"?1:-1;
        if(command=="map-confirm")confirm_request=true;
        if(command=="map-back")back_request=true;
        if(command=="controller-back")Close();
        if(command=="live"){preview_active=false;preview_area=-1;Recenter();}
        if(command=="shading")elevation_shading=!elevation_shading;
        if(command=="controller-elevation")MappedPad(0x8000,128,128);
        if(command.rfind("area ",0)==0) {
            const auto id=command.substr(5);
            for(size_t i=0;i<areas.size();++i)if(areas[i].id==id){if(!open)SetOpen(true);preview_active=true;preview_area=selected=int(i);Load(areas[i]);Fit();break;}
        }
        if(command=="disable"){enabled=false;Close();controller_chord.SetEnabled(false);}
        if(command=="enable"){enabled=true;controller_chord.SetEnabled(chord==2);}
        if(command=="controller-map"){SDL_Event e{};e.type=SDL_EVENT_GAMEPAD_BUTTON_DOWN;e.gbutton.button=SDL_GAMEPAD_BUTTON_RIGHT_STICK;HandleEvent(e);}
    }
    BbMapLocation sample{};runtime_map_location(&sample);location=sample;
    if(const char* trace=std::getenv("BB_MAP_TEST_TRACE")) {
        const auto temp=std::string(trace)+".tmp";
        BbMenuSoundStats audio_stats{};runtime_audio_menu_stats(&audio_stats);
        if(BbMapStatic::Enabled()) {
            auto stats=BbMapStatic::Stats();stats["pose"]={{"valid",sample.valid!=0},{"block",sample.block},{"x",sample.x},{"y",sample.y},{"z",sample.z},{"yaw",sample.yaw}};
            stats["schema"]=2;stats["sequence"]=++trace_sequence;stats["utc_ms"]=std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count();
#ifdef _WIN32
            stats["process_id"]=GetCurrentProcessId();
#else
            stats["process_id"]=0;
#endif
            stats["measurement"]=measurement.State();stats["ack"]=request_ack;stats["render"]=atlas2_render_state;stats["travel_status"]=runtime_atlas_travel_status();stats["travel_supported"]=runtime_atlas_travel_supported()!=0;
            BbMapMenu menu{};runtime_map_menu_state(&menu);stats["menu_top"]=menu.top_level!=0;stats["menu_supported"]=menu.supported!=0;
            stats["open"]=bool(open);stats["capture"]=CapturesInput();stats["zoom"]=zoom;stats["center"]={cx,cz};
            const int live=CurrentArea();if(live>=0&&open&&!measurement.active){stats["strict_layer"]=BbMapStatic::StrictLayer(areas[live].id,sample.x,sample.y,sample.z,sample.valid!=0);if(BbMapStatic::Mode()!=0&&reference_area.id==areas[live].id&&reference_area.loaded)stats["v1_layer"]=AutoLayerV1(reference_area);}
            stats["projection"]=BbMapStatic::ProjectionMetrics(sample.x,sample.z,zoom);stats["reference_commit"]="4ee4a0edf00ca87797e40f7ad73c27c9b2198625";
            stats["safe_destinations"]=Json::array();
            for(const auto& d:BbMapFeatures::Destinations())if(d.available){std::string label="Area00";for(const auto& a:areas)if(a.id==d.area)label=a.name;stats["safe_destinations"].push_back({{"area",label},{"region_id",d.area},{"return_point",d.native.return_point},{"arrival_xyz",{d.native.arrival[0],d.native.arrival[1],d.native.arrival[2]}},{"marker_xyz",{d.x,d.y,d.z}}});}
            stats["destination_inventory"]=Json::array();
            for(const auto& a:areas){int total=0,discovered=0,eligible=0;for(const auto& d:BbMapFeatures::Destinations())if(d.area==a.id){++total;discovered+=d.discovered;eligible+=d.available;}stats["destination_inventory"].push_back({{"area",a.name},{"authored",total},{"discovered",discovered},{"eligible",eligible},{"flags_valid",sample.valid!=0}});}
            const auto destination=std::string(trace)+".atlas2.json",pending=destination+".tmp";
            {std::ofstream f(pending);f<<stats.dump();}
#ifdef _WIN32
            MoveFileExA(pending.c_str(),destination.c_str(),MOVEFILE_REPLACE_EXISTING);
#else
            std::error_code ec;std::filesystem::rename(pending,destination,ec);
#endif
        }
        if(!measurement.Enabled()){BbMapMenu menu_state{};runtime_map_menu_state(&menu_state);std::ofstream f(temp);const int live=CurrentArea();int live_layer=-1;if(live>=0&&Load(areas[live]))live_layer=AutoLayer(areas[live]);f<<Json{{"ui",qa_layout},{"audio_decoded_move",audio_stats.decoded_move},{"audio_decoded_select",audio_stats.decoded_select},{"audio_queued_move",audio_stats.queued_move},{"audio_queued_select",audio_stats.queued_select},{"audio_mixed_move",audio_stats.mixed_move},{"audio_mixed_select",audio_stats.mixed_select},{"audio_muted",audio_stats.muted},{"valid",sample.valid!=0},{"block",sample.block},{"x",sample.x},{"y",sample.y},{"z",sample.z},{"yaw",sample.yaw},{"menu",runtime_map_menu_open()!=0},{"menu_supported",menu_state.supported!=0},{"menu_top",menu_state.top_level!=0},{"native_focus",menu_state.selected},{"atlas_focus",BbAtlasMenu::Focused()},{"tile",BbAtlasMenu::Visible()},{"confirm",runtime_map_confirm_button()},{"open",bool(open)},{"capture",CapturesInput()},{"qa_mouse_events",qa_mouse_events.load()},{"enabled",enabled},{"shading",elevation_shading},{"travel_supported",runtime_atlas_travel_supported()!=0},{"travel_status",runtime_atlas_travel_status()},{"available_lamps",BbMapFeatures::Available().size()},{"selected_destination",selected_destination},{"travel_dialog",travel_dialog},{"items_enabled",BbMapFeatures::ItemsEnabled()},{"fog_enabled",BbMapFeatures::FogEnabled()},{"feature_error",BbMapFeatures::Error()},{"lamp_central",runtime_atlas_flag(12417830)},{"lamp_cathedral",runtime_atlas_flag(12407810)},{"boss_gascoigne",runtime_atlas_flag(12411800)},{"boss_amelia",runtime_atlas_flag(12401800)},{"selected",selected},{"current_layer",live_layer},{"zoom",zoom},{"cx",cx},{"cz",cz},{"follow",follow},{"title",live>=0?LocationTitle(areas[live]):std::string{}},{"subtitle",live>=0?LocationSubtitle(areas[live]):std::string{}}}.dump();}
#ifdef _WIN32
        MoveFileExA(temp.c_str(),trace,MOVEFILE_REPLACE_EXISTING);
#else
        std::error_code ec;std::filesystem::rename(temp,trace,ec);
#endif
    }
}
bool HandleEvent(const SDL_Event& e) {
    std::lock_guard<std::recursive_mutex> map_guard(map_mutex);
    if(controller_chord.HandleEvent(e))return true;
    if(e.type==SDL_EVENT_KEY_UP&&(e.key.key==SDLK_MINUS||e.key.key==SDLK_KP_MINUS||e.key.key==SDLK_EQUALS||e.key.key==SDLK_KP_PLUS))zoom_key=0;
    if(e.type==SDL_EVENT_KEY_UP&&(e.key.key==SDLK_UP||e.key.key==SDLK_DOWN))filter_way=0;
    if(!enabled)return false;
    auto step=[](int way){zoom_push.fetch_add(way*.2231f);zoom_key=way;zoom_key_since=SDL_GetTicks();zoom_at_pointer=false;return true;};
    if(e.type==SDL_EVENT_KEY_DOWN && !e.key.repeat) {
        if(e.key.key==map_keys[keyboard]){SetOpen(!open);return true;}
        if(open && e.key.key==SDLK_ESCAPE){Back();return true;}
        if(open && e.key.key==SDLK_Q){cycle_request=-1;return true;}
        if(open && e.key.key==SDLK_E){cycle_request=1;return true;}
        if(open && (e.key.key==SDLK_RETURN || e.key.key==SDLK_KP_ENTER)){confirm_request=true;return true;}
        if(open && (e.key.key==SDLK_MINUS || e.key.key==SDLK_KP_MINUS))return step(-1);
        if(open && (e.key.key==SDLK_EQUALS || e.key.key==SDLK_KP_PLUS))return step(1);
        if(open && e.key.key==SDLK_HOME){Recenter();return true;}
        if(open && e.key.key==SDLK_R){ToggleFacing();return true;}
        if(open && (e.key.key==SDLK_UP||e.key.key==SDLK_DOWN)){HoldFilter(e.key.key==SDLK_UP?-1:1);return true;}
        if(open && e.key.key==SDLK_SPACE){confirm_request=true;return true;}
        if(open && e.key.key==SDLK_LEFT){StepLevel(-1);return true;}
        if(open && e.key.key==SDLK_RIGHT){StepLevel(1);return true;}
        if(open && e.key.key==SDLK_H){elevation_shading=!elevation_shading;return true;}
    }
    // Actual mapped controller input is routed once at runtime_pad's logical
    // sample boundary. SDL physical events cannot bypass remapped bindings.
    if(e.type==SDL_EVENT_WINDOW_FOCUS_LOST)Close();
    return false;
}
void Settings() {
    std::lock_guard<std::recursive_mutex> map_guard(map_mutex);
    ImGui::SeparatorText("Navigation map");
    ImGui::BeginDisabled(std::getenv("BB_ATLAS_ENABLED")!=nullptr);
    if(ImGui::Checkbox("Enable full-screen map",&enabled)){if(!enabled)Close();controller_chord.SetEnabled(enabled && chord==2);Save();}
    ImGui::EndDisabled();
    if(std::getenv("BB_ATLAS_ENABLED"))ImGui::TextDisabled("Enable or disable Hunter's Atlas in the launcher.");
    if(ImGui::Combo("Map key",&keyboard,key_names,3))Save();
    const char* chords[]={"Disabled","Open game menu, then click right stick (R3)","Hold LB / L1 + RB / R1 + Menu / Options for about 650 ms"};
    if(ImGui::Combo("Map controller shortcut",&chord,chords,3)){controller_chord.SetEnabled(enabled && chord==2);Save();}
    if(enabled && ImGui::Button("Open map"))SetOpen(true);
    ImGui::TextWrapped("Select Map in the game's quick menu, or click its fourth tile. Back returns to the same menu. Keyboard and controller shortcuts are optional.");
    if(!atlas_error.empty())ImGui::TextWrapped("Map data unavailable: %s",atlas_error.c_str());
}
void PreviewSetView(float x,float z,float normalizedZoom){cx=x;cz=z;zoom=zoom_to=normalizedZoom*MapUiScale();zoom_ui_scale=MapUiScale();follow=false;}
void SetTitleFont(ImFont* font){title_font=font;}
ImFont* TitleFont(){return title_font?title_font:ImGui::GetFont();}
void Draw() {
    std::lock_guard<std::recursive_mutex> map_guard(map_mutex);
    Atlas2Measure::Scope measure_scope(measurement);
    if(!open)return;
    const float current_ui_scale=MapUiScale();
    if(zoom_ui_scale>0){zoom*=current_ui_scale/zoom_ui_scale;zoom_to*=current_ui_scale/zoom_ui_scale;}
    zoom_ui_scale=current_ui_scale;
    runtime_map_location(&location);
    if(BbMapStatic::Enabled()&&!location.valid)BbMapStatic::Select({},0,0,0,false);
    BbMapFeatures::Refresh(location.valid!=0);
    const bool cancel_dialog=back_request.exchange(false);
    if(cancel_dialog && travel_dialog<0){Close();return;}
    const bool confirm=confirm_request.exchange(false),dialog_was_open=travel_dialog>=0;
    RepeatFilter();if(pointer_x.load()||pointer_y.load())list_last=false;
    const int direction=cycle_request.exchange(0);
    const auto& destinations=BbMapFeatures::Destinations();
    Json drawn_lamps=Json::array();
    if(direction && !dialog_was_open && BbMapFeatures::TravelEnabled()) {
        const auto available_destinations=BbMapFeatures::Available();
        if(!available_destinations.empty()) {
            auto found=std::find(available_destinations.begin(),available_destinations.end(),selected_destination);
            int next=found==available_destinations.end()?(direction>0?0:int(available_destinations.size())-1):
                (int(found-available_destinations.begin())+direction+int(available_destinations.size()))%int(available_destinations.size());
            selected_destination=available_destinations[next];const auto& d=destinations[selected_destination];
            for(size_t i=0;i<areas.size();++i)if(areas[i].id==d.area){selected=int(i);preview_active=true;preview_area=selected;follow=false;Load(areas[i]);cx=d.x;cz=d.z;cursor_u=cursor_v=.5f;break;}
        }else travel_message="No available lamps for this character.";
    }
    const int current=CurrentArea();
    if(!preview_active) {
        if(current!=selected){Start();selected=current;}
        if(current>=0 && follow)Load(areas[current]);
    }
    // Zoomed out, the place becomes its picture (picture 0 to 1), then the other unlocked places come in around it (world 0 to 1).
    const bool world_ready=BbWorld::Ready()&&BbMapStatic::Enabled()&&BbMapStatic::Mode()==0&&current>=0;
    const int home=world_ready?BbWorld::PlaceOf(areas[current].id,location.x,location.z):-1;
    if(world_ready){BbWorld::Look(home);if(place<0||BbWorld::places[place].area!=areas[selected].id)place=preview_active?BbWorld::PlaceOf(areas[selected].id,cx,cz):home;}
    float picture=world_ready?BbWorld::Far(zoom/current_ui_scale,BbWorld::kPicture,BbWorld::kWorld):0,world=world_ready?BbWorld::Far(zoom/current_ui_scale,BbWorld::kWorld,BbWorld::kWhole):0;
    // North up, a place lies the way it does on the world map.
    const bool hunter_here=location.valid&&current==selected&&!preview_active;
    if(!facing_up||hunter_here||world>=.5f||turn_snap) {
        const float upright=world_ready&&place>=0?BbWorld::places[place].turn:0;
        float target=upright;if(facing_up&&hunter_here&&world<.5f){const auto dir=FacingOnMap(location.yaw);target=-std::atan2(dir.x,-dir.y);}
        const float left=std::remainder(target-map_turn,6.28318531f);
        if(turn_snap||!std::isfinite(left)||std::abs(left)<.002f)map_turn=std::isfinite(target)?target:upright;else map_turn=std::remainder(map_turn+left*(1-std::exp(-14*ImGui::GetIO().DeltaTime)),6.28318531f);
        turn_snap=false;
    }
    float turn_cos=std::cos(map_turn),turn_sin=std::sin(map_turn);
    auto unturned=[&](float x,float y){return ImVec2(x*turn_cos+y*turn_sin,y*turn_cos-x*turn_sin);}; // a movement on the screen, on the unturned map
    auto* vp=ImGui::GetMainViewport();const float scale=MapUiScale();
    ImGui::SetNextWindowPos(vp->Pos);ImGui::SetNextWindowSize(vp->Size);
    ImGui::SetNextWindowBgAlpha(1.0f);
    ImGui::Begin("Hunter's Atlas##map",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoBringToFrontOnFocus);
    const ImVec2 screen=ImGui::GetWindowPos(),full=ImGui::GetWindowSize();auto* draw=ImGui::GetWindowDrawList();
    const ImU32 paper=IM_COL32(223,214,187,255),muted=IM_COL32(185,180,161,255);
    // Match the dark gray ground of background.bbra across both launcher editions,
    // including the full viewport and any artwork fallback or aspect-ratio gutter.
    draw->AddRectFilled(screen,ImVec2(screen.x+full.x,screen.y+full.y),IM_COL32(23,23,22,255));
    BbMapArt::DrawBackground(draw,screen,ImVec2(screen.x+full.x,screen.y+full.y));
    const BbAtlasStyle::Layout layout(full.x,full.y,screen.x,screen.y);
    auto at=[&](float x,float y){const auto p=layout.At(x,y);return ImVec2(p.x,p.z);};
    auto ornament=[&](float x,float y,float r,ImU32 color){const auto p=at(x,y);const float d=r*scale;draw->AddQuad(ImVec2(p.x-d,p.y),ImVec2(p.x,p.y-d*.55f),ImVec2(p.x+d,p.y),ImVec2(p.x,p.y+d*.55f),color,.7f*scale);};
    const ImU32 rule=IM_COL32(152,146,128,125);
    draw->AddRect(at(10,8),at(1270,710),IM_COL32(156,148,126,95),0,0,.8f*scale);
    // Frame details remain decoration; no semantic map geometry is created.
    for(float x:{10.f,1270.f})for(float y:{8.f,710.f}){const float sx=x<640?1.f:-1.f,sy=y<360?1.f:-1.f;draw->AddBezierCubic(at(x,y+sy*42),at(x+sx*3,y+sy*4),at(x+sx*24,y+sy*26),at(x+sx*42,y),rule,.7f*scale);ornament(x+sx*16,y+sy*15,4,rule);}
    const bool available=selected>=0&&Load(areas[selected])&&(!preview_active?location.valid&&current==selected:true);
    const std::string title=std::getenv("BB_ATLAS_REVIEW_SAFE")&&available?areas[selected].name:available?(preview_active?areas[selected].name:LocationTitle(areas[selected])):(location.valid?"Location unavailable":"Awaiting your location");
    const std::string subtitle=std::getenv("BB_ATLAS_REVIEW_SAFE")?std::string{}:available?(preview_active&&selected_destination>=0?destinations[selected_destination].name:LocationSubtitle(areas[selected])):std::string{};
    ImFont* font=title_font?title_font:ImGui::GetFont();
    // Fit the actual UTF-8 string, then align visible glyph bounds rather than
    // assuming a font's nominal point size equals its cap height.
    auto centered=[&](const std::string& text,float visible_top,float preferred,float minimum,float max_width,float region_height,ImU32 color){
        float size=preferred*scale;const float limit=max_width*scale;
        auto extent=font->CalcTextSizeA(size,FLT_MAX,0,text.c_str());
        if(extent.x>limit)size=std::max(minimum*scale,size*limit/extent.x);
        extent=font->CalcTextSizeA(size,FLT_MAX,0,text.c_str());
        auto glyphBounds=[&](float at_size){
            float top=at_size,bottom=0;auto* baked=font->GetFontBaked(at_size);
            for(size_t i=0;i<text.size();){uint32_t ch=static_cast<unsigned char>(text[i++]);int extra=0;if(ch>=0xc0&&ch<0xe0){ch&=31;extra=1;}else if(ch>=0xe0&&ch<0xf0){ch&=15;extra=2;}else if(ch>=0xf0){ch&=7;extra=3;}for(int j=0;j<extra&&i<text.size();++j)ch=(ch<<6)|(static_cast<unsigned char>(text[i++])&63);if(auto* g=baked->FindGlyph(ImWchar(ch));g&&g->Visible){top=std::min(top,g->Y0);bottom=std::max(bottom,g->Y1);}}
            return std::pair{top,bottom};
        };
        auto bounds=glyphBounds(size);
        if(bounds.second-bounds.first>region_height*scale){size*=region_height*scale/(bounds.second-bounds.first);bounds=glyphBounds(size);extent=font->CalcTextSizeA(size,FLT_MAX,0,text.c_str());}
        if(extent.x>limit&&size*limit/extent.x>=minimum*.5f*scale){size*=.99f*limit/extent.x;bounds=glyphBounds(size);extent=font->CalcTextSizeA(size,FLT_MAX,0,text.c_str());} // a long name shrinks to one centred line
        const float glyph_top=bounds.first;
        const float top=layout.y+visible_top*scale;
        if(extent.x>limit){size=std::min(minimum*.8f,region_height*.5f)*scale;draw->PushClipRect(at((1280-max_width)*.5f,visible_top-2),at((1280+max_width)*.5f,visible_top+region_height),true);draw->AddText(font,size,ImVec2(layout.x+(1280*scale-limit)*.5f,top),color,text.c_str(),nullptr,limit);draw->PopClipRect();}
        else draw->AddText(font,size,ImVec2(layout.x+(1280*scale-extent.x)*.5f,top-glyph_top),color,text.c_str());
    };
    const float near_text=std::clamp(1-world*2.5f,0.f,1.f),far_text=std::clamp(world*2.5f-1.5f,0.f,1.f);
    if(far_text>0)centered("World Map",BbAtlasStyle::Layout::title_top,BbAtlasStyle::Layout::title_size,BbAtlasStyle::Layout::title_min,BbAtlasStyle::Layout::title_width,BbAtlasStyle::Layout::title_region_h,BbWorld::Fade(paper,far_text));
    if(near_text>0)centered(title,BbAtlasStyle::Layout::title_top,BbAtlasStyle::Layout::title_size,BbAtlasStyle::Layout::title_min,BbAtlasStyle::Layout::title_width,BbAtlasStyle::Layout::title_region_h,BbWorld::Fade(paper,near_text));
    draw->AddLine(at(320,BbAtlasStyle::Layout::header_rule),at(960,BbAtlasStyle::Layout::header_rule),rule,.8f*scale);
    for(float x:{336.f,640.f,944.f})ornament(x,BbAtlasStyle::Layout::header_rule,x==640?5.f:3.f,rule);
    if(far_text>0&&place>=0)centered(home>=0&&!BbWorld::places[home].seen?"You have not found the map of this area yet":BbWorld::places[place].name,BbAtlasStyle::Layout::subtitle_top,BbAtlasStyle::Layout::subtitle_size,BbAtlasStyle::Layout::subtitle_min,BbAtlasStyle::Layout::subtitle_width,BbAtlasStyle::Layout::subtitle_region_h,BbWorld::Fade(muted,far_text));
    if(!subtitle.empty()&&near_text>0)centered(subtitle,BbAtlasStyle::Layout::subtitle_top,BbAtlasStyle::Layout::subtitle_size,BbAtlasStyle::Layout::subtitle_min,BbAtlasStyle::Layout::subtitle_width,BbAtlasStyle::Layout::subtitle_region_h,BbWorld::Fade(muted,near_text));
    const bool illustrated=BbMapStatic::Illustrated();
    const auto canvas=layout.Canvas();
    const ImVec2 origin(canvas.x,canvas.y),canvas_size(canvas.w,canvas.h);
    draw->PushClipRect(origin,ImVec2(origin.x+canvas_size.x,origin.y+canvas_size.y),true);
    // Unoccupied illustrated-map space reveals the same background painting.
    ImGui::SetCursorScreenPos(origin);ImGui::InvisibleButton("atlas-canvas",canvas_size,ImGuiButtonFlags_MouseButtonLeft);
    const bool hovered=ImGui::IsItemHovered();const ImVec2 canvas_center(origin.x+canvas_size.x*.5f,origin.y+canvas_size.y*.5f);
    if(ImGui::IsMouseClicked(ImGuiMouseButton_Left))map_dragged=false;
    if(hovered&&ImGui::IsMouseDragging(ImGuiMouseButton_Left))map_dragged=true;
    if(!dialog_was_open&&hovered&&ImGui::IsMouseDragging(ImGuiMouseButton_Left)){follow=fly_home=false;const auto d=unturned(ImGui::GetIO().MouseDelta.x,ImGui::GetIO().MouseDelta.y);cx-=d.x/zoom;cz+=d.y/zoom;}
    const bool by_stick=UsesControllerGlyphs();const float frame_time=std::min(ImGui::GetIO().DeltaTime,.05f);
    if(!dialog_was_open&&by_stick&&canvas_size.x>1&&canvas_size.y>1) {
        const float px=pointer_x.load(),py=pointer_y.load(),push=std::hypot(px,py);
        if(push>0) { // slower on something with a name; pushed against the edge, the cursor moves the map
            cursor_active=true;const float step=580*scale*frame_time*std::pow(std::min(push,1.f),1.5f)*(cursor_on?.6f:1.f)/push,edge=26*scale;
            const float x=canvas_size.x*cursor_u+px*step,y=canvas_size.y*cursor_v+py*step;
            const float in_x=std::clamp(x,edge,canvas_size.x-edge),in_y=std::clamp(y,edge,canvas_size.y-edge);
            cursor_u=in_x/canvas_size.x;cursor_v=in_y/canvas_size.y;
            if(x!=in_x||y!=in_y){follow=fly_home=false;const auto d=unturned(x-in_x,y-in_y);cx+=d.x/zoom;cz-=d.y/zoom;}
        }
    }
    const ImVec2 pointer=by_stick?ImVec2(origin.x+canvas_size.x*cursor_u,origin.y+canvas_size.y*cursor_v):ImGui::GetIO().MousePos;
    if(!dialog_was_open&&(padx||pady)){follow=fly_home=false;const auto d=unturned(padx,pady);const float push=std::hypot(padx,pady),step=500*scale*frame_time*std::pow(std::min(push,1.f),1.5f)/(push*zoom);cx+=d.x*step;cz-=d.y*step;}
    // Zoom, then keep the right spot in its place on the screen: what the cursor or the mouse is on, or the hunter.
    BbWorld::Box whole;if(world_ready)whole=BbWorld::Bounds();
    const float farthest=world_ready?std::min({(canvas_size.x-60*scale)/(whole.x1-whole.x0),(canvas_size.y-56*scale)/(whole.z1-whole.z0),.66f*scale}):.15f*scale;
    const float wheel=!dialog_was_open&&hovered?ImGui::GetIO().MouseWheel:0,zoom_was=zoom;if(wheel)zoom_at_pointer=true;
    if(!dialog_was_open)MoveZoom(wheel,farthest,frame_time);
    const bool home_unknown=world_ready&&home>=0&&!BbWorld::places[home].seen;
    if(home_unknown&&(by_stick?cursor_active:hovered&&wheel))follow=false;
    if(world_ready&&place>=0&&!BbWorld::places[place].seen){zoom=std::min(zoom,BbWorld::kWhole*scale);zoom_to=std::min(zoom_to,BbWorld::kWhole*scale);} // no map of it yet: only the whole world
    if(zoom!=zoom_was) {
        const float by=1/zoom_was-1/zoom;
        if(zoom_at_pointer){const auto d=unturned(pointer.x-canvas_center.x,pointer.y-canvas_center.y);follow=false;cx+=d.x*by;cz-=d.y*by;}
        else if(follow&&current==selected){cx=location.x-(location.x-cx)*zoom_was/zoom;cz=location.z-(location.z-cz)*zoom_was/zoom;}
    }
    if(fly_home&&!(world_ready&&place>=0&&home>=0))fly_home=false;
    if(fly_home) {
        flight.t=std::min(1.f,flight.t+frame_time/1.6f);auto ease=[](float v){v=std::clamp(v,0.f,1.f);return v*v*(3-2*v);};
        const auto& to=BbWorld::places[home];const auto goal=to.Out(location.x,location.z);const float t=flight.t,apart=std::hypot(goal.x-flight.x,goal.y-flight.z),low=std::log(std::min(std::clamp(420*scale/std::max(apart,1.f),farthest,.62f*scale),flight.zoom)),down=ease(t/.45f),up=ease((t-.55f)/.45f),along=ease((t-.25f)/.5f);
        zoom=zoom_to=std::exp(std::log(flight.zoom)+(low-std::log(flight.zoom))*down+(std::log(kNear*scale)-low)*up);
        const auto middle=BbWorld::places[place].In(flight.x+(goal.x-flight.x)*along,flight.z+(goal.y-flight.z)*along);cx=middle.x;cz=middle.y;
    }
    if(world_ready){picture=BbWorld::Far(zoom/scale,BbWorld::kPicture,BbWorld::kWorld);world=BbWorld::Far(zoom/scale,BbWorld::kWorld,BbWorld::kWhole);}
    const float pull=world_ready?BbWorld::Far(zoom/scale,BbWorld::kPicture,BbWorld::kWhole):0;
    if(follow&&current==selected) { // the hunter moves to the middle, unless the whole world is in view
        const float x=(location.x-cx)*zoom,z=(location.z-cz)*zoom;
        if(pull==0&&std::hypot(x,z)<1.5f){cx=location.x;cz=location.z;}
        else{const float by=1-std::exp(-9*frame_time*(1-pull));cx+=x*by/zoom;cz+=z*by/zoom;}
    }
    if(world_ready&&place>=0) {
        auto& places=BbWorld::places;
        auto front=[&](int next){ // the map is about another place from now on; nothing moves on the screen
            if(next<0||next==place)return;
            const auto spot=places[place].Out(cx,cz),middle=places[next].In(spot.x,spot.y);cx=middle.x;cz=middle.y;
            map_turn=std::remainder(map_turn+places[next].turn-places[place].turn,6.28318531f);turn_cos=std::cos(map_turn);turn_sin=std::sin(map_turn);place=next;
            if(areas[selected].id==places[next].area)return;
            for(size_t i=0;i<areas.size();++i)if(areas[i].id==places[next].area){selected=int(i);break;}
            preview_active=selected!=current;preview_area=preview_active?selected:-1;selected_destination=-1;detail=0;Load(areas[selected]);
        };
        if(picture>=1) {
            if(fly_home){if(flight.t>.4f)front(home);}
            else if(follow)front(home);
            else{ // the place under the cursor or the mouse, otherwise the one in the middle
                ImVec2 look(cx,cz);if(by_stick?cursor_active:hovered){const auto d=unturned(pointer.x-canvas_center.x,pointer.y-canvas_center.y);look.x+=d.x/zoom;look.y-=d.y/zoom;}
                look=places[place].Out(look.x,look.y);ImVec2 floor;const int next=BbWorld::Nearest(look,place,&floor);front(next);
                if(zoom>zoom_was){const float by=1-std::pow(zoom_was/zoom,4.f);const auto to=places[place].In(floor.x,floor.y),from=places[place].In(look.x,look.y);cx+=(to.x-from.x)*by;cz+=(to.y-from.y)*by;} // zooming in never ends in empty space
            }
        }else if(picture==0&&!fly_home)place=BbWorld::PlaceOf(areas[selected].id,cx,cz);
        // Zoomed out, the whole world moves to the middle.
        const float edge=30*scale,half_x=(canvas_size.x*.5f-edge)/zoom,half_z=(canvas_size.y*.5f-edge)/zoom;
        auto inside=[](float v,float lo,float hi){return lo<hi?std::clamp(v,lo,hi):(lo+hi)*.5f;};
        const float by=fly_home?0.f:1-std::exp(-14*frame_time*pull*pull);
        if(by>0) {
            const auto was=places[place].Out(cx,cz);
            const auto middle=places[place].In(was.x+(inside(was.x,whole.x0+half_x,whole.x1-half_x)-was.x)*by,was.y+(inside(was.y,whole.z0+half_z,whole.z1-half_z)-was.y)*by);cx=middle.x;cz=middle.y;
        }
        if(fly_home&&flight.t>=1){fly_home=false;if(place==home)follow=true;}
        for(size_t i=0;i<places.size();++i){auto& f=places[i].front;const float goal=int(i)==place?1.f:0.f;f=world>0?f+(goal-f)*(1-std::exp(-12*frame_time)):goal;}
        if(BbMapStatic::Shows(areas[selected].id))detail=std::min(1.f,detail+6*frame_time);
    }
    const float own=(1-std::clamp(picture*2-1,0.f,1.f))*detail,marks=(1-picture)*detail; // how strongly the place's own drawing and its small marks show
    auto project=[&](float x,float z){const float dx=(x-cx)*zoom,dy=-(z-cz)*zoom;return ImVec2(canvas_center.x+(dx*turn_cos-dy*turn_sin),canvas_center.y+(dx*turn_sin+dy*turn_cos));};
    // Everything with a name within reach of the cursor or the mouse. The nearest one gets a ring and the card.
    struct Find {ImVec2 at;float distance,ring;std::string text;ImU32 color;int shape;int lamp=-1;};
    std::vector<Find> finds;std::string card;ImVec2 card_at;ImU32 card_color=0;int card_shape=-1;
    const bool pointing=!dialog_was_open&&(by_stick?cursor_active:hovered&&!ImGui::IsMouseDragging(ImGuiMouseButton_Left));
    auto touch=[&](ImVec2 p,float reach,float ring,const std::string& text,ImU32 color,int shape){if(!pointing)return;const float distance=std::hypot(pointer.x-p.x,pointer.y-p.y);if(distance<(by_stick?24.f:reach)*scale)finds.push_back({p,distance,ring*scale,text,color,shape,-1});};
    float render_y=location.y;
    auto visible=[&](float minx,float minz,float maxx,float maxz){if(selected>=0&&(!BbMapFeatures::Revealed(areas[selected].id,(minx+maxx)*.5f,render_y,(minz+maxz)*.5f)||!BbMapFeatures::Revealed(areas[selected].id,minx,render_y,minz)||!BbMapFeatures::Revealed(areas[selected].id,maxx,render_y,maxz)))return false;const ImVec2 k[4]={project(minx,maxz),project(maxx,minz),project(minx,minz),project(maxx,maxz)};const auto [left,right]=std::minmax({k[0].x,k[1].x,k[2].x,k[3].x});const auto [top,bottom]=std::minmax({k[0].y,k[1].y,k[2].y,k[3].y});return !(right<origin.x||left>origin.x+canvas_size.x||bottom<origin.y||top>origin.y+canvas_size.y);};
    auto outline=[&](const std::vector<Point>& ring,ImU32 color,float width){for(size_t i=0;i<ring.size();++i){const auto a=ring[i],b=ring[(i+1)%ring.size()];if(visible(std::min(a.x,b.x),std::min(a.z,b.z),std::max(a.x,b.x),std::max(a.z,b.z)))draw->AddLine(project(a.x,a.z),project(b.x,b.z),color,width);}};
    if(!available){const char* message=location.valid?"Map data is not available for this location":"Your position is unavailable while loading or outside a supported area";const ImVec2 extent=font->CalcTextSizeA(20*scale,FLT_MAX,0,message);draw->AddText(font,20*scale,ImVec2(canvas_center.x-extent.x*.5f,canvas_center.y-10*scale),muted,message);}
    else {
        auto& metadata=areas[selected];
        if(BbMapStatic::Enabled()&&BbMapStatic::Mode()!=0&&reference_area.id!=metadata.id){reference_area=Area{};reference_area.id=metadata.id;reference_area.name=metadata.name;std::copy(std::begin(metadata.bounds),std::end(metadata.bounds),reference_area.bounds);}
        const bool reference=BbMapStatic::Enabled()&&BbMapStatic::Mode()!=0&&Load(reference_area);
        auto& a=reference?reference_area:metadata;
        int active=current==selected&&!preview_active?(reference&&measurement.Enabled()&&BbMapStatic::ManualLayer()<0?AutoLayerV1(a):AutoLayer(a)):PrimaryLayer(a);
        if(preview_active&&selected_destination>=0&&destinations[selected_destination].area==a.id){const auto saved=location;const auto& d=destinations[selected_destination];location.x=d.x;location.y=d.y;location.z=d.z;active=AutoLayer(a);location=saved;}
        if(active>=0)render_y=a.layers[active].anchor;
        if(BbMapStatic::Enabled()) {
            atlas2_render_state={{"frame",ImGui::GetFrameCount()},{"mode",BbMapStatic::Mode()},{"region_id",a.id},{"area",metadata.name},{"layer",active},{"preview",preview_active},{"zoom",zoom},{"center",{cx,cz}},{"ui_scale",scale},{"canvas_size",{canvas_size.x,canvas_size.y}},{"viewport_size",{full.x,full.y}},{"feature_settings",{{"fog",BbMapFeatures::FogEnabled()},{"items",BbMapFeatures::ItemsEnabled()},{"travel",BbMapFeatures::TravelEnabled()}}},{"pose",{{"valid",location.valid!=0},{"block",location.block},{"x",location.x},{"y",location.y},{"z",location.z},{"yaw",location.yaw}}}};
            if(current==selected&&!preview_active&&!measurement.active){atlas2_render_state["strict_layer"]=BbMapStatic::StrictLayer(a.id,location.x,location.y,location.z,location.valid!=0);if(reference)atlas2_render_state["v1_layer"]=measurement.Enabled()?active:AutoLayerV1(reference_area);}
        }
        if(!BbMapStatic::Enabled()||BbMapStatic::Mode()!=0) {
        // Reserve actual glyph footprints in screen space as well as excluding
        // collision floors in world space. Transparent icon edges stay clean.
        std::vector<BbAtlasStyle::Box> glyph_masks;
        auto reserveGlyph=[&](float x,float y,float z,float radius,bool all_levels=false){if(!all_levels&&active>=0&&std::abs(y-a.layers[active].anchor)>std::max(6.f,a.layers[active].span*1.4f))return;const auto p=project(x,z);const float r=radius*scale;glyph_masks.push_back({p.x-r,p.y-r,2*r,2*r});};
        for(const auto& lamp:destinations)if(lamp.area==a.id&&lamp.discovered)reserveGlyph(lamp.x,lamp.y,lamp.z,18,true);
        for(const auto& marker:a.markers)reserveGlyph(marker.x,marker.y,marker.z,18);
        if(current==selected&&!preview_active)reserveGlyph(location.x,location.y,location.z,20);
        const auto compass=at(BbAtlasStyle::Layout::compass_x,BbAtlasStyle::Layout::compass_y);glyph_masks.push_back({compass.x-38*scale,compass.y-38*scale,76*scale,76*scale});

        std::vector<std::pair<float,float>> blocked;
        auto scratch=[&](ImVec2 a,ImVec2 b,ImU32 color){
            blocked.clear();const BbAtlasStyle::Point p{a.x,a.y},q{b.x,b.y};
            for(const auto& r:glyph_masks){if(std::max(a.x,b.x)<r.x||std::min(a.x,b.x)>r.x+r.w||std::max(a.y,b.y)<r.y||std::min(a.y,b.y)>r.y+r.h)continue;const std::array<BbAtlasStyle::Point,4> polygon={BbAtlasStyle::Point{r.x,r.y},BbAtlasStyle::Point{r.x+r.w,r.y},BbAtlasStyle::Point{r.x+r.w,r.y+r.h},BbAtlasStyle::Point{r.x,r.y+r.h}};float lo,hi;if(BbAtlasStyle::Clip(polygon,p,q,lo,hi))blocked.emplace_back(lo,hi);}
            std::sort(blocked.begin(),blocked.end());float begin=0;
            auto emit=[&](float lo,float hi){if(hi-lo<.001f)return;const auto u=BbAtlasStyle::Mix(p,q,lo),v=BbAtlasStyle::Mix(p,q,hi);draw->AddLine(ImVec2(u.x,u.z),ImVec2(v.x,v.z),color,std::clamp(.72f*scale,.6f,1.3f));};
            for(const auto& interval:blocked){if(interval.first>begin)emit(begin,interval.first);begin=std::max(begin,interval.second);}if(begin<1)emit(begin,1);
        };
        const ImVec2 texture_origin((a.bounds[0]+a.bounds[2])*.5f,(a.bounds[1]+a.bounds[3])*.5f);
        const float texture_span=std::max(a.bounds[2]-a.bounds[0],a.bounds[3]-a.bounds[1]);
        float height_min=active>=0&&active<int(a.layers.size())?a.layers[active].anchor:location.y-3.0f;
        float height_max=height_min;
        for(size_t li=0;active>=0&&active<int(a.layers.size())&&li<a.layers.size();++li)if(int(li)==active||std::abs(a.layers[li].anchor-a.layers[active].anchor)<=6.0f){
            const auto& layer=a.layers[li];
            const float low=layer.has_vertex_heights?layer.min_y:layer.anchor;
            const float high=layer.has_vertex_heights?layer.max_y:layer.anchor;
            height_min=std::min(height_min,low);height_max=std::max(height_max,high);
        }
        auto heightTint=[&](float y,int alpha){const float t=elevation_shading?std::clamp((y-height_min)/std::max(.01f,height_max-height_min),0.0f,1.0f):.72f;const int shade=int(118+120*t);return IM_COL32(shade+4,shade+2,shade,alpha);};
        auto floorTriangle=[&](const Layer& layer,const Triangle& t,int alpha){
            const float fy=layer.has_vertex_heights?(t.y[0]+t.y[1]+t.y[2])/3:layer.anchor;
            if(!BbMapFeatures::Revealed(a.id,(t.v[0]+t.v[2]+t.v[4])/3,fy,(t.v[1]+t.v[3]+t.v[5])/3))return;
            for(int k=0;k<3;++k)if(!BbMapFeatures::Revealed(a.id,t.v[2*k],layer.has_vertex_heights?t.y[k]:layer.anchor,t.v[2*k+1]))return;
            const float minx=std::min({t.v[0],t.v[2],t.v[4]}),maxx=std::max({t.v[0],t.v[2],t.v[4]}),minz=std::min({t.v[1],t.v[3],t.v[5]}),maxz=std::max({t.v[1],t.v[3],t.v[5]});if(!visible(minx,minz,maxx,maxz))return;
            const ImVec2 screen_pts[3]={project(t.v[0],t.v[1]),project(t.v[2],t.v[3]),project(t.v[4],t.v[5])};
            const ImVec2 world_pts[3]={ImVec2(t.v[0],t.v[1]),ImVec2(t.v[2],t.v[3]),ImVec2(t.v[4],t.v[5])};
            const ImU32 colors[3]={heightTint(layer.has_vertex_heights?t.y[0]:layer.anchor,alpha),heightTint(layer.has_vertex_heights?t.y[1]:layer.anchor,alpha),heightTint(layer.has_vertex_heights?t.y[2]:layer.anchor,alpha)};
            if(BbMapArt::IsReady())BbMapArt::DrawFloorTriangle(draw,screen_pts,world_pts,colors,texture_span,texture_origin);
            else draw->AddTriangleFilled(screen_pts[0],screen_pts[1],screen_pts[2],colors[0]);
        };
        // Wall-band strokes exclude all projected floors. Interior fills instead
        // describe a closed gap on a displayed storey. All floors draw above them.
        if(!a.cut_cache.ready){std::vector<BbAtlasStyle::Triangle> floors;for(const auto& layer:a.layers){for(const auto& t:layer.triangles)floors.push_back({{{{t.v[0],t.v[1]},{t.v[2],t.v[3]},{t.v[4],t.v[5]}}}});for(const auto& r:layer.rects){floors.push_back({{{{r.x,r.z},{r.x+r.w,r.z},{r.x,r.z+r.h}}}});floors.push_back({{{{r.x+r.w,r.z},{r.x+r.w,r.z+r.h},{r.x,r.z+r.h}}}});}}a.cut_cache.Build(std::move(floors),a.layers.size());}
        if(!a.interior_cache.ready){
            std::vector<std::vector<BbAtlasInteriors::Ring>> rings;
            for(const auto& layer:a.layers){rings.emplace_back();for(const auto& outline:layer.outlines){BbAtlasInteriors::Ring ring;for(auto p:outline)ring.push_back({p.x,p.z});rings.back().push_back(std::move(ring));}}
            std::vector<BbAtlasStyle::FloorIndex> layer_floors(a.layers.size());
            for(size_t li=0;li<a.layers.size();++li){std::vector<BbAtlasStyle::Triangle> floors;for(const auto& t:a.layers[li].triangles)floors.push_back({{{{t.v[0],t.v[1]},{t.v[2],t.v[3]},{t.v[4],t.v[5]}}}});for(const auto& r:a.layers[li].rects){floors.push_back({{{{r.x,r.z},{r.x+r.w,r.z},{r.x,r.z+r.h}}}});floors.push_back({{{{r.x+r.w,r.z},{r.x+r.w,r.z+r.h},{r.x,r.z+r.h}}}});}layer_floors[li].Build(std::move(floors));}
            a.interior_cache.Build(rings,layer_floors);
        }
        const int interior_lod=BbAtlasStyle::CutCache::Level(zoom,scale);
        // Context interiors first, then the current storey's stronger material.
        // Every floor is painted afterward, so a void on another storey can
        // never hide the current floor or remove faded other-level context.
        for(int pass=0;pass<2;++pass)for(size_t li=0;li<a.interior_cache.layers.size();++li){
            if((int(li)==active)!=(pass==1))continue;
            for(const auto& t:a.interior_cache.layers[li]){
                const auto& p=t.p;if(!visible(std::min({p[0].x,p[1].x,p[2].x}),std::min({p[0].z,p[1].z,p[2].z}),std::max({p[0].x,p[1].x,p[2].x}),std::max({p[0].z,p[1].z,p[2].z})))continue;
                // A closed hole in this storey, not a globally blocked building.
                draw->AddTriangleFilled(project(p[0].x,p[0].z),project(p[1].x,p[1].z),project(p[2].x,p[2].z),pass==1?IM_COL32(53,48,39,255):IM_COL32(44,41,34,255));
            }
        }
        for(size_t li=0;li<a.interior_cache.layers.size();++li)for(const auto& line:a.interior_cache.Get(li,interior_lod)){
            if(!visible(std::min(line.a.x,line.b.x),std::min(line.a.z,line.b.z),std::max(line.a.x,line.b.x),std::max(line.a.z,line.b.z)))continue;
            scratch(project(line.a.x,line.a.z),project(line.b.x,line.b.z),IM_COL32(135,119,90,int(li)==active?28+line.wear%20:15+line.wear%13));
        }
        // Keep the whole area's other storeys as subdued context. A narrow
        // height window hid the streets below bridges and made orientation
        // difficult. Context draws above all enclosed interiors; active floor stays opaque.
        for(size_t li=0;li<a.layers.size();++li)if(int(li)!=active&&active>=0){
            const auto& layer=a.layers[li];
            render_y=layer.anchor;
            const bool nearby=std::abs(layer.anchor-a.layers[active].anchor)<=6.0f;
            const int alpha=nearby?38:27;
            for(const auto& t:layer.triangles)floorTriangle(layer,t,alpha);
            for(const auto& r:layer.rects)if(visible(r.x,r.z,r.x+r.w,r.z+r.h))draw->AddRectFilled(project(r.x,r.z+r.h),project(r.x+r.w,r.z),heightTint(layer.anchor,alpha));
            for(const auto& ring:layer.outlines)outline(ring,IM_COL32(213,203,177,nearby?62:49),.7f*scale);
        }
        if(active>=0&&active<int(a.layers.size())){
            render_y=a.layers[active].anchor;

            const int lod=BbAtlasStyle::CutCache::Level(zoom,scale);
            std::vector<BbAtlasStyle::Line> wall_support;if(!a.cut_cache.layers[active][lod].built)for(const auto& w:a.layers[active].walls)wall_support.push_back({{w.a.x,w.a.z},{w.b.x,w.b.z}});
            for(const auto& hatch:a.cut_cache.Get(active,lod,wall_support)){
                if(!visible(std::min(hatch.a.x,hatch.b.x),std::min(hatch.a.z,hatch.b.z),std::max(hatch.a.x,hatch.b.x),std::max(hatch.a.z,hatch.b.z)))continue;
                // Deterministic worn opacity, never random or frame dependent.
                const int alpha=23+int(hatch.wear%30);scratch(project(hatch.a.x,hatch.a.z),project(hatch.b.x,hatch.b.z),IM_COL32(166,160,143,alpha));
            }
        }
        if(active>=0&&active<int(a.layers.size())){
            const auto& layer=a.layers[active];for(const auto& t:layer.triangles)floorTriangle(layer,t,255);
            for(const auto& r:layer.rects)if(visible(r.x,r.z,r.x+r.w,r.z+r.h))draw->AddRectFilled(project(r.x,r.z+r.h),project(r.x+r.w,r.z),heightTint(layer.anchor,255));
            for(const auto& ring:layer.outlines)outline(ring,IM_COL32(204,193,163,220),.85f*scale);
            const float wall=std::clamp(zoom*.13f,2.5f*scale,5.0f*scale);for(const auto& w:layer.walls)if(visible(std::min(w.a.x,w.b.x),std::min(w.a.z,w.b.z),std::max(w.a.x,w.b.x),std::max(w.a.z,w.b.z)))draw->AddLine(project(w.a.x,w.a.z),project(w.b.x,w.b.z),IM_COL32(15,18,19,255),wall);
        }
        }
        auto on_world=[&](float x,float z){const auto p=BbWorld::places[place].In(x,z);return project(p.x,p.y);};
        const bool pictured=world_ready&&place>=0;
        if(pictured&&(picture>0||detail<1))for(const bool unlocked:{false,true})for(size_t i=0;i<BbWorld::places.size();++i) { // the places of the world map, as pictures
            const auto& w=BbWorld::places[i];if(w.seen!=unlocked)continue; // the blurred blots of the others lie beneath
            const float past=unlocked?0:w.margin;
            const float stands=detail<1?1.f:std::clamp(picture*2,0.f,1.f),shown=world+(stands-world)*w.front;if(shown<=0)continue;
            const float x0=w.left-past,x1=w.left+w.width+past,z1=w.top+past,z0=w.top-w.height-past;auto own_spot=[&](float x,float z){const auto p=w.Out(x,z);return on_world(p.x,p.y);};const ImVec2 corner[4]={own_spot(x0,z1),own_spot(x1,z1),own_spot(x1,z0),own_spot(x0,z0)};
            const auto [left,right]=std::minmax({corner[0].x,corner[1].x,corner[2].x,corner[3].x});const auto [top,bottom]=std::minmax({corner[0].y,corner[1].y,corner[2].y,corner[3].y});
            if(right<origin.x||left>origin.x+canvas_size.x||bottom<origin.y||top>origin.y+canvas_size.y)continue;
            if(unlocked)BbMapArt::DrawWorld(draw,corner,w.uv0,w.uv1,2/zoom,shown);else BbMapArt::DrawWorldShade(draw,corner,w.shade0,w.shade1,shown);
        }
        if(BbMapStatic::Enabled()&&BbMapStatic::Mode()!=1&&own>0&&(detail>=1||BbMapStatic::Shows(a.id)))BbMapStatic::Draw(draw,a.id,active,canvas_center,canvas_size,cx,cz,zoom,BbMapStatic::Mode()==2?.5f:own,elevation_shading,scale,map_turn);
        if(pictured&&world>0) { // names, and where the passages between separate places lead
            const float size=11.5f*scale*std::clamp(std::pow(zoom/(.42f*scale),.3f),1.f,1.3f);
            for(size_t i=0;i<BbWorld::places.size();++i){const auto& w=BbWorld::places[i];if(w.seen)BbWorld::Name(draw,font,size,on_world(w.label_at.x,w.label_at.y),int(i)==place?IM_COL32(255,247,224,255):IM_COL32(205,198,178,255),w.label,world,scale);}
            for(const auto& w:BbWorld::ways)if(BbWorld::places[w.from].seen&&BbWorld::places[w.to].seen) {
                const auto goal=on_world(w.goal.x,w.goal.y);BbWorld::Arrow(draw,on_world(w.start.x,w.start.y),goal,w.bend,w.text.empty()?7*scale:0,world,scale);
                if(w.text.empty())continue;
                const float small=size*.9f,to=font->CalcTextSizeA(small,FLT_MAX,0,"To: ").x,wide=to+font->CalcTextSizeA(small,FLT_MAX,0,w.text.c_str()).x;
                const ImVec2 text(w.side=='r'?goal.x+6*scale:w.side=='l'?goal.x-6*scale-wide:goal.x-wide*.5f,w.side=='b'?goal.y+4*scale:w.side=='a'?goal.y-4*scale-small:goal.y-small*.5f);
                const auto& c=BbWorld::places[w.to].colour;
                BbWorld::Text(draw,font,small,text,IM_COL32(238,234,222,255),"To: ",world,scale);BbWorld::Text(draw,font,small,ImVec2(text.x+to,text.y),IM_COL32(c[0],c[1],c[2],255),w.text.c_str(),world,scale);
            }
        }
        const float marker_height=active>=0?a.layers[active].span:6.0f;
        auto marker=[&](float x,float y,float z,const std::string& kind,const std::string& name){const auto p=project(x,z);if(p.x<origin.x-22*scale||p.y<origin.y-22*scale||p.x>origin.x+canvas_size.x+22*scale||p.y>origin.y+canvas_size.y+22*scale)return;if(illustrated?!BbMapStatic::PassageMarkerVisible(x,y,z):(active>=0&&std::abs(y-a.layers[active].anchor)>std::max(6.0f,marker_height*1.4f)))return;const int gate=kind=="gate"?BbMapFeatures::GateOpened(a.id,x,y,z):-1;const char* icon=kind=="lamp"?"lamp":kind=="ladder"?"ladder":kind=="gate"?(gate>0?"gate-open":gate==0?"gate-closed":"gate"):"talk";BbMapArt::DrawIcon(draw,icon,p,32.0f*scale,0,BbWorld::Fade(IM_COL32_WHITE,marks));if(marks>.5f)touch(p,18,18,kind=="gate"?std::string(gate>0?"Open gate":gate==0?"Closed gate":"Gate"):name,paper,-1);};
        for(size_t i=0;i<destinations.size();++i) {
            const auto& d=destinations[i];const bool here=d.area==a.id;if(!here&&!(pictured&&world>0))continue;
            // Lamps are destinations across all displayed storeys. Filtering by
            // the player's floor hid Tomb of Oedon below Central Yharnam.
            if(!d.discovered||!BbFilter::On(BbWorld::Boss(d)?"boss_lamps":"lamps"))continue;
            const int its=pictured?BbWorld::PlaceOf(d.area,d.x,d.z):-1;if(its>=0&&!BbWorld::places[its].seen)continue;const bool front=here&&its==place;
            const bool under=here&&illustrated&&!BbMapStatic::PassageMarkerVisible(d.x,d.y,d.z); // beneath another floor: only the world map shows it
            const float shown=!pictured?(under?0.f:1.f):picture<1?(!here||under?0.f:front?1.f:marks):world+(front&&!under?(1-world)*BbWorld::places[its].front:0.f);
            if(shown<=0)continue;
            const float big=35-6*pull;
            const auto spot=pictured?BbWorld::places[its].Out(d.x,d.z):ImVec2();const auto p=!pictured||(here&&picture<1)?project(d.x,d.z):on_world(spot.x,spot.y);if(p.x<origin.x||p.y<origin.y||p.x>origin.x+canvas_size.x||p.y>origin.y+canvas_size.y)continue;
            drawn_lamps.push_back({{"name",d.name},{"available",d.available},{"x",p.x},{"y",p.y}});
            const bool pointer_near=BbMapFeatures::TravelEnabled()&&std::hypot(pointer.x-p.x,pointer.y-p.y)<20*scale;
            if(!BbMapFeatures::TravelEnabled()&&shown>.5f){const size_t before=finds.size();touch(p,big*.6f,big*.6f,d.available?d.name:d.name+(d.occupied?"\nNo travel while a hunter waits here":"\nLocked or currently unavailable"),paper,-1);if(d.available&&finds.size()>before)finds.back().lamp=int(i);}
            if(d.available&&(selected_destination==int(i)||pointer_near))draw->AddCircle(p,20*scale,IM_COL32(233,206,143,220),32,1.5f*scale);
            BbMapArt::DrawIcon(draw,BbWorld::Boss(d)?"lamp-boss":"lamp-lit",p,big*scale,0,BbWorld::Fade(d.available?IM_COL32_WHITE:IM_COL32(100,100,100,125),shown));
            if((pointer_near || (confirm&&selected_destination==int(i)))&&!dialog_was_open&&(UsesControllerGlyphs()||hovered||confirm)) {
                if(UsesControllerGlyphs())ImGui::SetNextWindowPos(ImVec2(pointer.x+22*scale,pointer.y+18*scale));
                ImGui::SetTooltip("%s\n%s",d.name.c_str(),d.available?(BbMapFeatures::TravelEnabled()?"Select to travel":"Map fast travel is disabled in the launcher"):"Locked or currently unavailable");
                if(BbMapFeatures::TravelEnabled()&&d.available&&(confirm||(!UsesControllerGlyphs()&&ImGui::IsMouseReleased(ImGuiMouseButton_Left)&&!map_dragged))){selected_destination=int(i);travel_dialog=int(i);ImGui::OpenPopup("Travel to lamp");}
            }
        }
        if(marks>0)for(const auto& m:a.markers)if(m.kind!="npc"&&(m.kind=="gate"?BbFilter::On("gates"):m.kind=="ladder"?BbFilter::On("ladders"):true)&&BbMapFeatures::Revealed(a.id,m.x,m.y,m.z))marker(m.x,m.y,m.z,m.kind,m.name);
        if(marks>0)for(const auto& pickup:BbMapFeatures::Pickups(a.id)) {
            if(illustrated?!BbMapStatic::PassageMarkerVisible(pickup.x,pickup.y,pickup.z):(active>=0&&std::abs(pickup.y-a.layers[active].anchor)>std::max(3.f,a.layers[active].span)))continue;
            const auto p=project(pickup.x,pickup.z);if(p.x<origin.x||p.y<origin.y||p.x>origin.x+canvas_size.x||p.y>origin.y+canvas_size.y)continue;
            const auto* kind=BbFilter::Find(pickup.category);if(!kind)continue;
            draw->AddCircleFilled(p,5.4f*scale,BbWorld::Fade(IM_COL32(20,22,24,255),marks),14);BbFilter::Symbol(draw,p,3.5f*scale,BbWorld::Fade(kind->colour,marks),kind->shape);
            if(marks>.5f)touch(p,11,9,pickup.label,kind->colour,kind->shape);
        }
        if(marks>0)for(const auto& spot:BbMapFeatures::Spots(a.id)) {
            if(illustrated?!BbMapStatic::PassageMarkerVisible(spot.x,spot.y,spot.z):(active>=0&&std::abs(spot.y-a.layers[active].anchor)>std::max(3.f,a.layers[active].span)))continue;
            const auto p=project(spot.x,spot.z);if(p.x<origin.x||p.y<origin.y||p.x>origin.x+canvas_size.x||p.y>origin.y+canvas_size.y)continue;
            const auto* kind=BbFilter::Find(spot.kind);if(!kind)continue;
            if(kind->icon){BbMapArt::DrawIcon(draw,kind->icon,p,28*scale,0,BbWorld::Fade(IM_COL32_WHITE,marks));if(marks>.5f)touch(p,15,15,spot.label,paper,-1);continue;}
            const bool boss=spot.kind=="bosses";const float r=(boss?7.5f:4.2f)*scale,part=marks*(spot.done?.5f:1.f);
            draw->AddCircleFilled(p,r*1.5f,BbWorld::Fade(IM_COL32(20,22,24,255),part),20);BbFilter::Symbol(draw,p,r,BbWorld::Fade(kind->colour,part),kind->shape);
            if(marks>.5f)touch(p,boss?16:11,boss?14:9,spot.label,kind->colour,kind->shape);
        }
        const float hunter=current==selected&&!preview_active?1.f:pictured&&home>=0?world:0.f;
        if(hunter>0) {
            const bool own_ground=!pictured||(current==selected&&picture<1);const auto spot=own_ground?ImVec2():BbWorld::places[home].Out(location.x,location.z);const auto p=own_ground?project(location.x,location.z):on_world(spot.x,spot.y);
            const auto dir=FacingOnMap(location.yaw);const float angle=std::atan2(dir.x,-dir.y)+map_turn+(own_ground?0.f:BbWorld::places[home].turn-BbWorld::places[place].turn),big=scale*(1-.28f*pull);auto tone=[&](ImU32 c){return BbWorld::Fade(c,hunter);};
            draw->AddCircleFilled(p,18.5f*big,tone(IM_COL32(96,139,138,27)),32);draw->AddCircleFilled(p,16.0f*big,tone(IM_COL32(20,29,29,210)),32);draw->AddCircle(p,17.0f*big,tone(IM_COL32(125,160,155,120)),32,.8f*big);
            BbMapArt::DrawIcon(draw,"player",p,BbAtlasStyle::Layout::player_size*big,angle,tone(IM_COL32(178,206,200,230)));
        }
    }
    cursor_on=false;int travel_to=-1;
    if(!finds.empty()) {
        const Find best=*std::min_element(finds.begin(),finds.end(),[](const Find& l,const Find& r){return l.distance<r.distance;});
        if(best.lamp>=0&&BbTravel::Active()&&!(by_stick&&list_last))travel_to=best.lamp;
        card=best.text;card_at=best.at;card_color=best.color;card_shape=best.shape;
        // Pickups that lie on top of each other share the card.
        if(best.shape>=0)for(const auto& f:finds)if(f.shape>=0&&(f.at.x!=best.at.x||f.at.y!=best.at.y||f.text!=best.text)&&std::hypot(f.at.x-best.at.x,f.at.y-best.at.y)<5*scale)card+="\n"+f.text;
        draw->AddCircle(best.at,best.ring+.5f*scale,IM_COL32(20,22,24,200),32,3.6f*scale);draw->AddCircle(best.at,best.ring+.5f*scale,IM_COL32(244,226,176,255),32,1.7f*scale);
        if(by_stick) {
            cursor_on=true;
            if(!pointer_x.load()&&!pointer_y.load()&&!padx&&!pady){const float by=1-std::exp(-16*frame_time);cursor_u=std::clamp(cursor_u+(best.at.x-pointer.x)*by/canvas_size.x,0.f,1.f);cursor_v=std::clamp(cursor_v+(best.at.y-pointer.y)*by/canvas_size.y,0.f,1.f);} // let go, it settles there
        }
    }
    if(!dialog_was_open) {
        if(travel_to>=0&&(by_stick?confirm:hovered&&ImGui::IsMouseReleased(ImGuiMouseButton_Left)&&!map_dragged)){travel_dialog=travel_to;travel_message.clear();runtime_audio_menu_event(0);}
        else if(confirm)TickFilter();
    }
    if(by_stick&&!cursor_on&&(cursor_active||BbMapFeatures::TravelEnabled())) {
        for(const bool under:{true,false}) { // a dark rim, so that it shows on the light parts of the map
            const ImU32 color=under?IM_COL32(20,22,24,210):IM_COL32(244,238,220,255);const float width=(under?3.8f:1.6f)*scale,rim=under?1.f*scale:0;
            draw->AddCircle(pointer,7*scale,color,24,width);
            for(const auto& way:{ImVec2(1,0),ImVec2(-1,0),ImVec2(0,1),ImVec2(0,-1)}){const float a=10*scale-rim,b=16*scale+rim;draw->AddLine(ImVec2(pointer.x+way.x*a,pointer.y+way.y*a),ImVec2(pointer.x+way.x*b,pointer.y+way.y*b),color,width);}
        }
    }
    // Restore the same background texture at all four edges. Matching UVs
    // preserve the painting; nonoverlapping corner wedges avoid dark seams.
    BbMapArt::DrawBackgroundFade(draw,screen,ImVec2(screen.x+full.x,screen.y+full.y),origin,ImVec2(origin.x+canvas_size.x,origin.y+canvas_size.y),BbAtlasStyle::Layout::edge_fade*scale);
    draw->PopClipRect();
    for(float x:{230.f,1065.f}){
        draw->AddLine(at(x,123),at(x,643),IM_COL32(154,144,119,76),.65f*scale);
        draw->AddLine(at(x-2,145),at(x-2,621),IM_COL32(112,107,91,35),.5f*scale);
        ornament(x,123,3,IM_COL32(154,144,119,95));ornament(x,643,3,IM_COL32(154,144,119,95));
    }
    const float north=std::remainder(map_turn-(world_ready&&place>=0?BbWorld::places[place].turn:0.f),6.28318531f);
    BbMapArt::DrawIcon(draw,"compass",at(BbAtlasStyle::Layout::compass_x,BbAtlasStyle::Layout::compass_y),BbAtlasStyle::Layout::compass_size*scale,north,IM_COL32(174,166,143,170));
    if(facing_up||std::abs(north)>.002f){const auto middle=at(BbAtlasStyle::Layout::compass_x,BbAtlasStyle::Layout::compass_y);const float reach=44*scale,letter=17*scale;const auto n=font->CalcTextSizeA(letter,FLT_MAX,0,"N");draw->AddText(font,letter,ImVec2(middle.x+std::sin(north)*reach-n.x*.5f,middle.y-std::cos(north)*reach-n.y*.5f),paper,"N");}
    // Stack keys in the right artwork gutter, aligned to the material key.
    if(available&&!illustrated){
        constexpr float x=BbAtlasStyle::Layout::key_x;
        float bottom=BbAtlasStyle::Layout::key_y;
        const char* labels[]={"Floor","Other levels","Interior"};
        const ImU32 colors[]={IM_COL32(207,204,196,255),IM_COL32(70,70,63,255),IM_COL32(53,48,39,255)};
        draw->AddLine(at(x,bottom-8),at(x+BbAtlasStyle::Layout::key_w,bottom-8),rule,.6f*scale);
        for(int i=0;i<3;++i){const float row=bottom+i*18;draw->AddRectFilled(at(x,row+2),at(x+13,row+13),colors[i]);draw->AddRect(at(x,row+2),at(x+13,row+13),rule,0,0,.6f*scale);draw->AddText(font,13*scale,at(x+20,row-1),muted,labels[i]);}
        bottom-=20;
        if(elevation_shading){
            const float top=bottom-86;
            draw->AddRectFilledMultiColor(at(x,top),at(x+13,bottom),IM_COL32(225,220,202,195),IM_COL32(225,220,202,195),IM_COL32(52,55,51,195),IM_COL32(52,55,51,195));
            draw->AddRect(at(x,top),at(x+13,bottom),rule,0,0,.8f*scale);
            draw->AddText(font,13*scale,at(x+20,top-2),muted,"High");draw->AddText(font,13*scale,at(x+20,bottom-15),muted,"Low");bottom=top-24;
        }
        struct Key {const char* category;const char* label;ImU32 color;};
        const Key keys[]={{"healing","Blood vials",IM_COL32(230,81,76,255)},{"insight","Insight",IM_COL32(189,121,234,255)},
                          {"equipment","Equipment",IM_COL32(93,172,242,255)},{"echoes","Coldblood",IM_COL32(235,193,79,255)}};
        int count=0;for(const auto& k:keys)if(BbMapFeatures::ItemCategoryEnabled(k.category))++count;
        if(count){float row=bottom-18*count;draw->AddText(font,12*scale,at(x,row-20),muted,"Pickups");
            for(const auto& k:keys)if(BbMapFeatures::ItemCategoryEnabled(k.category)){const auto dot=at(x+6,row+7);draw->AddCircleFilled(dot,3*scale,k.color,12);draw->AddText(font,13*scale,at(x+20,row-1),paper,k.label);row+=18;}}
    }
    draw->AddLine(at(152,BbAtlasStyle::Layout::footer_rule),at(1116,BbAtlasStyle::Layout::footer_rule),rule,.8f*scale);ornament(157,659,3,rule);ornament(1111,659,3,rule);
    const bool controller=UsesControllerGlyphs(),cancel_cross=runtime_map_confirm_button()==0x2000u;
    if(travel_dialog>=0&&travel_dialog<int(destinations.size())) {
        // Use explicit draw-list text and hit boxes: the port's global overlay
        // font multiplier must not scale a second time at 1440p or 4K.
        const auto box=layout.TravelDialog();
        ImGui::SetNextWindowPos(ImVec2(box.x,box.y),ImGuiCond_Always);
        ImGui::SetNextWindowSize(ImVec2(box.w,box.h),ImGuiCond_Always);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding,ImVec2(0,0));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding,3*scale);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize,1*scale);
        ImGui::PushStyleColor(ImGuiCol_PopupBg,IM_COL32(27,29,27,250));
        ImGui::PushStyleColor(ImGuiCol_Border,IM_COL32(152,146,128,210));
        ImGui::PushStyleColor(ImGuiCol_ModalWindowDimBg,IM_COL32(0,0,0,110));
        ImGui::OpenPopup("Travel to lamp");
        if(ImGui::BeginPopupModal("Travel to lamp",nullptr,ImGuiWindowFlags_NoTitleBar|ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoResize|ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoScrollbar|ImGuiWindowFlags_NoScrollWithMouse)) {
            auto* dialog=ImGui::GetWindowDrawList();
            auto point=[&](float x,float y){return ImVec2(box.x+x*scale,box.y+y*scale);};
            dialog->AddText(font,19*scale,point(20,13),paper,"Travel to lamp");
            dialog->AddLine(point(20,43),point(330,43),rule,scale);
            const auto& d=destinations[travel_dialog];
            const char* why=d.occupied?"Not while a hunter waits at this lamp.":!d.available?"This lamp is unavailable right now.":BbTravel::Why(runtime_atlas_travel_blocked());
            const bool ready=!cancel_dialog&&!why&&BbTravel::Active();
            const std::string message="Travel to "+d.name+"?";
            dialog->AddText(font,std::min(17*scale,17*scale*310*scale/font->CalcTextSizeA(17*scale,FLT_MAX,0,message.c_str()).x),point(20,54),paper,message.c_str());
            dialog->AddText(font,13*scale,point(20,82),why?IM_COL32(240,170,110,255):muted,why?why:"You'll also wake up there if you die.");
            auto button=[&](const char* id,const char* text,float x,bool enabled){
                ImGui::SetCursorScreenPos(point(x,116));ImGui::BeginDisabled(!enabled);
                bool pressed=ImGui::InvisibleButton(id,ImVec2(146*scale,34*scale));
                const bool hover=ImGui::IsItemHovered();ImGui::EndDisabled();
                dialog->AddRectFilled(point(x,116),point(x+146,150),hover?IM_COL32(103,91,63,255):IM_COL32(63,60,46,255),2*scale);
                dialog->AddRect(point(x,116),point(x+146,150),enabled?rule:IM_COL32(80,80,75,150),2*scale,0,scale);
                const auto extent=font->CalcTextSizeA(16*scale,FLT_MAX,0,text);
                const bool yes=x<100,ps_pad=BbAtlasMenu::UsesPlayStationGlyphs();const char* key=!controller?(yes?"Enter":"Esc"):ps_pad?(yes!=cancel_cross?"Cross":"Circle"):(yes!=cancel_cross?"A":"B");
                const float key_w=controller&&!ps_pad?14*scale:font->CalcTextSizeA(9.5f*scale,FLT_MAX,0,key).x+8*scale,left=box.x+(x+73)*scale-(extent.x+key_w+7*scale)*.5f;
                BbTravel::Key(dialog,font,ImVec2(left,box.y+133*scale),scale,key,controller&&!ps_pad,!enabled?IM_COL32(110,110,104,255):yes?IM_COL32(150,196,116,255):IM_COL32(214,110,96,255));
                dialog->AddText(font,16*scale,ImVec2(left+key_w+7*scale,box.y+124*scale),enabled?paper:muted,text);
                return pressed;
            };
            if((button("travel-confirm","Travel",20,ready)||(confirm&&dialog_was_open))&&ready){
                if(runtime_atlas_travel_request(&d.native)){travel_monitor=true;travel_message.clear();travel_dialog=-1;ImGui::CloseCurrentPopup();Close();}
                else travel_message="You can't travel right now.";
            }
            if(button("travel-cancel","Cancel",184,true)||cancel_dialog){travel_dialog=-1;ImGui::CloseCurrentPopup();}
            ImGui::EndPopup();
        }
        ImGui::PopStyleColor(3);ImGui::PopStyleVar(3);
    }
    if(!travel_message.empty())draw->AddText(font,14*scale,at(175,634),paper,travel_message.c_str());
    if(!BbMapFeatures::Error().empty())draw->AddText(font,12*scale,at(175,614),muted,BbMapFeatures::Error().c_str());
    BbFilter::Beside(selected>=0?areas[selected].id:std::string());
    if((illustrated||world>0)&&IllustratedLegend(draw,font,layout,scale,controller,1-world)){Save();runtime_audio_menu_event(1);}
    if((illustrated||world>0)&&BbTravel::Switch(draw,font,layout,scale,BbTravel::InDream(location.valid!=0,location.block))&&!dialog_was_open)TickTravel();
    if(!card.empty()) { // what the cursor or the mouse is on
        std::vector<std::string> lines;
        for(size_t from=0;from<=card.size();){const size_t to=std::min(card.find('\n',from),card.size());std::string line=card.substr(from,to-from);if(card_shape>=0&&line.ends_with(" x1"))line.resize(line.size()-3);lines.push_back(std::move(line));from=to+1;}
        if(lines.size()>9){const auto more=lines.size()-8;lines.resize(8);lines.push_back("and "+std::to_string(more)+" more");}
        const float big=15*scale,small=12*scale,pad=9*scale,mark=card_shape>=0?17*scale:0;float w=0,h=0;
        auto size=[&](size_t i){return card_shape>=0||!i?big:small;};
        for(size_t i=0;i<lines.size();++i){w=std::max(w,font->CalcTextSizeA(size(i),FLT_MAX,0,lines[i].c_str()).x);h+=size(i)*1.28f;}
        const bool go=travel_to>=0&&!dialog_was_open,round=by_stick&&!BbAtlasMenu::UsesPlayStationGlyphs();const char* go_key=!by_stick?"Click":round?(cancel_cross?"B":"A"):cancel_cross?"Circle":"Cross";
        if(go){w=std::max(w,font->CalcTextSizeA(9.5f*scale,FLT_MAX,0,go_key).x+20*scale+font->CalcTextSizeA(12.5f*scale,FLT_MAX,0,"Travel").x);h+=19*scale;}
        w+=2*pad+mark;h+=2*pad-.2f*big;
        ImVec2 at0(card_at.x+22*scale,card_at.y+14*scale);
        if(at0.x+w>origin.x+canvas_size.x-4*scale)at0.x=card_at.x-22*scale-w;
        if(at0.y+h>origin.y+canvas_size.y-4*scale)at0.y=card_at.y-14*scale-h;
        at0.x=std::max(at0.x,origin.x+4*scale);at0.y=std::max(at0.y,origin.y+4*scale);
        draw->AddRectFilled(at0,ImVec2(at0.x+w,at0.y+h),IM_COL32(20,22,21,240),3*scale);draw->AddRect(at0,ImVec2(at0.x+w,at0.y+h),rule,3*scale,0,1.f*scale);
        if(card_shape>=0)IllustratedPickupSymbol(draw,ImVec2(at0.x+pad+5*scale,at0.y+pad+big*.5f),4.5f*scale,card_color,card_shape);
        float y=at0.y+pad;for(size_t i=0;i<lines.size();++i){draw->AddText(font,size(i),ImVec2(at0.x+pad+mark,y),size(i)==big?paper:muted,lines[i].c_str());y+=size(i)*1.28f;}
        if(go){const float key_w=BbTravel::Key(draw,font,ImVec2(at0.x+pad,y+9*scale),scale,go_key,round,IM_COL32(190,220,150,255));draw->AddText(font,12.5f*scale,ImVec2(at0.x+pad+key_w+6*scale,y+1.5f*scale),muted,"Travel");}
    }
    const bool ps=BbAtlasMenu::UsesPlayStationGlyphs();
    struct Control {const char* label;const char* key;const char* icon;int action;};
    std::vector<Control> controls;
    if(BbMapFeatures::TravelEnabled()){
        controls.push_back({"Lamps",controller?(ps?"L1/R1":"LB/RB"):"Q/E",nullptr,1});
    }
    if(controller)controls.push_back({"Cursor","LS",nullptr,0});
    controls.push_back({"Pan",controller?"RS":"Drag",nullptr,0});
    controls.push_back({"Zoom",controller?(ps?"L2/R2":"LT/RT"):"-/+",nullptr,2});
    controls.push_back({facing_up?"North up":"Facing up",controller?(ps?"Square":"X"):"R",controller&&!ps?"X":nullptr,6});
    controls.push_back({"Recenter",controller?(ps?"Triangle":"Y"):"Home",controller&&!ps?"Y":nullptr,3});
    if(BbMapFeatures::TravelEnabled())controls.push_back({"Travel",controller?(ps?(cancel_cross?"Circle":"Cross"):(cancel_cross?"B":"A")):"Click",nullptr,4});
    controls.push_back({"Back",controller?(ps?(cancel_cross?"Cross":"Circle"):(cancel_cross?"A":"B")):"Esc",controller&&!ps&&!cancel_cross?"B":nullptr,5});
    for(size_t i=0;i<controls.size();++i){
        const auto& c=controls[i];const auto box=layout.FooterSlot(int(i),int(controls.size()));
        const float label_font=16*scale,key_font=12*scale;
        const auto text=font->CalcTextSizeA(label_font,FLT_MAX,0,c.label),key=font->CalcTextSizeA(key_font,FLT_MAX,0,c.key);
        const float glyph=c.icon?24*scale:key.x+10*scale;
        const float px=box.x+(box.w-glyph-6*scale-text.x)*.5f;
        if(i)draw->AddLine(ImVec2(box.x,box.y+5*scale),ImVec2(box.x,box.y+28*scale),rule,.7f*scale);
        ImGui::SetCursorScreenPos(ImVec2(box.x+3*scale,box.y));ImGui::PushID(int(i));
        if(ImGui::InvisibleButton("footer",ImVec2(box.w-6*scale,box.h))&&!dialog_was_open){
            if(c.action==1)cycle_request=ImGui::GetIO().MousePos.x>box.x+box.w*.5f?1:-1;
            if(c.action==2){zoom_push.fetch_add(ImGui::GetIO().MousePos.x>box.x+box.w*.5f?.2231f:-.2231f);zoom_at_pointer=false;}
            if(c.action==3)Recenter();
            if(c.action==6)ToggleFacing();
            if(c.action==4&&selected_destination>=0&&destinations[selected_destination].available)travel_dialog=selected_destination;
            if(c.action==5)Close();
        }
        if(ImGui::IsItemHovered()){
            draw->AddLine(ImVec2(box.x+8*scale,box.y+box.h),ImVec2(box.x+box.w-8*scale,box.y+box.h),rule,.8f*scale);
            if(c.action==0)ImGui::SetTooltip("%s",c.label==std::string("Cursor")?"Move the left stick to see what something is.":controller?"Move the right stick to pan.":"Drag the map to pan.");
        }
        ImGui::PopID();
        if(c.icon)BbMapArt::DrawIcon(draw,c.icon,ImVec2(px+12*scale,box.y+17*scale),24*scale);
        else{draw->AddRect(ImVec2(px,box.y+5*scale),ImVec2(px+glyph,box.y+28*scale),rule,2*scale,0,.7f*scale);draw->AddText(font,key_font,ImVec2(px+5*scale,box.y+9*scale),muted,c.key);}
        draw->AddText(font,label_font,ImVec2(px+glyph+6*scale,box.y+6*scale),paper,c.label);
    }
    if(const char* qa=std::getenv("BB_ATLAS_QA");qa&&std::string(qa)=="1"){
        const auto dialog=layout.TravelDialog();Json footer=Json::array();
        for(const auto& c:controls)footer.push_back(c.label);
        qa_layout={{"scale",scale},{"width",full.x},{"height",full.y},{"footer",footer},
            {"lamps",drawn_lamps},{"dialog",{dialog.x,dialog.y,dialog.w,dialog.h}},
            {"dialog_visible",dialog_was_open},{"dialog_body_font",17*scale},{"legend_x",layout.At(BbAtlasStyle::Layout::key_x,0).x}};
    }
    ImGui::End();
}
}
