#pragma once
#include "model_gpu.h"

// Upper cervical articulation for the seven new meshes, in mesh bind coordinates.
// Only the visual 15-bone pose is modified. Old packs have no matching profile.
namespace re3neck {
using namespace re3model;
struct Settings {
    char magic[8];
    unsigned char mesh[32];
    Vec3 bind;
    float lift,soft,limit;
};
static_assert(sizeof(Settings)==64,"R3NECK1 layout");
struct Joint {
    Settings cfg{};
    bool ready=false;
    bool Load(const std::string& dir,const Mesh& mesh,const re3shoulder::ShoulderCorrective& correction){
        ready=false;
        std::vector<uint8_t> bytes;
        if(mesh.inverseBind.size()!=15||!correction.Matches(mesh)||
           !re3shoulder::detail::ReadFile(dir+"neck.r3pivot",sizeof(cfg),sizeof(cfg),bytes))return false;
        std::memcpy(&cfg,bytes.data(),sizeof(cfg));
        if(std::memcmp(cfg.magic,"R3NECK1",8)||!correction.SameMesh(cfg.mesh)||
           !Finite(cfg.bind)||std::abs(cfg.bind.z)>12||std::abs(cfg.bind.x)>120||cfg.bind.y < -900||cfg.bind.y > -700||
           !(cfg.soft>=8 && cfg.soft<cfg.limit&&cfg.limit<=60&&cfg.lift>=0&&cfg.lift<=6))return false;
        ready=true;return true;
    }
    bool Apply(const Mesh& mesh,const re3shoulder::ShoulderCorrective& correction,std::vector<Matrix3x4>& pose) const{
        if(!ready||pose.size()!=15||!correction.Matches(mesh))return false;
        const Matrix3x4 trunk=Multiply(pose[0],mesh.inverseBind[0]);
        Matrix3x4 h=pose[1];
        if(!Finite(trunk)||!Finite(h))return false;
        constexpr float rad=.01745329252f;
        if(cfg.lift>0){
            re3shoulder::Factors factors;
            if(!correction.Evaluate(mesh,pose,factors))return false;
            const float a=-rad*cfg.lift*(std::min)(factors.raised[0],factors.raised[1]);
            const float c=std::cos(a),s=std::sin(a);
            h=Multiply(h,Matrix3x4{{c,-s,0,0,s,c,0,0,0,0,1,0}});
        }
        // Retain the native twist. Ease only the extreme swing, to keep the
        // lower jaw from collapsing the front of the neck on a full look-down.
        const auto skin=Multiply(h,mesh.inverseBind[1]);
        const Vec3 a=Normalize({skin.m[1],skin.m[5],skin.m[9]});
        const Vec3 b=Normalize({trunk.m[1],trunk.m[5],trunk.m[9]});
        const float d=Dot(a,b);
        if(d<std::cos(cfg.soft*rad)&&d>-.9999f){
            const float u=std::acos(d)-cfg.soft*rad,k=(cfg.limit-cfg.soft)*rad;
            const float angle=u-k*std::tanh(u/k);
            const float co=std::cos(angle),si=std::sin(angle);
            const Vec3 n=Normalize(Cross(a,b));
            for(unsigned j=0;j<3;++j){
                const Vec3 v{h.m[j],h.m[j+4],h.m[j+8]};
                const auto q=v*co+Cross(n,v)*si+n*(Dot(v,n)*(1-co));
                h.m[j]=q.x;h.m[j+4]=q.y;h.m[j+8]=q.z;
            }
        }
        const auto p=TransformPoint(trunk,cfg.bind)-TransformVector(h,TransformPoint(mesh.inverseBind[1],cfg.bind));
        if(!Finite(p))return false;
        h.m[3]=p.x;h.m[7]=p.y;h.m[11]=p.z;
        pose[1]=h;return true;
    }
};
}
