#include "MeshLod.hpp"
#include <iostream>
#include <cstdlib>
using namespace art::qhwi_adapter;
int main(){
    auto check=[](bool ok,const char* name){if(!ok){std::cerr<<name<<" failed\n";std::exit(1);}};
    std::vector<float> v;std::vector<unsigned> indices;
    constexpr unsigned n=24;
    for(unsigned y=0;y<=n;++y)for(unsigned x=0;x<=n;++x){float a=float(x)/n,b=float(y)/n;
        const float vertex[12]={a,.02f*std::sin(a*6)*std::sin(b*6),b,0,1,0,1,1,1,1,a,b};v.insert(v.end(),vertex,vertex+12);}
    for(unsigned y=0;y<n;++y)for(unsigned x=0;x<n;++x){unsigned a=y*(n+1)+x;const unsigned face[]={a,a+1,a+n+1,a+1,a+n+2,a+n+1};indices.insert(indices.end(),face,face+6);}
    PbrDraw draw;draw.index_count=unsigned(indices.size());std::array<PbrDraw,3> draws{draw,draw,draw};draws[2].material[7]=1;
    std::vector<unsigned> combined;auto lods=BuildMeshLods(v,12,indices,draws,combined,true);
    check(lods[0].levels[2].count<indices.size()/2,"real triangle simplification");
    check(lods[0].levels[1].first==lods[1].levels[1].first,"shared primitive LOD reuse");
    check(lods[2].levels[2].count==indices.size(),"alpha silhouette unchanged");
    for(auto index:combined)check(index<v.size()/12,"valid original vertex references");
    check(std::equal(indices.begin(),indices.end(),combined.begin()),"original geometry preserved for rays and shadows");
    check(ChooseMeshLod(lods[0],1,-1,1080,1)==0,"near-plane full detail");
    check(ChooseMeshLod(lods[0],1,100,1080,1)==2,"distant error-bounded LOD");
    auto off=BuildMeshLods(v,12,indices,draws,combined,false);
    check(combined==indices&&off[0].levels[2].count==indices.size(),"LOD disabled reference");
    std::cout<<"Mesh LOD geometry, attributes, sharing, alpha and projection checks passed\n";
}
