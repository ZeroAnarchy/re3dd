#pragma once
#include "model_hand_ik.h"
#include "model_pl05_palm.h"
#include "model_western_pose.h"
#include "model_motion_smoothing.h"

// Cosmetic transforms of Jill's existing HD meshes only. All measurements are
// in the right wrist frame (X up, Y forward, Z left), 1.594 game units per mm.
// Both standard heads share a hand mesh. Indices here are game costume slots,
// not the historic INI codes. Use the resolved slot after any F5 override.
namespace jillpose {
using namespace re3model;
using re3grip::Origin;
using re3grip::Length;
constexpr float U=1.594f;
struct Display {
    Vec3 shift{};
    float size=1.f;
    Matrix3x4 Parent(Matrix3x4 m)const{
        const Vec3 p=TransformPoint(m,shift);
        if(size!=1.f)for(int i=0;i<12;i++)if(i%4!=3)m.m[i]*=size;
        m.m[3]=p.x;m.m[7]=p.y;m.m[11]=p.z;
        return m;
    }
};
inline Display Placement(int s,const std::string& key) {
    if(s<0||s>7)return {};
    // Bases calibrated in the skinned palm opening. The animated submesh, if
    // any, inherits this whole transform from its parent exactly once.
    struct Row {const char* id; float scale; Vec3 slot[8];};
    static constexpr Row poses[]={
        //             Standard       1           2           3           4           5           6           7
        {"sigpro",1, {{ 2,  4, 2},{25, 25, 7},{30, 25, 5},{22, 23, 3},{16, 21, 2},{26, 26, 5},{24, 25, 5},{22, 23, 3}}},
        {"m92f",1,   {{ 4,  3, 2},{33, 24, 7},{35, 25, 6},{29, 23, 3},{19, 21, 2},{32, 26, 5},{31, 25, 5},{29, 23, 3}}},
        {"glock18c",1,{{3,  4, 2},{26, 25, 7},{30, 25, 5},{22, 23, 3},{17, 21, 2},{26, 26, 5},{25, 25, 5},{22, 23, 3}}},
        {"m37",1,    {{-13.54f,-36.28f,7.74f},{-23.71f,-17.44f,-2.72f},{-27.27f,-24.02f,0.78f},{-22.25f,-17.98f,-4.06f},{-26.67f,-19.82f,-10.37f},{-23.49f,-23.92f,1.37f},{-23.56f,-17.73f,-1.20f},{-26.10f,-20.45f,-6.88f}}},
        {"rocket",1, {{ 6, 15, 9},{26, 14,11},{28, 13,10},{24, 13, 7},{23, 15, 6},{25, 14, 9},{26, 15, 9},{24, 13, 7}}},
        {"benelli",1,{{ 6, 17, 6},{23, 18, 5},{24, 17, 5},{20, 16, 1},{21, 22, 2},{23, 18, 4},{23, 18, 4},{21, 16, 1}}},
        {"magnum",1, {{ 6, 17, 7},{25, 23, 9},{26, 22, 8},{21, 22, 5},{20, 23, 4},{24, 24, 7},{24, 23, 8},{22, 22, 5}}},
        {"eagle",.93f,{{4, 10, 7},{20,  9, 9},{22,  8, 9},{19,  7, 6},{19,  9, 5},{21, 10, 8},{20,  9, 8},{19,  7, 6}}},
        {"m4a1",1,   {{ 0,  6, 0},{12,  5, 2},{14,  5, 1},{10,  4,-1},{10,  7, 0},{12,  6, 1},{11,  6, 1},{10,  4,-1}}},
        {"hkp",1,    {{ 3,  6,-4},{22, 10,-4},{22,  8,-4},{21, 11,-7},{19, 10,-8},{22, 11,-5},{22, 10,-5},{21, 10,-7}}},
        {"minethrower",1,{{2,0,-9},{24,0,-10},{26,0,-10},{21,1,-12},{21,2,-14},{23,0,-11},{24,0,-11},{21,1,-12}}},
        {"gatling",1,{{-20,-20,1},{-3,-20,2},{-2,-22,2},{-6,-21,0},{-5,-20,0},{-4,-20,1},{-4,-20,1},{-6,-21,0}}},
        {"knife-hd",1,{{0, 0,0},{26, 6,9},{26, 4,9},{24, 6,8},{21, 6,6},{25, 6,8},{25, 6,9},{25, 5,8}}},
    };
    for(const auto& row:poses)if(key==row.id)return {row.slot[s]*U,row.scale};
    return {};
}
inline float nearPose(Vec3 d,float full,float zero){
    const float x=re3grip::Clamp01((zero-Length(d))/(zero-full));
    return x*x*(3.f-2.f*x);
}
inline void Apply(std::vector<Matrix3x4>& b,int s,const std::string& key,const Display& draw,bool aiming,bool alternate=false){
    if(s<0||s>7||b.size()!=15)return;
    Matrix3x4 inv;
    if(!InverseAffine(b[4],inv))return;
    const Matrix3x4 rel=Multiply(inv,b[7]);
    const Vec3 w=Origin(rel)*(1.f/U);
    // Left palm centres of the eight meshes. No assumption of identical thumb
    // placement or mirrored wrist bones. Leave independent gestures untouched.
    static constexpr Vec3 centres[]={{6,103,-26},{26,97,-27},{30,94,-24},{22,97,-24},
                                    {22,98,-22},{23,97,-25},{25,96,-25},{22,97,-24}};
    Vec3 palm=centres[s];
    const Vec3 offset=draw.shift*(1.f/U);
    Vec3 point{},angle{};
    float f=0,align=0;
    if(key=="m37" && aiming){
        // The legacy IK row has already applied its translation. Only the
        // three attached poses use this target. Don't lock onto the spin.
        f=(std::max)({nearPose(w-Vec3{43,191,-15},8,150),nearPose(w-Vec3{37,229,51},8,150),nearPose(w-Vec3{18,177,21},8,150)});
        f*=re3grip::Clamp01((rel.m[2]-.26f)/.49f);
        // Contact from BELOW, with the dorsal surface up. Local +Z is
        // the back of hand 7; the palm normal points toward the floor.
        palm.z=19.f;
        struct Support { Vec3 dorsal,angle; };
        static constexpr Support contact[]={
            {{91.89f,367.98f,28.43f},{-62.11f,65.97f,-55.80f}},
            {{92.99f,365.07f,28.35f},{-62.37f,65.41f,-54.35f}},
            {{92.53f,364.22f,27.96f},{-61.51f,65.98f,-54.28f}},
            {{90.60f,367.38f,28.67f},{-62.18f,66.37f,-57.92f}},
            {{92.07f,363.70f,28.56f},{-62.46f,65.24f,-55.97f}},
            {{90.18f,365.46f,28.92f},{-62.16f,65.68f,-56.43f}},
            {{92.93f,365.96f,28.24f},{-62.53f,64.85f,-54.75f}},
            {{94.27f,363.50f,28.53f},{-62.97f,65.08f,-53.74f}},
        };
        point=contact[s].dorsal;angle=contact[s].angle;align=.54f;
    }else if(key=="rocket" && aiming){
        f=nearPose(w-Vec3{-9,313,54},18,112);
        if(f<=0)return;
        // The former fixed lateral correction left the object suspended
        // above the shoulder. Seat it vertically first, then use the actual
        // profile of the hair/hat for the much smaller sideways adjustment.
        const Vec3 head=Origin(Multiply(inv,b[1]))*(1.f/U);
        const float k=westernpose::ease((333.f-head.z)/93.f);
        static constexpr float down[]={61,95,44,82,39,92,98,93};
        static constexpr float side[]={44,65,61,62,50,63,63,62};
        const float lower=alternate?69.f:down[s];
        const float out=alternate?55.f:side[s];
        const float recovery=westernpose::ease((head.y+185.f)/48.f);
        // The recoil, lift and return frames bring the head past different
        // details of the mesh. Use continuous clearance only for this motion.
        const bool pivot=alternate||(s!=0&&s!=4);
        const auto rest=alternate?Vec3{59.44f,-203.3f,186.04f}:pivot?Vec3{64.62f,-214.64f,178.2f}:Vec3{61.61f,-195.29f,182.07f};
        const Vec3 shoulder=Origin(Multiply(inv,b[2]))*(1.f/U);
        const float motion=westernpose::ease((Length(head-rest)-3.f)/12.f);
        const float peak=s==4?westernpose::ease((Length(shoulder-Vec3{22,-324,41})-3.f)/7.f):0.f;
        const float spread=(s==2?43.f:s==4?20.f:pivot?17.f:22.f)*recovery+13.f*(std::max)(motion,peak);
        auto hand=b[4];
        const float rise=westernpose::ease((rest.y-head.y-4.f)/26.f)*(s==0?11.f:s==2||s==4?3.f:22.f);
        const Vec3 target=TransformPoint(hand,{(rise-lower)*U,0,-(out+spread)*U});
        hand.m[3]=target.x;hand.m[7]=target.y;hand.m[11]=target.z;
        re3handik::Reach(b,hand,k*f,2);
        point={5,337,23};angle={-34,6,11};
    }else if(key=="benelli"){
        const float raised=nearPose(w-Vec3{21,467,73},24,102);
        const float rest=nearPose(w-Vec3{10,358,90},18,83);
        f=(std::max)(raised,rest);
        if(raised>rest){point={24,537,12};angle={-24,-92,37};}
        else{point={24,444,12};angle={-39,-75,35};}
    }else if(key=="hkp"||key=="m4a1"){
        const bool h=key=="hkp";
        const float rest=nearPose(w-(h?Vec3{39,344,93}:Vec3{59,370,97}),12,50);
        const float raised=aiming?(h?nearPose(w-Vec3{32,484,110},32,85):nearPose(w-Vec3{16,322,87},12,43)):0;
        f=(std::max)(raised,rest);
        if(rest>raised){
            point=h?Vec3{51,434,39}:Vec3{s==0?75.f:65.f,460,24};angle={-37,-76,36};
        }else if(h){point={51,565,39};angle={-34,-79,36};}
        else{point={6,363,24};angle={-42,0,0};}
    }else if(key=="minethrower" && aiming){
        f=nearPose(w-Vec3{12,274,94},19,76);
        point={-1,351,41};angle={-24,-10,6};
    }else if(key=="gatling" && aiming){
        f=nearPose(w-Vec3{-127,-113,133},12,66);
        point={-117,-55,16};angle={-51,-14,9};
    }else if(aiming && (key=="magnum" || key=="eagle" || key=="sigpro" || key=="m92f" || key=="glock18c")){
        const bool heavy=key=="magnum", optical=key=="eagle";
        const auto base=heavy?Vec3{-21,33,67}:optical?Vec3{-26,38,91}:Vec3{-31,36,71};
        f=nearPose(w-base,10,44);
        if(f<=0)return;
        // Keep the supporting fingertips below the other hand. Preserve the
        // different wrist rotations of the original clips.
        const Vec3 delta=heavy?Vec3{-15,-6,3}:optical?Vec3{-17,-9,0}:Vec3{-11,-6,0};
        Matrix3x4 target=rel;
        target.m[3]+=delta.x*U;target.m[7]+=delta.y*U;target.m[11]+=delta.z*U;
        re3handik::Reach(b,Multiply(b[4],target),f);
        return;
    }else return;
    if(f<=0)return;
    Matrix3x4 local{};
    float r[9];re3handik::AxisAngle(angle,r);
    for(int i=0;i<3;i++)for(int j=0;j<3;j++)local.m[i*4+j]=r[3*i+j];
    const auto t=(point+offset-TransformVector(local,palm))*U;
    local.m[3]=t.x;local.m[7]=t.y;local.m[11]=t.z;
    auto target=Multiply(b[4],local);
    if(key=="m37" && f<1.f){
        // Keep the wrist basis orthogonal during the transition.
        Matrix3x4 smooth;
        if(re3motion::Interpolate(b[7],target,f,smooth)){
            target=smooth;
            align*=f;
            f=1.f;
        }
    }
    re3handik::Reach(b,target,f,5,align);
}
}
