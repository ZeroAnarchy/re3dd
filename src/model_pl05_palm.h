#pragma once
#include "model_runtime.h"

namespace pl05draw {
// PL05 v9. Several UV copies on the fingertips inherited 0..4% of the
// nearby hip/thigh in the original relaxed pose. This pulls a thin spike
// out of the finger as the arms rise. Fix the loaded vertices once, before
// either renderer skins them. Don't touch the wrist blend or the source file.
inline unsigned BindTips(re3model::Mesh& mesh) {
    if(mesh.inverseBind.size()!=15 ||
       (mesh.vertices.size()!=112443 && mesh.vertices.size()!=82133))return 0;
    unsigned changed=0;
    for(auto& v:mesh.vertices) {
        const unsigned h=v.bone[0];
        if((h!=4&&h!=7) || v.weight[0]<62000 || v.weight[0]==65535 ||
           v.bone[1]!=h+5 || v.bone[2]!=8 || v.weight[3])continue;
        const auto p=re3model::TransformPoint(mesh.inverseBind[h],v.position);
        if(p.y<240.f||p.y>265.f)continue;
        v.weight[0]=65535;
        v.weight[1]=v.weight[2]=0;
        ++changed;
    }
    return changed;
}
}