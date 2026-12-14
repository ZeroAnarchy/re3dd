#pragma once

// Visible surface signatures for the two story cutscenes whose native actors
// have extra display parts. The regular unknown-part fallback remains in force
// for a different layout, all other rooms and Mercenaries.
namespace re3story {
struct Mesh {
    unsigned vertices,triangles,quads;
    bool matches(const Mesh& b)const{return vertices==b.vertices&&triangles==b.triangles&&quads==b.quads;}
};
inline bool tramLayout(unsigned id,const Mesh& hand,bool extraVisible,const Mesh& extra){
    // Native PL00W mesh 0, which R20C places on the story double's part 4.
    // Shape counts read from the original PLW assets. Only validate the
    // auxiliary surface when it is visible.
    static constexpr Mesh hands[]={
        {0,0,0},{43,14,26},{38,8,28},{38,8,28},{55,4,41},{42,12,28},
        {47,4,34},{47,4,34},{47,4,34},{47,4,34},{55,12,32},{57,6,35},
        {36,0,31},{52,8,46},{98,8,61},{98,8,61},{19,12,11},
        {38,8,28},{38,8,28},{55,4,41},{36,0,31}
    };
    if(!id||id>=sizeof(hands)/sizeof(*hands)||!hands[id].matches(hand))return false;
    if(!extraVisible)return true;
    switch(id){
    case 6:case 7:case 8:case 9:return extra.matches({16,0,11});
    case 0x0b:return extra.matches({30,1,19});
    case 0x0c:case 0x14:return extra.matches({36,2,27});
    case 0x10:return extra.matches({20,8,14});
    default:return false;
    }
}
inline bool cemeteryLayout(unsigned stageRoom,unsigned model,unsigned count,const Mesh& trunk,const Mesh& tail,const Mesh& head){
    return stageRoom==0x0315&&model==0x30&&count==18&&trunk.matches({92,144,5})&&
        tail.matches({108,164,11})&&head.matches({94,144,4});
}
// In R415 the front and the tail are posed independently while the animal
// surfaces, dies or withdraws. A cut that hides the entire front can still
// show one or more linked tail segments on their own matrices.
inline bool tailPresent(unsigned surface,unsigned split,unsigned gone,unsigned visible){
    return (surface&split&~gone&visible&0x1eu)!=0;
}
} // namespace re3story
