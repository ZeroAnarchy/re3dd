#pragma once
// Included after ActorRule. Player slots 00/01 and the story Jill NPCs have the
// same 15 bind transforms and part mask (survey-humans/metrics.json). Slots 6
// and 7 use PL00+PL000.TIM and PL02+PL006.TIM; PL08 is Carlos, never Jill.
struct JillOutfit { int ini; uint8_t npc; const char* asset; };
static constexpr JillOutfit jillOutfits[8]={
    {1,0x5b,"jill-standard"}, {3,0x62,"jill-pl02"}, {4,0x63,"jill-pl03"}, {5,0x64,"jill-pl04"},
    {2,0x65,"jill-pl05"},     {6,0x66,"jill-pl06"}, {7,0x70,"jill-em70"}, {8,0x71,"jill-em71"}
};
static int jillOutfitMode=0; // stable pilot.ini value, including 2 = police in previous builds
static uint32_t jillOutfitMask=1;
static bool jillAltHeadReady=false;
static bool jillAltHeadEnabled=false;
static bool jillAvailable(uint32_t slot){return slot<8&&(jillOutfitMask&(1u<<slot))!=0;}
static int jillModeSlot(int ini){
    for(int s=0;s<8;++s)if(jillOutfits[s].ini==ini&&jillAvailable(s))return s;
    return -1;
}
// F5 is compacted when an optional package is missing. The choice index is
// never saved: the same ini file must continue to work as packs come and go.
static int jillChoiceCount(){int count=1;for(int s=0;s<8;++s)if(jillAvailable(s))++count;return count;}
static int jillChoiceLabel(int choice){
    if(choice<=0)return 0;
    for(int s=0;s<8;++s)if(jillAvailable(s)&&--choice==0)return s+1;
    return 0; // game selection
}
static int jillChoiceMode(int choice){int label=jillChoiceLabel(choice);return label?jillOutfits[label-1].ini:0;}
static int jillChoiceCurrent(){
    int choice=1;
    for(unsigned s=0;s<8;++s){
        if(!jillAvailable(s))continue;
        if(jillOutfits[s].ini==jillOutfitMode)return choice;
        ++choice;
    }
    return 0;
}
static uint32_t jillSelectedSlot(uint32_t nativeSlot){
    if(jillOutfitMode){int slot=jillModeSlot(jillOutfitMode);if(slot>=0)return uint32_t(slot);}
    // An old save may refer to an uninstalled pack. Its costume is never edited.
    return jillAvailable(nativeSlot)?nativeSlot:0u;
}
static uint32_t hdJillCostume(const re3bridge::ActorContext& c){
    if(!c.isPlayer||c.modelId>1||modelParity||re3exe::gRunning!=re3exe::Exe::Main)return c.playerCostume;
    return jillSelectedSlot(c.playerCostume);
}
static int jillStorySlot(const re3bridge::ActorContext& c){
    if(c.isPlayer||modelParity||re3exe::gRunning!=re3exe::Exe::Main)return -1;
    if(c.modelId==0x5b||c.modelId==0x5f)return int(jillSelectedSlot(c.playerCostume));
    for(int s=1;s<8;++s)if(c.modelId==jillOutfits[s].npc)return int(jillSelectedSlot(s));
    return -1;
}
static int jillBodySlot(const std::string& id){
    if(id.compare(0,5,"jill-"))return -1;
    if(id=="jill-standard-alt")return 0;
    for(int s=0;s<8;++s){
        const char* key=jillOutfits[s].asset;const size_t size=std::strlen(key);
        if(id.compare(0,size,key)==0&&(id.size()==size||id.compare(size,std::string::npos,"-headless")==0))return s;
    }
    return -1;
}
static bool jillFilePresent(const std::string& path){
    WIN32_FILE_ATTRIBUTE_DATA file{};
    return GetFileAttributesExA(path.c_str(),GetFileExInfoStandard,&file)&&
        !(file.dwFileAttributes&FILE_ATTRIBUTE_DIRECTORY)&&(file.nFileSizeHigh||file.nFileSizeLow);
}
// Probe only the material table and file metadata at startup. The existing
// loader still validates the mesh, bindings and optional animation on demand.
static bool jillPackPresent(const std::string& id){
    const std::string base=root+"/model-pack/"+id+"/";
    std::ifstream skin(base+"skinning.txt");std::string mode;
    if(!(skin>>mode))return false;
    if(mode=="affine-dual-quaternion"){if(!jillFilePresent(base+"shoulder.r3corrective"))return false;}
    else if(mode!="linear"&&mode!="dual-quaternion")return false;
    std::ifstream file(base+"model.r3mesh",std::ios::binary);
    re3model::Header h{};
    if(!file.read(reinterpret_cast<char*>(&h),sizeof(h))||std::memcmp(h.magic,"R3MESH1",8)||
       h.version!=1||h.headerBytes!=sizeof(h)||h.vertexStride!=sizeof(re3model::Vertex)||
       h.boneCount!=15||!h.vertexCount||!h.indexCount||!h.materialCount||h.materialCount>4096||
       uint64_t(h.materialsOffset)+h.materialCount*sizeof(re3model::DiskMaterial)!=h.stringsOffset||
       !h.stringsBytes||h.stringsBytes>1024u*1024u||uint64_t(h.stringsOffset)+h.stringsBytes!=h.fileBytes)return false;
    file.seekg(0,std::ios::end);if(file.tellg()!=h.fileBytes)return false;
    file.seekg(h.materialsOffset);
    std::vector<re3model::DiskMaterial> entries(h.materialCount);
    std::string names(h.stringsBytes,'\0');
    if(!file.read(reinterpret_cast<char*>(entries.data()),h.materialCount*sizeof(entries[0]))||
       !file.read(names.data(),h.stringsBytes))return false;
    std::unordered_set<std::string> seen;
    auto present=[&](uint32_t pos,uint32_t len){
        if(!len||len>4096||uint64_t(pos)+len>names.size())return false;
        const auto path=names.substr(pos,len);
        return !seen.insert(path).second||(re3model::ValidRelativePath(path)&&jillFilePresent(base+path));
    };
    for(const auto& m:entries)if(!present(m.albedoOffset,m.albedoBytes)||
        (m.stpBytes&&!present(m.stpOffset,m.stpBytes)))return false;
    return true;
}
// Match the resolved HD costume, including "Game selection" for a save or a
// title-screen selection. The override changes immediately inside the F5 loop.
static bool jillStandardSelected(){
    if(jillOutfitMode)return jillModeSlot(jillOutfitMode)==0;
    if(re3exe::gRunning!=re3exe::Exe::Main||!gameBase.value)return false;
    const auto slot=re3bridge::detail::Read<uint32_t>(reinterpret_cast<const void*>(gameBase+0x66262c));
    // With HD models disabled the wardrobe mask is never populated, but the
    // HD inventory still follows the game's own costume slot.
    return modelActive?jillSelectedSlot(slot)==0:slot==0;
}
static bool jillAltRequested(){
    return GetPrivateProfileIntA("pilot","jill_alt_head",1,(root+"/pilot.ini").c_str())==1;
}
// A saved head preference only applies to STANDARD. Check the live selection,
// not the last actor drawn (which could be a story NPC or a cached body).
static bool jillNewPortrait(){
    if(re3exe::gRunning!=re3exe::Exe::Main||modelParity)return false;
    if(modelActive)return jillAltHeadEnabled || !jillStandardSelected();
    // Models require a restart, so this setting cannot change in this mode.
    static const bool savedAlt=jillAltRequested();
    return savedAlt || !jillStandardSelected();
}
static void readJillPreferences(){
    jillAltHeadEnabled=jillAltHeadReady&&jillAltRequested();
    log("JILL_STANDARD alt_ready=%u alt=%u",unsigned(jillAltHeadReady),unsigned(jillAltHeadEnabled));
}
static void initJillStandard(){
    const bool story=re3exe::gRunning==re3exe::Exe::Main&&!modelParity&&modelActive;
    const auto base=root+"/model-pack/";
    jillAltHeadReady=story&&jillPackPresent("jill-standard-alt")&&jillFilePresent(base+"jill-standard-alt/face.r3face");
    readJillPreferences();
}
// Select after actor lookup and headless handling. The cache key and actor state
// follow the final asset name, so closing F5 switches the entire face rig at once.
template<class Loader>static std::shared_ptr<ModelAsset> jillLoadBody(
    const re3bridge::ActorContext& c,int storySlot,bool headGone,std::string& name,Loader&& load){
    if(jillAltHeadEnabled&&jillAltHeadReady&&!modelParity&&!headGone&&name=="jill-standard"&&
       re3exe::gRunning==re3exe::Exe::Main&&(c.isPlayer?c.modelId<=1:storySlot==0)){
        auto alt=load("jill-standard-alt");
        if(alt&&alt->mesh.inverseBind.size()==15&&(!modelFaceEnabled||alt->face.Valid())){
            alt->characterBody=true;
            name="jill-standard-alt";
            return alt;
        }
        if(modelObserved.insert("jill-alt-fallback").second)
            log("JILL_ALT_FALLBACK unusable model or face rig, using jill-standard");
    }
    return load(name);
}
// The alternate pack preserves all original harness anchor indices but may
// append vertices for the new head. No other overlay accepts a size mismatch.
static bool jillOverlayFits(const std::string& body,const std::string& overlay,
                            size_t bodyCount,size_t expected){
    return bodyCount==expected||(expected>0&&bodyCount>expected&&
        body=="jill-standard-alt"&&overlay=="jill-harness");
}
static void initJillOutfit(){
    initJillStandard();
    jillOutfitMask=1;jillOutfitMode=0;
    const bool story=re3exe::gRunning==re3exe::Exe::Main;
    if(story&&!modelParity)for(unsigned s=1;s<8;++s){
        const std::string asset=jillOutfits[s].asset,headless=asset+"-headless";
        unsigned ids=0;
        for(const auto& r:modelActorRules)if(r.player&&r.modelId<=1&&!r.anyCostume&&r.costume==s&&
            r.bones==15&&r.asset==asset&&r.headless==headless)ids|=1u<<r.modelId;
        const bool ready=ids==3&&jillPackPresent(asset)&&jillPackPresent(headless);
        if(ready)jillOutfitMask|=1u<<s;
        log("JILL_PACK costume=%u asset=%s players=%x ready=%u",s,asset.c_str(),ids,unsigned(ready));
    }
    modelActorRules.erase(std::remove_if(modelActorRules.begin(),modelActorRules.end(),[&](const ActorRule& r){
        if(r.player&&r.modelId<=1&&!r.anyCostume&&r.costume>0&&r.costume<8)return !jillAvailable(r.costume);
        return !story&&!r.player&&jillBodySlot(r.asset)>0;
    }),modelActorRules.end());
    const unsigned v=GetPrivateProfileIntA("pilot","jill_outfit",0,(root+"/pilot.ini").c_str());
    if(v<=8&&jillModeSlot(int(v))>=0&&story&&!modelParity)jillOutfitMode=int(v);
    log("JILL_OUTFIT ready=%u mode=%d mask=%02x choices=%d",unsigned(jillOutfitMask>1),jillOutfitMode,jillOutfitMask,jillChoiceCount());
}
