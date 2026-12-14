#pragma once
#include "model_runtime.h"

// The HD shotgun atlases have a cool neutral body and separate warm wood
// islands. Keep one draw. Derive the black finish before downsampling, so
// software lighting and the GPU use exactly the same diffuse texture.
namespace blacksteel {
inline bool accepts(const std::string& id,const re3model::Mesh& mesh) {
    if(mesh.materials.size()!=1||mesh.inverseBind.size()!=1)return false;
    if(id=="pickup-04-benelli")
        return mesh.vertices.size()==4545&&mesh.indices.size()==14922&&mesh.materials[0].albedoPath=="textures/albedo.png";
    return (id=="benelli"||id=="carlos-benelli"||id=="nikolai-benelli"||id=="mikhail-benelli")&&
        mesh.vertices.size()==5809&&mesh.indices.size()==21000&&mesh.materials[0].albedoPath=="albedo.png";
}
inline void colour(void* pixels,unsigned width,unsigned height,int pitch) {
    if(!pixels||pitch<=0||unsigned(pitch)/4<width)return;
    for(unsigned y=0;y<height;++y){
        auto* p=static_cast<uint8_t*>(pixels)+size_t(y)*pitch;
        for(unsigned x=0;x<width;++x,p+=4){
            const int b=p[0],g=p[1],r=p[2];
            // Colour ratio, rather than absolute intensity, also protects
            // the dark grain in the existing varnished wood.
            if(!p[3] || r-b>(std::max)(3,r/7) || b-r>(std::max)(8,b/4))continue;
            const int value=(54*r+183*g+19*b+128)>>8;
            // Preserve authored engraving, brushed highlights and edge wear.
            // Lower mid-tones, allow genuinely bright worn edges to read.
            const int edge=(std::max)(0,value-122);
            const int black=(value*75+edge*edge*2+128)>>8;
            p[0]=uint8_t((std::min)(255,(black*115+50)/100));
            p[1]=uint8_t(black);
            p[2]=uint8_t((black*91+50)/100);
        }
    }
}
inline bool apply(re3model::Mesh& mesh) {
    static constexpr float dark[re3model::kMetalParams]={
        .88f,.82f,72.f,.23f,  .48f,.56f,.69f,.61f,
        .034f,.035f,.041f,.28f,  1.f,.96f,.17f,.45f};
    if(!re3model::ApplyMetal(mesh,dark,{}))return false;
    mesh.materials[0].flags|=re3model::BlackSteel;
    return true;
}
}