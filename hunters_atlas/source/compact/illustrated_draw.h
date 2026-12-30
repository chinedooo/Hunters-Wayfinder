// SPDX-License-Identifier: GPL-2.0-or-later
// Changed 2026-12-28 for Hunter's Atlas for Lantern Engine (coloured levels). See build/CHANGES.txt.
// Precompiled mesh decoding only. Floors, levels, edges and shadows are all made offline.
struct IllustratedArea {
 struct Part {int level;Mesh mesh;};                  // floors of one level that belong together, with the ramps that lead there
 struct Floor {int16_t x,z,y;uint8_t low,high;};      // one square metre of one floor: metres, metres, decimetres, and the parts it belongs to (two on a ramp)
 Mesh ground;Buffers buffers;std::vector<Part> parts;std::vector<std::array<int,3>> levels;std::vector<Floor> floors;int focus=-1;
};
std::shared_ptr<IllustratedArea> ReadIllustrated(Area& a){
 if(!a.manifest.at("files").contains("navigation.a3z"))return {};
 auto j=Blob(a,"navigation.a3z");
 if(j.at("schema")!=2)throw std::runtime_error("illustrated navigation schema");
 auto n=std::make_shared<IllustratedArea>();n->ground=ParseMesh(j["ground"],n->buffers);n->levels=j.at("levels").get<std::vector<std::array<int,3>>>();
 if(n->levels.empty()||n->levels.size()>9)throw std::runtime_error("illustrated levels");
 for(auto& p:j["parts"]){IllustratedArea::Part part{p.at("level"),ParseMesh(p["mesh"],n->buffers)};if(part.level<0||part.level>=int(n->levels.size()))throw std::runtime_error("illustrated part");n->parts.push_back(std::move(part));}
 const auto& f=j.at("floors").get_binary();static_assert(sizeof(IllustratedArea::Floor)==8);if(f.size()%8)throw std::runtime_error("illustrated floors");
 n->floors.resize(f.size()/8);if(!f.empty())std::memcpy(n->floors.data(),f.data(),f.size());
 for(size_t i=0;i<n->floors.size();++i){const auto& q=n->floors[i];if(q.low>=n->parts.size()||q.high>=n->parts.size()||(i&&std::pair(q.x,q.z)<std::pair(n->floors[i-1].x,n->floors[i-1].z)))throw std::runtime_error("illustrated floor order");}
 return n;
}
float illustratedPlayerY=0;
std::pair<const IllustratedArea::Floor*,const IllustratedArea::Floor*> FloorsAt(const IllustratedArea& n,int x,int z){
 const auto before=[](const IllustratedArea::Floor& f,std::pair<int,int> at){return std::pair<int,int>(f.x,f.z)<at;};
 const auto* first=n.floors.data(),*last=first+n.floors.size();return {std::lower_bound(first,last,std::pair(x,z),before),std::lower_bound(first,last,std::pair(x,z+1),before)};
}
// The floor nearest in height to a point, no more than "reach" metres above or below it.
const IllustratedArea::Floor* FloorNear(const IllustratedArea& n,float x,float y,float z,float reach){
 if(!(std::abs(x)<30000&&std::abs(z)<30000&&std::abs(y)<3000))return nullptr;
 const int cx=int(std::floor(x)),cz=int(std::floor(z));const IllustratedArea::Floor* best=nullptr;
 for(int dx=-1;dx<=1;++dx)for(int dz=-1;dz<=1;++dz){auto [f,end]=FloorsAt(n,cx+dx,cz+dz);for(;f!=end;++f){const float d=std::abs(y-f->y*.1f)+(dx||dz?.2f:0.f);if(d<reach){reach=d;best=f;}}}
 return best;
}
// Auto shows the floors the hunter stands on above the rest. On a ramp the part he came from stays in front until he has left the ramp.
void FollowLevel(){
 if(!area||!area->illustrated)return;auto& n=*area->illustrated;const auto* f=FloorNear(n,last_x,illustratedPlayerY,last_z,1.7f);
 if(f&&n.focus!=f->low&&n.focus!=f->high)n.focus=f->low;
}
