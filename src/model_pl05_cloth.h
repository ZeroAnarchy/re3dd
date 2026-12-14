#pragma once
// Optional PL05 panel. All positions, joint indices and artwork come from the mesh.
// Only the panel listed in the matching file can change its hip/thigh weight mix.
// No spring or frame history: animation jumps, saves, pauses and camera cuts agree.
#include "model_shoulder_corrective.h"
namespace pl05cloth {
struct Record { std::uint32_t vertex; float x, shift; unsigned thigh; };
struct Header { char magic[8]; std::uint32_t vertexCount,count; unsigned char hash[32]; };
static_assert(sizeof(Header)==48,"PL05 panel layout");
inline float Saturate(float f){return (std::min)(1.f,(std::max)(0.f,f));}
inline float Smooth(float x,float a,float b){const float r=Saturate((x-a)/(b-a));return r*r*(3.f-2.f*r);}
struct Panel {
    std::vector<Record> points;
    bool Load(const std::string& dir,const re3model::Mesh& mesh){
        using namespace re3shoulder::detail;
        std::vector<std::uint8_t> indices,source;
        if(mesh.inverseBind.size()!=15 || !ReadFile(dir+"skirt.r3cloth",48,48+4000000u,indices))return false;
        Header h{};std::memcpy(&h,indices.data(),sizeof(h));
        if(std::memcmp(h.magic,"R3HEM01",8)||h.vertexCount!=mesh.vertices.size()||h.count==0||
           h.count>h.vertexCount || indices.size()!=sizeof(h)+h.count*4u)return false;
        unsigned char hash[32]{};
        if(!ReadFile(dir+"model.r3mesh",64,256*1024*1024,source)||!Sha256(source,hash)||std::memcmp(h.hash,hash,32))return false;
        std::vector<Record> data;data.reserve(h.count);
        for(unsigned i=0;i<h.count;++i){
            std::uint32_t k=0;std::memcpy(&k,indices.data()+sizeof(h)+4*i,4);
            if(k>=h.vertexCount || (i&&k<=data.back().vertex))return false;
            const auto& v=mesh.vertices[k];
            if(v.bone[0]!=8||v.bone[1]!=9||v.bone[2]!=12||v.weight[3])return false;
            const auto& p=v.position;
            const float x=(.4f-p.z)/1594.f,y=(3.f-p.x)/1594.f,z=(335.35f-p.y)/1594.f;
            if(std::abs(x)>.205f || std::abs(y)>.18f || z<-.103f || z>.146f)return false;
            const float edge=1.f-2.f*Smooth(y,-.074f,.093f);
            const unsigned thigh=unsigned(.990f*Smooth(z,.144f,-.046f)*65535.f+.5f);
            data.push_back({k,x,(.069f+.011f*edge)*edge,thigh});
        }
        points.swap(data);return true;
    }
    float Apply(re3model::Mesh& mesh,const std::vector<re3model::Matrix3x4>& bones) const {
        if(points.empty()||bones.size()<15)return 0.f;
        // Resolve the signed knee separation in the pelvis frame. Translate neither leg.
        auto origin=[&](int n){const auto& a=bones[n];return re3model::Vec3{a.m[3],a.m[7],a.m[11]};};
        const auto& b=bones[8];
        const re3model::Vec3 axis=re3model::Normalize({b.m[0],b.m[4],b.m[8]});
        const auto diff=(origin(10)-origin(9))-(origin(13)-origin(12));
        const float s=re3model::Dot(axis,diff)/(652.f*.66f);
        if(!std::isfinite(s))return 0.f;
        const float swing=(std::max)(-1.f,(std::min)(1.f,s));
        const float width=.151f-.032f*std::abs(swing);
        for(const auto& a:points){
            auto& v=mesh.vertices[a.vertex];
            // Keep a unit of influence on both thighs for conservative GPU draw bounds even on the first frame.
            const unsigned sum=(std::max)(2u,a.thigh);
            const unsigned left=1u+unsigned(float(sum-2u)*Smooth(a.x+swing*a.shift,-width,width)+.5f);
            v.weight[0]=std::uint16_t(65535u-sum);v.weight[1]=std::uint16_t(left);v.weight[2]=std::uint16_t(sum-left);
        }
        return swing;
    }
    template<class B,class V>void Upload(const re3model::Mesh& mesh,const B& stream,V& dest) const {
        for(const auto& a:points){
            const auto slot=stream.dynamicOf[a.vertex];if(slot>=dest.size())continue;
            const auto& src=mesh.vertices[a.vertex];auto& v=dest[slot];
            unsigned ref=src.weight[1]>src.weight[0]?1:0;if(src.weight[2]>src.weight[ref])ref=2;
            for(unsigned j=0;j<3;j++){
                const unsigned k=j==0?ref:j==ref?0:j;
                v.bone[j]=std::uint8_t(src.bone[k]);v.weight[j]=float(src.weight[k])/65535.f;
            }
            v.weight[3]=0.f;v.bone[3]=0;
        }
    }
};
}
