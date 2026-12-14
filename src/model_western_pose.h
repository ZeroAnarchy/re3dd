#pragma once
#include "model_hand_ik.h"

// Cosmetic cage on the pre-existing HD prop. The pose no longer applies a
// shape key to Jill. All adjustments are made on load before GPU upload.
namespace westernpose {
using namespace re3model;
inline float ease(float x){x=re3grip::Clamp01(x);return x*x*(3.f-2.f*x);}
inline Vec3 cage(Vec3 v){
    if(v.y>=243.f)return v;
    // Use smooth, overlapping falloffs in object space. Preserve the long
    // outline and the rounded end. Only narrow the area under the palm.
    const float rear=ease((175.f-v.y)/129.f);
    const float blend=ease((195.f-v.y)/87.f);
    const float waist=ease((204.f-v.y)/63.f)*ease((v.y-44.f)/66.f);
    const float crown=ease((v.y-108.f)/65.f)*ease((v.x-28.f)/31.f)*ease((227.f-v.y)/51.f);
    const float x=v.x-36.f*rear-.09f*(v.x-12.f)*blend+3.f*crown;
    const float y=v.y+10.f*blend;
    // Keep the symmetry plane fixed over the full length, including the
    // outline beneath the hand. Width changes equally on both sides.
    constexpr float centre=27.2f;
    const float width=1.f-.42f*waist-.13f*rear;
    return {x,y,centre+(v.z-centre)*width};
}
// Only used for the body skin. Rotate about the wrist as a single rigid
// group, keeping the animated prop parent and all finger geometry intact.
inline void PoseWrist(Matrix3x4& hand,int slot){
    if(slot<0||slot>=8)return;
    static constexpr Vec3 pose[]={
        {-5.18f,-7.66f,0.69f},
        {-13.00f,-0.68f,3.29f},
        {-9.81f,-3.32f,7.18f},
        {-9.60f,0.26f,2.07f},
        {-11.90f,2.80f,1.35f},
        {-8.93f,-3.07f,2.16f},
        {-10.33f,-1.57f,3.04f},
        {-11.23f,0.01f,1.72f}
    };
    float r[9];
    re3handik::AxisAngle(pose[slot],r);
    Matrix3x4 rotation{};
    for(unsigned i=0;i<3;++i)for(unsigned j=0;j<3;++j)
        rotation.m[4*i+j]=r[3*i+j];
    hand=Multiply(hand,rotation);
}
inline bool fit(Mesh& m){
    if(m.vertices.size()!=5229||m.indices.size()!=18000||m.inverseBind.size()!=1)return false;
    // Only the original 3DD mesh, never a third-party replacement or a body.
    uint32_t tag=2166136261u;
    for(const auto& v:m.vertices){
        auto* p=reinterpret_cast<const unsigned char*>(&v.position);
        for(unsigned i=0;i<12;i++)tag=(tag^p[i])*16777619u;
    }
    if(tag!=0x388b9ceau)return false;
    constexpr float unit=1.594f;
    const Vec3 pivot{-17.75f,79.f,7.6f};
    for(auto& v:m.vertices){
        const auto p=v.position*(1.f/unit)+pivot;
        if(p.y>=243.f)continue;
        Matrix3x4 j{},normal;
        for(unsigned k=0;k<3;++k){
            const Vec3 e{k==0?.5f:0.f,k==1?.5f:0.f,k==2?.5f:0.f};
            const auto col=cage(p+e)-cage(p-e);
            j.m[k]=col.x;j.m[4+k]=col.y;j.m[8+k]=col.z;
        }
        if(NormalMatrix(j,normal))v.normal=Normalize(TransformVector(normal,v.normal));
        v.position=(cage(p)-pivot)*unit;
    }
    return true;
}
}