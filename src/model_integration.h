#pragma once
#include "model_grip_lock.h"
#include "model_hand_ik.h"
#include "model_wounds.h"
#include "model_fps60.h"
#include "model_pl05_cloth.h"
#include "model_head_pivot.h"
#include "model_jill_pose.h"
#include "model_black_steel.h"
#include "fx_slime_sim.h"   // fx 2026-11-11e: the slime simulation (pure; model_gpu.h is in by now)
#include <map>
#include <tuple>

// Native pose/order adapter glue. Included after the established D3D9 and
// background helpers in proxy.cpp; all disk game resources remain original.
struct ModelAsset {
    re3model::Mesh mesh;
    std::vector<re3model::MaterialTextures> textures;
    std::string id;
    bool missing=false;
    bool dualQuaternion=false;
    bool affineDualQuaternion=false;
    re3shoulder::ShoulderCorrective shoulderCorrective;
    re3poseweights::PoseWeights poseWeights; // pose-weights.txt (round 3): sleeve weights blended in for forward-raised arms
    re3face::FaceRig face;
    pl05cloth::Panel skirt;
    re3neck::Joint cervical;
    bool jillBody=false,pl05Palm=false;
    bool characterBody=false; // a whole-body actor replacement (near-cut and part-visibility guards apply)
    bool limbCap=false;   // fx3 2026-11-08 wall: built by limbCaps (the caps over the holes of gone/split parts)
    size_t bytes=0,textureBytes=0;uint32_t lastUsed=0;
    uint32_t retryBuild=0; // missing because a texture failed to load (fix 2026-10-31): getModel loads it again from this build
    // regions.txt (zombies): body region of every material, for per-actor clothing variants and the headless state
    enum Region:uint8_t{Upper=0,Lower=1,Head=2,Stump=3,Other=255};
    std::vector<uint8_t> materialRegion;
    // parts.txt (fix 2026-10-25, EM36 acid R509): per material the native parts that must be present / absent (bit masks)
    std::vector<std::pair<uint32_t,uint32_t>> materialParts;
    // fix 2026-10-25: bone with the largest summed weight of every triangle / vertex (enemy parts gone or split off), on first use
    std::vector<uint8_t> triangleBone,vertexBone;std::map<std::tuple<uint32_t,uint64_t,std::string>,std::shared_ptr<ModelAsset>> caps;   // (bones, skipped materials, lent stump)
    uint32_t triangleBoneMask=0;bool triangleBoneMaskReady=false;   // round models-2026-11-03: bones of triangleBone (< 32), once per kit part
    // var-<group>.png textures of the swap-set looks, loaded on first use (nullptr = missing file)
    std::unordered_map<std::string,IDirect3DTexture9*> variantTextures;
    // wrap.r3wrap (v10 overlays, Jill's harness): every overlay vertex rides a triangle of the actor's skinned HD body:
    // barycentric point, offset and normal in that triangle's frame (smooth normal, first edge, their cross product)
    struct WrapEntry{uint32_t v[3];float b1,b2,offset[3],normal[3];};
    std::vector<WrapEntry> wrap;uint32_t wrapBodyVertices=0;
    std::vector<uint32_t> wrapAnchors;   // the body vertices of wrap, sorted (GPU path: all the overlay needs of the CPU skin)
    // follow.txt (Nemesis back worms EM36/3A parts 16-21): bone k of this extra mesh is station k of the native part's
    // own vertices (centroid of an index group), read every frame from the part's mesh object, where the engine writes
    // its morph (writhing) in place (4381F0: base copy + weighted deltas into mesh+0, 8-byte vertices)
    std::vector<std::vector<uint16_t>> followStations;uint32_t followVertices=0;bool followMoved=false;
    std::shared_ptr<re3gpu::Mesh> gpu;bool gpuFailed=false;   // static buffers of the GPU path, on first use
    ~ModelAsset(){for(auto& t:textures){if(t.albedo)t.albedo->Release();if(t.stp)t.stp->Release();}for(auto& v:variantTextures)if(v.second)v.second->Release();}
};
struct PendingFrame;
struct ModelJob {
    std::shared_ptr<re3model::GpuFrame> geometry;
    size_t slice=0;
    std::shared_ptr<PendingFrame> pending;   // deferred prepare (fix 2026-10-25d): resolved to geometry/slice at the first draw
    std::shared_ptr<re3gpu::Draw> gpu;       // GPU path: this bucket of that model (model_gpu.h)
    uint16_t bucket=0;
    re3model::DrawOptions options{};
    std::string name;
    std::string captureTag;
    // lighting round 2026-11-10: light sprites of a muzzle flash (drawLightJob); fresh = the flash is born in this build
    std::shared_ptr<std::vector<re3gpu::GlowQuad>> glow;float glowGain=1.f;bool glowFresh=false;
    std::shared_ptr<re3gpu::SlimeBatch> slime;   // fx 2026-11-11e: a slime body (drawSlimeJob)
};
static re3model::ModelRenderer modelRenderer;
// fps60 (model_fps60.h): F7 / pilot.ini fps60; recording happens in the actor prepare (fps60Actor), the in-between pass
// sets fps60Pass and draws every job from its frame's in-between copy (fps60Mids, dropped after the pass)
static bool fps60Enabled=true,fps60Pass=false;
// round 2 widescreen (09.11, game runs: a projection of actor points or bones at present time put Jill ~20 rows too low in
// close cameras): rows of the player's HD model as built, the union of its draws' ScreenRect (mesh bounds under this
// frame's skin and camera), in 240-line rows; build serial of the frame they belong to.
static bool modelActorIsPlayer=false;static float modelPlayerRows[2]{};static uint32_t modelPlayerRowsBuild=0;static DWORD modelPlayerRowsTick=0;
static const void* fps60Actor=nullptr;
static std::vector<std::pair<const void*,unsigned>> fps60Occurrences;
static std::unordered_map<const re3model::GpuFrame*,std::shared_ptr<re3model::GpuFrame>> fps60Mids;
static std::uint64_t fps60PassEpoch=0;
static float fps60PassWeight=0.5f;   // how far from the build before toward the shown one (0.5 + lateness of the pass)
static unsigned fps60PassMoved=0,fps60PassKept=0,fps60PassFailed=0;
static double fps60PassReprojectMs=0,fps60PassUploadMs=0,fps60PassDrawMs=0,fps60PassResolveMs=0;
// fps60 camera cuts (2026-10-28): stage/room/camera of the game logic when each build began, [serial & 63] = {serial, key}
static uint32_t fps60BuildCamera[64][2]{};
// One recording per draw of the current actor: its InterpData, or null (fps60 off, outside an actor prepare).
static std::shared_ptr<re3fps60::InterpData> fps60Record(const void* asset,const std::vector<re3model::SkinnedVertex>& skinned,const re3model::Projection& projection){
    if(!fps60Enabled||!fps60Actor||skinned.empty())return {};
    unsigned occurrence=0;bool found=false;
    for(auto& entry:fps60Occurrences)if(entry.first==asset){occurrence=++entry.second;found=true;break;}
    if(!found)fps60Occurrences.push_back({asset,0});
    return re3fps60::Record(re3fps60::Key(fps60Actor,asset,occurrence),re3bridge::BuildSerial(),skinned,projection);
}
static std::unordered_map<std::string,std::shared_ptr<ModelAsset>> modelAssets;
static std::unordered_set<std::string> modelObserved;
static bool modelParity=false,modelActive=false,modelFatal=false;
// fix 2026-11-11: pilot.ini wounds / F5 menu, live (the shot hooks are always installed now: the hit sounds and the Glock
// ride on them); MODEL_CORPSE_* log budgets, per room
static bool modelWoundsEnabled=true;
static unsigned corpseDiagnosed=0,corpseAliveLogged=0,corpseTests=0,corpseHitsLogged=0;
static bool modelJillAllRooms=false;
static unsigned modelDraws=0;
static unsigned modelPreparedActorMask=0,modelRenderedActorMask=0,modelPreparedActors=0;
static uint64_t modelAffineFallbacks=0;
static bool modelAutoCapture=true;
struct ModelPerf {unsigned count=0;double skin=0,prepare=0,upload=0,maximum=0;};
static std::unordered_map<std::string,ModelPerf> modelPerf;
static double modelClockMs(){static LARGE_INTEGER frequency=[](){LARGE_INTEGER n;QueryPerformanceFrequency(&n);return n;}();LARGE_INTEGER now;QueryPerformanceCounter(&now);return double(now.QuadPart)*1000.0/double(frequency.QuadPart);}
// CPU time of our work per native frame: actor preparation (skin, project, upload) and slice drawing.
static double modelFramePrepareMs=0,modelFrameDrawMs=0;static unsigned modelFrameJobs=0;
struct ModelCostTimer{double& sink;double start;explicit ModelCostTimer(double& target):sink(target),start(modelClockMs()){}~ModelCostTimer(){sink+=modelClockMs()-start;}};
#include "model_pose_sequence.h"
#include <map>
static const char* modelLastSkinMode="unknown";
static re3shoulder::Factors modelLastShoulderFactors{};

static void modelMessage(void*,const char* message){log("MODEL %s",message);}
// ---------------------------------------------------------------- facial animation
static bool modelFaceEnabled=true;
static bool modelMotionSmoothing=true;
static re3face::LipSync faceLipSync;
// ---------------------------------------------------------------- voice packs (2026-11-11)
// <game>\3DD-Voice\<pack>\<CLIP>.wav replace the game's voice clips while that pack is chosen (pilot.ini voice_pack=<folder>,
// F5 SOUND row "Voice-over", live from the next clip load); a clip the pack does not have plays the original. Formats and
// the game's voice path: voice_wav.h; pack folders, pack.ini, speakers.ini: voice_packs.h. Lip sync of a pack clip: the
// pack's lipsync.r3lip if it has the clip, else an automatic track (lipsync_auto.h) from the clip's own samples, made on a
// worker thread at clip load (the lips start when it is ready, ~2 frames later) and cached per pack + clip, none for a
// silent clip; speaker = pack.ini [speakers], else the pack's lipsync.r3lip record, else
// 3DD-Voice\speakers.ini, else the English model-pack\lipsync.r3lip (clips it has no record for get no lips).
#include "voice_wav.h"
#include "voice_packs.h"
#include "lipsync_auto.h"
#include <atomic>
#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>
struct VoicePackRuntime{
    re3voice::PackInfo info;std::string folderUtf8,language;
    std::unique_ptr<re3face::LipSync> lip;int lipState=0;   // the pack's lipsync.r3lip: 0 not read yet, 1 loaded, -1 none
    std::unordered_set<std::string> logged,longer;           // clips already listed / reported longer this session
};
static std::vector<VoicePackRuntime> voicePacks;              // offered packs (with at least one game clip), folder order
static int voicePackIndex=-1;                                 // -1 = original English, else index in voicePacks (F5 value - 1)
static std::map<std::string,int> voiceSpeakerFixes;           // 3DD-Voice\speakers.ini [speakers]
static bool voiceHooksReady=false,voiceDubReady=false;
// automatic lip sync: one job per pack + clip, analysed on a worker thread (lipsync_auto.h: up to ~170 ms for a minute of
// sound), cached for the session; the game thread only queues, polls the atomic state and logs
struct VoiceAutoJob{
    std::string key,name,pack;int speaker=-1;std::vector<int16_t> pcm;uint32_t frames=0;unsigned channels=0,rate=0;
    std::atomic<int> state{0};   // 0 queued / running, 1 track ready, -1 no track (silent, failed)
    std::unique_ptr<re3face::LipSync> track;double ms=0,queuedAt=0,doneAt=0;std::string error;uint32_t trackFrames=0;bool logged=false;
};
struct VoiceAutoWorker{std::mutex mutex;std::condition_variable wake;std::deque<std::shared_ptr<VoiceAutoJob>> queue;bool started=false;};
static VoiceAutoWorker* voiceAuto=new VoiceAutoWorker;   // never destroyed: the thread may still wait on it at process exit
static std::unordered_map<std::string,std::shared_ptr<VoiceAutoJob>> voiceAutoJobs;   // "<folder>|<CLIP>" (game thread only)
static std::vector<std::shared_ptr<VoiceAutoJob>> voiceAutoUnlogged;
static double voiceAutoMs=0;static unsigned voiceAutoCount=0;
struct VoiceServed{char name[16]{};double seconds=0;const char* format="";bool valid=false;int pack=-1,speaker=-1;const char* source="none";
    const re3face::LipSync* track=nullptr;const re3face::LipClip* clip=nullptr;std::shared_ptr<VoiceAutoJob> autoJob;};
static VoiceServed voiceServed;   // set by voiceFileHook inside the native load, read by voiceLoadHook right after it
static unsigned voiceLogLines=0,voiceEndLogLines=0,voiceCutLogLines=0;
struct VoiceChannelState{char name[16]{};double startTime=0,seconds=0;bool started=false,playing=false;int pack=-1,speaker=-1;const char* source="none";
    const re3face::LipClip* clip=nullptr;const re3face::LipSync* track=nullptr;std::shared_ptr<VoiceAutoJob> autoJob;};
static VoiceChannelState voiceChannels[0x15];
static int(__thiscall* originalVoiceLoad)(void*,int,const char*)=nullptr;
static int(__thiscall* originalVoicePlay)(void*,int)=nullptr;
static int(__thiscall* originalVoiceBusy)(void*,int)=nullptr;
static int(__thiscall* originalVoiceFile)(void*,void*,const char*)=nullptr;
static int(__thiscall* nativeVoiceCreate)(void*,const void*,unsigned)=nullptr;
static double faceClock(){return modelClockMs()/1000.0;}
static bool voiceLog(){if(voiceLogLines<800){++voiceLogLines;return true;}if(voiceLogLines==800){++voiceLogLines;log("VOICE_LOG_BUDGET 800 voice-pack lines reached: further clip lines are not written");}return false;}
static const char* voicePackFolder(int pack){return pack>=0&&pack<int(voicePacks.size())?voicePacks[size_t(pack)].folderUtf8.c_str():"-";}
static std::wstring voiceRootW(){const int n=MultiByteToWideChar(CP_ACP,0,root.c_str(),int(root.size()),nullptr,0);std::wstring w(size_t((std::max)(0,n)),L'\0');if(n>0)MultiByteToWideChar(CP_ACP,0,root.c_str(),int(root.size()),&w[0],n);return w+L"\\3DD-Voice";}
// F5 / reset: 0 = original, n = pack n; saved as pilot.ini voice_pack=<folder> (empty = original)
static void voiceSetPack(int v){
    voicePackIndex=v>=1&&v<=int(voicePacks.size())?v-1:-1;
    const std::string value=voicePackIndex<0?std::string():re3voice::EncodePackKey(voicePacks[size_t(voicePackIndex)].info.folder);
    WritePrivateProfileStringA("pilot","voice_pack",value.c_str(),(root+"\\pilot.ini").c_str());
    log("VOICE_PACK_SELECTED %s (pilot.ini voice_pack=%s), from the next clip",voicePackIndex<0?"original English":("\""+voicePacks[size_t(voicePackIndex)].folderUtf8+"\"").c_str(),value.c_str());
}
// start: packs in 3DD-Voice, speakers.ini, the chosen pack
static void voiceDiscoverPacks(){
    const std::wstring voiceRoot=voiceRootW();size_t skipped=0;
    std::vector<re3voice::PackInfo> found=re3voice::DiscoverPacks(voiceRoot,&skipped);
    {re3voice::PackInfo fixes;std::string text;
        if(re3voice::ReadSmallFile(voiceRoot+L"\\speakers.ini",text)){re3voice::ParsePackIni(text,fixes,true);voiceSpeakerFixes=fixes.speakers;
            log("VOICE_SPEAKERS_INI 3DD-Voice\\speakers.ini entries=%zu%s",voiceSpeakerFixes.size(),fixes.warnings.empty()?"":" (some lines ignored, below)");
            for(size_t i=0;i<fixes.warnings.size()&&i<10;++i)log("VOICE_SPEAKERS_INI_LINE %s",fixes.warnings[i].c_str());}}
    for(auto& info:found){
        std::string notGame;for(size_t i=0;i<info.notGameClips.size()&&i<12;++i)notGame+=(i?", ":"")+info.notGameClips[i]+".wav";
        if(info.notGameClips.size()>12)notGame+=", ...";
        char gain[16];sprintf_s(gain,"%+.1f",info.gainDb);
        log("VOICE_PACK \"%s\" name=\"%s\" name_ru=\"%s\" language=%s author=\"%s\" version=\"%s\" gain_db=%s clips=%zu/%zu lipsync=%s speakers=%zu pack_ini=%s%s%s%s",
            re3voice::WideToUtf8(info.folder).c_str(),re3voice::WideToUtf8(info.name).c_str(),re3voice::WideToUtf8(info.nameRu).c_str(),info.language.empty()?"-":info.language.c_str(),
            info.author.c_str(),info.version.c_str(),gain,info.clips.size(),re3voice::GameClipCount(),info.hasLipsync?"yes":"no",info.speakers.size(),info.hasIni?"yes":"no",
            info.notGameClips.empty()?"":" not_game_clips=",notGame.c_str(),info.clips.empty()?" -> NOT OFFERED (no WAV under a game clip name)":"");
        for(size_t i=0;i<info.warnings.size()&&i<10;++i)log("VOICE_PACK_INI \"%s\" %s",re3voice::WideToUtf8(info.folder).c_str(),info.warnings[i].c_str());
        if(info.clips.empty())continue;
        VoicePackRuntime p;p.folderUtf8=re3voice::WideToUtf8(info.folder);
        for(char c:info.language)if(isalnum((unsigned char)c)||c=='-'||c=='_')p.language+=c;if(p.language.empty())p.language="?";
        p.info=std::move(info);voicePacks.push_back(std::move(p));
    }
    log("VOICE_PACKS 3DD-Voice: %zu offered of %zu folders%s",voicePacks.size(),found.size(),skipped?(" ("+std::to_string(skipped)+" more folders past the limit of 30 ignored)").c_str():"");
    char value[1024]="";GetPrivateProfileStringA("pilot","voice_pack","\x01",value,sizeof(value),(root+"\\pilot.ini").c_str());
    voicePackIndex=-1;
    if(value[0]=='\x01'){   // no key: the experiment of 11.11 (voice_language=1, never released) = the first pack
        if(GetPrivateProfileIntA("pilot","voice_language",0,(root+"\\pilot.ini").c_str())==1&&!voicePacks.empty()){voicePackIndex=0;log("VOICE_PACK_CHOSEN \"%s\" (old key voice_language=1, no voice_pack key)",voicePacks[0].folderUtf8.c_str());}
        else log("VOICE_PACK_CHOSEN original English (no voice_pack key)");
    }else if(!value[0])log("VOICE_PACK_CHOSEN original English (voice_pack empty)");
    else{
        const std::wstring folder=re3voice::DecodePackKey(value);
        for(size_t i=0;i<voicePacks.size();++i)if(re3voice::SameFolder(voicePacks[i].info.folder,folder)){voicePackIndex=int(i);break;}
        if(voicePackIndex>=0)log("VOICE_PACK_CHOSEN \"%s\"",voicePacks[size_t(voicePackIndex)].folderUtf8.c_str());
        else log("VOICE_PACK_MISSING voice_pack=%s: no such pack with clips in 3DD-Voice -> original English",value);
    }
}
// the pack's lipsync.r3lip, read at its first clip
static const re3face::LipSync* voicePackLip(VoicePackRuntime& p){
    if(!p.lipState){p.lipState=-1;
        if(p.info.hasLipsync){std::vector<uint8_t> bytes;std::string error;auto track=std::make_unique<re3face::LipSync>();
            if(re3voice::ReadFileW(p.info.dir+L"\\lipsync.r3lip",bytes,error)&&track->LoadBytes(std::move(bytes),&error)){p.lip=std::move(track);p.lipState=1;log("VOICE_PACK_LIPSYNC \"%s\" lipsync.r3lip clips=%zu",p.folderUtf8.c_str(),p.lip->ClipCount());}
            else log("VOICE_PACK_LIPSYNC \"%s\" lipsync.r3lip unusable (%s): automatic lip sync instead",p.folderUtf8.c_str(),error.c_str());}}
    return p.lipState==1?p.lip.get():nullptr;
}
static int voicePackSpeaker(const VoicePackRuntime& p,const std::string& name,const re3face::LipClip* packClip){
    if(auto it=p.info.speakers.find(name);it!=p.info.speakers.end())return it->second;
    if(packClip)return int(packClip->speaker);
    if(auto it=voiceSpeakerFixes.find(name);it!=voiceSpeakerFixes.end())return it->second;
    const auto* english=faceLipSync.Valid()?faceLipSync.Find(name.c_str()):nullptr;
    return english?int(english->speaker):-1;
}
// the worker: one thread, below normal priority, takes jobs in order; a silent clip (peak below -50 dBFS) gets no track
static void voiceAutoRun(VoiceAutoJob& job){
    LARGE_INTEGER f,a,b;QueryPerformanceFrequency(&f);QueryPerformanceCounter(&a);
    int peak=0;for(const int16_t v:job.pcm)peak=(std::max)(peak,std::abs(int(v)));
    if(peak<104){job.error="silent (peak below -50 dBFS)";job.state.store(-1,std::memory_order_release);return;}
    re3lipauto::Track t;std::string error;
    bool ok=re3lipauto::Analyze(job.pcm.data(),job.frames,job.channels,job.rate,job.speaker==0||job.speaker==7,t,&error);
    if(ok&&(!t.frameCount||t.frames.size()!=size_t(t.frameCount)*4||!std::isfinite(t.duration))){ok=false;error="malformed track";}
    if(ok){auto track=std::make_unique<re3face::LipSync>();ok=track->LoadBytes(re3voice::OneClipR3lip(job.name,job.speaker,t.frames,t.frameCount,t.duration),&error);
        if(ok){job.track=std::move(track);job.trackFrames=t.frameCount;}}
    QueryPerformanceCounter(&b);job.ms=double(b.QuadPart-a.QuadPart)*1000.0/double(f.QuadPart);
    std::vector<int16_t>().swap(job.pcm);job.error=error;
    job.state.store(ok?1:-1,std::memory_order_release);
}
static void voiceAutoThread(){
    SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_BELOW_NORMAL);
    for(;;){
        std::shared_ptr<VoiceAutoJob> job;
        {std::unique_lock<std::mutex> lock(voiceAuto->mutex);voiceAuto->wake.wait(lock,[]{return !voiceAuto->queue.empty();});job=voiceAuto->queue.front();voiceAuto->queue.pop_front();}
        try{voiceAutoRun(*job);}catch(...){job->error="exception";job->state.store(-1,std::memory_order_release);}
    }
}
// game thread: the job of a pack clip (cached, or queued now with the clip's PCM16)
static std::shared_ptr<VoiceAutoJob> voiceAutoRequest(const VoicePackRuntime& p,const std::string& name,re3voice::Prepared& prep,int speaker){
    const std::string key=p.folderUtf8+"|"+name;
    if(auto it=voiceAutoJobs.find(key);it!=voiceAutoJobs.end())return it->second;
    if(prep.pcm.empty())return nullptr;
    auto job=std::make_shared<VoiceAutoJob>();job->key=key;job->name=name;job->pack=p.folderUtf8;job->speaker=speaker;
    job->pcm=std::move(prep.pcm);job->frames=prep.frames;job->channels=prep.channels;job->rate=prep.rate;job->queuedAt=modelClockMs();
    {std::lock_guard<std::mutex> lock(voiceAuto->mutex);
        if(!voiceAuto->started){voiceAuto->started=true;std::thread(voiceAutoThread).detach();}
        voiceAuto->queue.push_back(job);}
    voiceAuto->wake.notify_one();
    voiceAutoJobs[key]=job;voiceAutoUnlogged.push_back(job);
    return job;
}
// game thread, every voice poll: one log line per finished job (the worker never writes the log)
static void voiceAutoLogFinished(){
    for(size_t i=0;i<voiceAutoUnlogged.size();){
        auto& job=voiceAutoUnlogged[i];const int state=job->state.load(std::memory_order_acquire);
        if(!state){++i;continue;}
        voiceAutoMs+=job->ms;++voiceAutoCount;
        if(voiceLog())log("VOICE_LIPSYNC_AUTO %s pack=\"%s\" speaker=%d %s frames=%u analysis=%.1fms ready_after=%.0fms (worker thread; session: %u tracks, %.0f ms)",job->name.c_str(),job->pack.c_str(),
            job->speaker,state==1?"ok":job->error.c_str(),job->trackFrames,job->ms,modelClockMs()-job->queuedAt,voiceAutoCount,voiceAutoMs);
        voiceAutoUnlogged[i]=voiceAutoUnlogged.back();voiceAutoUnlogged.pop_back();
    }
}
// Native sound object vtable 0x50A8A4: +0x18 load(channel,path), +0x1C play(channel), +0x30 isPlaying(channel),
// +0x74 load file(holder,path) -> buffer handle, +0x78 create buffer from WAV bytes(bytes,size). voice_wav.h has the RE.
static int __fastcall voiceFileHook(void* self,void*,void* holder,const char* path){
    const int pack=voicePackIndex;
    if(pack>=0&&pack<int(voicePacks.size())&&nativeVoiceCreate){
        auto& p=voicePacks[size_t(pack)];std::string name;
        try{
            name=re3voice::VoiceClipName(path);
            if(!name.empty()&&p.info.HasClip(name)){
                const bool lips=modelActive&&modelFaceEnabled;
                const re3face::LipSync* packLip=lips?voicePackLip(p):nullptr;
                const re3face::LipClip* packClip=packLip?packLip->Find(name.c_str()):nullptr;
                const int speaker=lips?voicePackSpeaker(p,name,packClip):-1;
                const bool wantPcm=lips&&!packClip&&speaker>=0&&!voiceAutoJobs.count(p.folderUtf8+"|"+name);
                std::vector<uint8_t> bytes;re3voice::Prepared prep;std::string error;const double t0=modelClockMs();
                const std::wstring file=p.info.dir+L"\\"+std::wstring(name.begin(),name.end())+L".wav";
                if(re3voice::ReadFileW(file,bytes,error)&&re3voice::PrepareClip(bytes.data(),bytes.size(),p.info.gainDb,wantPcm,prep,error)){
                    const size_t fileBytes=bytes.size();std::vector<uint8_t>().swap(bytes);const double prepareMs=modelClockMs()-t0;
                    const int handle=nativeVoiceCreate(self,prep.image.data(),unsigned(prep.image.size()));
                    if(handle!=-1){
                        VoiceServed served;strncpy_s(served.name,name.c_str(),_TRUNCATE);served.seconds=prep.seconds;served.format=prep.servedAdpcm?"ms-adpcm":"pcm16";
                        served.valid=true;served.pack=pack;served.speaker=speaker;
                        if(packClip){served.track=packLip;served.clip=packClip;served.source="pack";}
                        else if(lips&&speaker>=0){if((served.autoJob=voiceAutoRequest(p,name,prep,speaker)))served.source="auto";}   // lips start when the worker is done
                        voiceServed=served;
                        if(p.logged.insert(name).second&&voiceLog())
                            log("VOICE_PACK_CLIP %s pack=\"%s\" file=%s served=%s channels=%u rate=%u duration=%.3fs bytes=%zu gain_db=%+.1f read+convert=%.1fms",name.c_str(),p.folderUtf8.c_str(),
                                re3voice::CodecName(prep.source),served.format,prep.channels,prep.rate,prep.seconds,fileBytes,p.info.gainDb,prepareMs);
                        if(const auto* original=re3voice::FindGameClip(name.c_str())){
                            const double originalSeconds=double(original->frames)/double(original->rate);
                            if(prep.seconds>originalSeconds+0.05&&p.longer.insert(name).second&&voiceLog())
                                log("VOICE_LONGER %s pack=\"%s\" %.2fs, original %.2fs (+%.2fs): a scene that starts the next line by a timer cuts the end",name.c_str(),p.folderUtf8.c_str(),prep.seconds,originalSeconds,prep.seconds-originalSeconds);
                        }
                        return handle;
                    }
                    error="the game's WAV parser 409960 refused it";
                }
                if(voiceLog())log("VOICE_PACK_REJECTED %s pack=\"%s\": %s -> original clip",name.c_str(),p.folderUtf8.c_str(),error.c_str());
            }
        }catch(...){if(voiceLog())log("VOICE_PACK_REJECTED %s pack=\"%s\": exception -> original clip",name.c_str(),p.folderUtf8.c_str());}
    }
    return originalVoiceFile(self,holder,path);
}
static int __fastcall voiceLoadHook(void* self,void*,int channel,const char* path){
    if(channel>=0&&channel<0x15&&voiceChannels[channel].playing&&originalVoiceBusy&&originalVoiceBusy(self,channel)){
        // the native load stops and frees the line still playing on this channel (4094E0)
        const auto& old=voiceChannels[channel];
        if(voiceCutLogLines<300){++voiceCutLogLines;log("VOICE_CUT channel=%d name=%s pack=\"%s\" after=%.2fs duration=%.2fs: the next line stops it",channel,old.name,voicePackFolder(old.pack),faceClock()-old.startTime,old.seconds);}
    }
    voiceServed=VoiceServed{};
    const int result=originalVoiceLoad(self,channel,path);
    if(channel>=0&&channel<0x15){
        auto& state=voiceChannels[channel];state=VoiceChannelState{};
        if(path){
            std::string text(path,strnlen(path,1024));std::string lower=text;for(auto& c:lower)c=char(tolower((unsigned char)c));
            if(lower.find("voice")!=std::string::npos){
                const auto slash=text.find_last_of("/\\");std::string base=text.substr(slash==std::string::npos?0:slash+1);
                const auto dot=base.find('.');if(dot!=std::string::npos)base.resize(dot);
                strncpy_s(state.name,base.c_str(),_TRUNCATE);
                if(voiceServed.valid&&!_stricmp(voiceServed.name,state.name)){
                    state.pack=voiceServed.pack;state.seconds=voiceServed.seconds;state.speaker=voiceServed.speaker;state.source=voiceServed.source;
                    state.track=voiceServed.track;state.clip=voiceServed.clip;state.autoJob=voiceServed.autoJob;
                }else{
                    state.track=faceLipSync.Valid()?&faceLipSync:nullptr;state.clip=state.track?state.track->Find(state.name):nullptr;
                    state.speaker=state.clip?int(state.clip->speaker):-1;state.source=state.clip?"en":"none";
                    if(const auto* original=re3voice::FindGameClip(re3voice::Upper(state.name).c_str()))state.seconds=double(original->frames)/double(original->rate);
                }
            }
        }
    }
    voiceServed=VoiceServed{};
    return result;
}
static int __fastcall voicePlayHook(void* self,void*,int channel){
    const int result=originalVoicePlay(self,channel);
    if(channel>=0&&channel<0x15&&voiceChannels[channel].name[0]){
        auto& state=voiceChannels[channel];state.startTime=faceClock();state.started=true;state.playing=true;
        voiceAutoLogFinished();
        log("VOICE_START channel=%d name=%s track=%s speaker=%d lang=%s pack=\"%s\" duration=%.3fs lips=%s",channel,state.name,state.clip||state.autoJob?"yes":"no",state.speaker,
            state.pack>=0?voicePacks[size_t(state.pack)].language.c_str():"en",voicePackFolder(state.pack),state.seconds,state.source);
    }
    return result;
}
// The game's own poll of the voice channel (state 2 of 4272F0, every frame): the first "not playing" after a start = the
// line ended (or was stopped): VOICE_END with the time it played.
static int __fastcall voiceBusyHook(void* self,void*,int channel){
    const int result=originalVoiceBusy(self,channel);
    if(!voiceAutoUnlogged.empty())voiceAutoLogFinished();
    if(!result&&channel>=0&&channel<0x15&&voiceChannels[channel].playing){
        auto& state=voiceChannels[channel];state.playing=false;
        if(voiceEndLogLines<800){++voiceEndLogLines;const double played=faceClock()-state.startTime;
            log("VOICE_END channel=%d name=%s pack=\"%s\" played=%.2fs duration=%.2fs %s",channel,state.name,voicePackFolder(state.pack),played,state.seconds,played+0.12>=state.seconds?"whole":"stopped early");}
        else if(voiceEndLogLines==800){++voiceEndLogLines;log("VOICE_END_LOG_BUDGET 800 lines reached");}
    }
    return result;
}
static bool voiceStillPlaying(int channel){
    auto object=*reinterpret_cast<void**>(gameBase+0x1349e0);
    if(!object||*reinterpret_cast<void**>(object)!=reinterpret_cast<void*>(gameBase+0x10a8a4))return false;
    auto isPlaying=reinterpret_cast<int(__thiscall*)(void*,int)>(gameBase+0x9300);
    return isPlaying(object,channel)!=0;
}
// Installed with or without the HD models (packs need no model); RE3_MERCE.exe: the same methods 32 bytes lower (exe_map.h).
static void installVoiceHooks(){
    auto table=reinterpret_cast<void**>(gameBase+0x10a8a4);
    if(table[0x18/4]!=reinterpret_cast<void*>(gameBase+0x91c0)||table[0x1c/4]!=reinterpret_cast<void*>(gameBase+0x9240)||table[0x30/4]!=reinterpret_cast<void*>(gameBase+0x9300)){log("FACE_VOICE_HOOKS_SKIPPED sound vtable signature mismatch");return;}
    const uint8_t loadSig[]={0x81,0xec,0x00,0x01,0x00,0x00},playSig[]={0x8b,0x54,0x24,0x04,0x8b,0x01,0x52,0xff,0x50,0x4c},busySig[]={0x8b,0x44,0x24,0x04,0x85,0xc0,0x7c,0x40,0x83,0xf8,0x15};
    if(memcmp(reinterpret_cast<void*>(gameBase+0x91c0),loadSig,sizeof(loadSig))||memcmp(reinterpret_cast<void*>(gameBase+0x9240),playSig,sizeof(playSig))||memcmp(reinterpret_cast<void*>(gameBase+0x9300),busySig,sizeof(busySig))){log("FACE_VOICE_HOOKS_SKIPPED sound method signature mismatch");return;}
    // voice packs: +0x74 load file 4098A0 (push ecx; mov eax,[esp+8]; ...; mov esi,[eax+24h]) and +0x78 WAV parser 409960
    const uint8_t fileSig[]={0x51,0x8b,0x44,0x24,0x08,0x53,0x55,0x56,0x8b,0x70,0x24},createSig[]={0x55,0x8b,0xec,0x83,0xec,0x74,0x53,0x56,0x33,0xf6,0x57};
    voiceDubReady=table[0x74/4]==reinterpret_cast<void*>(gameBase+0x98a0)&&table[0x78/4]==reinterpret_cast<void*>(gameBase+0x9960)&&
        !memcmp(reinterpret_cast<void*>(gameBase+0x98a0),fileSig,sizeof(fileSig))&&!memcmp(reinterpret_cast<void*>(gameBase+0x9960),createSig,sizeof(createSig));
    originalVoiceLoad=reinterpret_cast<int(__thiscall*)(void*,int,const char*)>(table[0x18/4]);
    originalVoicePlay=reinterpret_cast<int(__thiscall*)(void*,int)>(table[0x1c/4]);
    originalVoiceBusy=reinterpret_cast<int(__thiscall*)(void*,int)>(table[0x30/4]);
    if(voiceDubReady){originalVoiceFile=reinterpret_cast<int(__thiscall*)(void*,void*,const char*)>(table[0x74/4]);nativeVoiceCreate=reinterpret_cast<int(__thiscall*)(void*,const void*,unsigned)>(table[0x78/4]);}
    DWORD protection,unused;VirtualProtect(table,0x80,PAGE_READWRITE,&protection);
    table[0x18/4]=reinterpret_cast<void*>(voiceLoadHook);table[0x1c/4]=reinterpret_cast<void*>(voicePlayHook);table[0x30/4]=reinterpret_cast<void*>(voiceBusyHook);
    if(voiceDubReady)table[0x74/4]=reinterpret_cast<void*>(voiceFileHook);
    VirtualProtect(table,0x80,protection,&unused);
    voiceHooksReady=true;
    log("VOICE_HOOKS_INSTALLED exe=%s packs=%zu chosen=\"%s\" serving=%s",re3exe::gRunning==re3exe::Exe::Merce?"RE3_MERCE":"ResidentEvil3",voicePacks.size(),voicePackFolder(voicePackIndex),
        voiceDubReady?"ready (+74 4098A0 / +78 409960 verified)":"UNAVAILABLE: +74/+78 signature mismatch, original voices only");
}
struct FaceActorRecord{re3face::ActorFace face;re3model::Vec3 eyeWorld{};double eyeTime=-1;bool lipActive=false;};
// ---------------------------------------------------------------- per-actor state
// Keyed by the native actor object. A slot that changes model (enemy slots are reused) or that was not
// prepared for a while starts over; the smoothers also restart by themselves after a >3 frame gap.
struct ActorRuntime{
    uint8_t modelId=0xff;std::string asset;uint32_t lastSerial=0;
    re3motion::Smoother motion;re3motion::JointSmoother joints;FaceActorRecord face;
    // v12 enemies: wounds of the player's shots, the parts in the native damage-red state and their per-vertex red
    std::vector<re3wound::Wound> wounds;uint32_t damagedParts=0;std::vector<uint32_t> damageTint;
    re3handik::State handIk;   // fix 2026-10-25b: player left-hand pose rows (hand-ik.txt)
    uint32_t dropSerial=0;float drop=0;   // fix 2026-10-25c: Western Custom aim, arms lowered (0..1)
    float damageBone[32][3]{};            // GPU path: damage red per bone (same parts as damageTint)
    uint32_t detachedParts=0;             // round models-2026-11-02: parts latched as torn off on their own matrix (crawler legs)
    // kit parts on the CPU path: the damage red per part vertex (the GPU path tints by bone), from the native colours
    uint32_t damageColour[32]{};std::vector<uint32_t> kitTint[3];const void* kitTintAsset[3]{};uint32_t kitTintParts[3]{};
    // blood round 2026-11-07: the actor's native light on a surface facing the camera (sprays) and facing up (its pool)
    uint32_t bloodLightView=0xff808080u,bloodLightUp=0xff808080u;
    re3model::NativeLighting nativeLight;bool nativeLightKnown=false;   // fx 2026-11-11e: the whole native light of its last build (the slime at Nemesis' hand)
};
static std::unordered_map<void*,ActorRuntime> actorRuntime;
// Per-visit storage, including enemies outside the current camera and kit
// meshes. Only scan on insertion or a live reduction. There are no cached
// actor pointers or counters to invalidate on slot reuse or model changes.
static int woundRoomLimit=re3wound::kDefaultRoomLimit;
static uint64_t woundOrder=0;
static size_t woundSubmitted=0;
static size_t trimRoomWounds(){
    size_t count=0;
    for(const auto& kv:actorRuntime)count+=kv.second.wounds.size();
    const size_t keep=modelWoundsEnabled?size_t(woundRoomLimit):0u;
    while(count>keep){
        std::vector<re3wound::Wound>* oldest=nullptr;
        for(auto& kv:actorRuntime){
            auto& list=kv.second.wounds;
            if(!list.empty()&&(!oldest||list.front().order<oldest->front().order))oldest=&list;
        }
        oldest->erase(oldest->begin());
        --count;
    }
    return count;
}
static void setRoomWoundLimit(int n){
    woundRoomLimit=re3wound::roomLimit(n);
    const auto kept=trimRoomWounds();
    log("MODEL_WOUND_BUDGET room_limit=%d kept=%zu",woundRoomLimit,kept);
}
static void storeRoomWound(ActorRuntime& actor,re3wound::Wound&& patch){
    if(!modelWoundsEnabled||!woundRoomLimit)return;
    patch.order=++woundOrder;
    actor.wounds.push_back(std::move(patch));
    trimRoomWounds();
}
static re3wound::Window roomWoundWindow(const ActorRuntime& actor){
    const size_t limit=modelWoundsEnabled?size_t(woundRoomLimit):0u;
    const size_t n=(std::min)(actor.wounds.size(),limit-(std::min)(limit,woundSubmitted));
    woundSubmitted+=n;
    return {actor.wounds,n};
}
static ActorRuntime& actorState(void* actor,uint8_t modelId,const std::string& asset,uint32_t serial){
    if(actorRuntime.size()>64)for(auto it=actorRuntime.begin();it!=actorRuntime.end();)if(serial-it->second.lastSerial>600)it=actorRuntime.erase(it);else ++it;
    auto& state=actorRuntime[actor];
    if(state.modelId!=modelId||state.asset!=asset){state=ActorRuntime{};state.modelId=modelId;state.asset=asset;}
    state.lastSerial=serial;return state;
}
// ---------------------------------------------------------------- character table
// model-pack/actors.txt adds whole-body replacements beyond the built-in Jill (player, costume 0) and Dario (EM54):
//   enemy  <EM id hex> -         <asset> <speaker|-> <geometry parts>
//   player <PL id hex> <costume|-> <asset> <speaker|-> <geometry parts>      (player id = actor+0x4A, 8 = Carlos)
// speaker: lip-sync speaker id in lipsync.r3lip (0 Jill, 1 Dario, 2 Brad, 3 Carlos, 4 Nikolai, 5 Mikhail; '-' none).
// geometry parts: native parts that carry surface; if one of them is hidden (blown-off head and similar) the
// actor stays native for that frame.
// Optional key=value fields after the parts:
//   bones=11            native skeleton size (15 default; the 11-bone zombies have no hand/foot bones; 1 = a rigid
//                       one-part creature such as the EM26 baby spider)
//   sig=P:V/T/Q,...     required part meshes (vertex/triangle/quad counts of the native 24-byte mesh object at
//                       part+8); zombie EMDs swap clothes/heads from section 13, only the listed look matches
//   weapon15=<asset>    part 15 is a hand+weapon replacement of hand part 4 (NPC handgun/rifle): when it is
//                       shown, the HD hand stays and <asset> (weapon only, hand-local) is drawn on it
//   weaponmesh=V/T/Q    counts of that hand+weapon mesh (file part 15): the engine draws the weapon by swapping
//                       the mesh objects of parts 4 and 15, so part 4 carrying these counts also means weapon15
//   weapons=<prefix>    player weapon meshes <prefix><weapon id hex> on hand bone 4 (model-pack/weapons.txt wins)
//   torso15=<group>     enemy part 15 is a spare torso (EM17): drawn by the HD body with the upper texture var-<group>
//   head=<part|->       head part for the blown-off-head stump (1 default; '-' none, a hidden head stays native)
//   extra<N>=<asset>    rigid HD mesh for the part N past the skeleton (Nemesis rocket launcher 17), drawn with
//                       that part's own native matrix while it is visible
//   keep=<N,...>        parts past the skeleton that stay native next to the HD body (Nemesis tentacles)
//   overlay=<asset>     extra HD mesh worn over the body (v10: Jill's harness PL01/EM5F), bound to the skinned body by the
//                       asset's wrap.r3wrap; a missing or mismatched overlay is skipped, the body still draws
//   headless=<asset>    player decapitated by a Hunter (head part 1 hidden and red): the body is drawn with <asset>, the
//                       same skeleton and vertex count without the head and with a neck stump (built-in Jill:
//                       jill-standard-headless)
//   blown<N>=<group>    part N in the native blown-off state (render 0x20, kept while hidden: the EM35 rocket launcher
//                       after the R30D cutscene) -> the body wears var-<group>.png (torn coat)
//   cut=<N,...>         skeleton parts the body pack can lose (its parts.txt hides/shows materials; EM36 acid in R509,
//                       EM38 death in R50D): hidden, falling off (flags 2|8) or shattering (render 0x20, drawn native) they
//                       keep the actor HD; extra<N>= of such a part = its HD piece while it falls
//   partscale=1         hidden non-geometry parts lose their HD triangles too (EM3E rescue helicopter, R50E: it grows from
//                       scale 0 to 4096 with skids and tail rotor hidden while flying in; scales go to the bones as for
//                       every enemy part)
// Visible parts past the skeleton that are not handled (gore pieces, unknown attachments) keep an enemy native.
struct PartSignature{uint8_t part=0;uint32_t vertices=0;uint16_t triangles=0,quads=0;};
struct ActorRule{bool player=false,anyCostume=false;uint8_t modelId=0;uint32_t costume=0;std::string asset;int speaker=-1;uint32_t geometry=0;unsigned bones=15;
    std::vector<PartSignature> signature;std::string weapon15,weapons,torso15,overlay,headless,blownGroup;bool hasWeaponMesh=false;PartSignature weaponMesh;
    int headPart=1,blownPart=-1;std::map<unsigned,std::string> extraParts;uint64_t keepNative=0;uint32_t cutParts=0;bool partScale=false;};
static std::vector<ActorRule> modelActorRules;
static bool modelCharactersAllRooms=true;

#include "model_jill_wardrobe.h"
#include "model_story_parts.h"

static void loadActorRules(){
    modelActorRules.clear();std::ifstream in(root+"/model-pack/actors.txt");std::string line;unsigned number=0;
    while(std::getline(in,line)){
        ++number;const auto hash=line.find('#');if(hash!=std::string::npos)line.resize(hash);
        std::istringstream fields(line);std::string kind,model,costume,asset,speaker,parts;
        if(!(fields>>kind))continue;
        ActorRule rule;bool ok=(kind=="enemy"||kind=="player")&&(fields>>model>>costume>>asset>>speaker>>parts);
        if(ok){
            rule.player=kind=="player";char* end=nullptr;const unsigned long id=strtoul(model.c_str(),&end,16);ok=*end==0&&id<256;rule.modelId=uint8_t(id);
            if(rule.player){if(costume=="-")rule.anyCostume=true;else{rule.costume=uint32_t(strtoul(costume.c_str(),&end,10));ok=ok&&*end==0;}}
            rule.asset=asset;ok=ok&&!asset.empty()&&asset.find_first_of("/\\.")==std::string::npos;
            if(speaker!="-"){rule.speaker=int(strtol(speaker.c_str(),&end,10));ok=ok&&*end==0&&rule.speaker>=0&&rule.speaker<16;}
            std::string option;
            while(ok&&(fields>>option)){
                const auto equal=option.find('=');if(equal==std::string::npos){ok=false;break;}
                const std::string key=option.substr(0,equal),value=option.substr(equal+1);
                if(key=="bones"){rule.bones=unsigned(strtoul(value.c_str(),&end,10));ok=*end==0&&rule.bones>=1&&rule.bones<=32;}
                else if(key=="partscale"){ok=value=="0"||value=="1";rule.partScale=value=="1";}
                else if(key=="head"){if(value=="-")rule.headPart=-1;else{rule.headPart=int(strtol(value.c_str(),&end,10));ok=*end==0&&rule.headPart>=0&&rule.headPart<32;}}
                else if(key.compare(0,5,"extra")==0&&key.size()>5){const unsigned part=unsigned(strtoul(key.c_str()+5,&end,10));
                    ok=*end==0&&part<64&&!value.empty()&&value.find_first_of("/\\.")==std::string::npos;if(ok)rule.extraParts[part]=value;}
                else if(key=="keep"){std::istringstream list(value);std::string item;
                    while(ok&&std::getline(list,item,',')){const unsigned long part=strtoul(item.c_str(),&end,10);ok=*end==0&&part<64;if(ok)rule.keepNative|=1ull<<part;}}
                else if(key=="cut"){std::istringstream list(value);std::string item;ok=!value.empty()&&value.back()!=',';
                    while(ok&&std::getline(list,item,',')){const unsigned long part=strtoul(item.c_str(),&end,10);ok=!item.empty()&&*end==0&&part<32;if(ok)rule.cutParts|=1u<<part;}}
                else if(key=="weapon15"){rule.weapon15=value;ok=!value.empty()&&value.find_first_of("/\\.")==std::string::npos;}
                else if(key=="weapons"){rule.weapons=value;ok=!value.empty()&&value.find_first_of("/\\.")==std::string::npos;}
                // enemy extra part 15 that is a whole spare torso (EM17: shirt open over a torn chest): HD upper texture var-<group>.png
                else if(key=="torso15"){rule.torso15=value;ok=!value.empty()&&value.find_first_of("/\\.")==std::string::npos;}
                else if(key=="overlay"){rule.overlay=value;ok=!value.empty()&&value.find_first_of("/\\.")==std::string::npos;}
                else if(key=="headless"){rule.headless=value;ok=!value.empty()&&value.find_first_of("/\\.")==std::string::npos;}
                else if(key.compare(0,5,"blown")==0&&key.size()>5){rule.blownPart=int(strtoul(key.c_str()+5,&end,10));rule.blownGroup=value;
                    ok=*end==0&&rule.blownPart>=0&&rule.blownPart<64&&!value.empty()&&value.find_first_of("/\\.")==std::string::npos;}
                else if(key=="weaponmesh"){unsigned v=0,t=0,q=0;
                    ok=sscanf_s(value.c_str(),"%u/%u/%u",&v,&t,&q)==3&&v<65536&&t<65536&&q<65536;
                    rule.hasWeaponMesh=ok;rule.weaponMesh.part=4;rule.weaponMesh.vertices=v;rule.weaponMesh.triangles=uint16_t(t);rule.weaponMesh.quads=uint16_t(q);}
                else if(key=="sig"){
                    std::istringstream list(value);std::string item;
                    while(ok&&std::getline(list,item,',')){
                        PartSignature s;unsigned p=0,v=0,t=0,q=0;
                        ok=sscanf_s(item.c_str(),"%u:%u/%u/%u",&p,&v,&t,&q)==4&&p<32&&v<65536&&t<65536&&q<65536;
                        s.part=uint8_t(p);s.vertices=v;s.triangles=uint16_t(t);s.quads=uint16_t(q);if(ok)rule.signature.push_back(s);
                    }
                }else ok=false;
            }
            std::istringstream list(parts);std::string item;
            while(ok&&std::getline(list,item,',')){const long part=strtol(item.c_str(),&end,10);ok=*end==0&&part>=0&&part<long(rule.bones);if(ok)rule.geometry|=1u<<part;}
            ok=ok&&rule.geometry;
            if(ok&&!rule.player&&rule.modelId==0x54)ok=false; // Dario is built in
            if(ok&&rule.player&&rule.modelId==0&&(rule.anyCostume||rule.costume==0))ok=false; // standard Jill is built in
        }
        if(!ok){log("MODEL_ACTOR_RULE_INVALID line=%u",number);continue;}
        modelActorRules.push_back(rule);
        log("MODEL_ACTOR_RULE %s %02x costume=%u asset=%s speaker=%d geometry=%04x bones=%u signature=%zu weapon15=%s weaponmesh=%u/%u/%u weapons=%s torso15=%s head=%d extra=%zu keep=%llx overlay=%s headless=%s blown=%d:%s cut=%x",rule.player?"player":"enemy",rule.modelId,rule.costume,rule.asset.c_str(),rule.speaker,rule.geometry,rule.bones,rule.signature.size(),rule.weapon15.c_str(),rule.weaponMesh.vertices,rule.weaponMesh.triangles,rule.weaponMesh.quads,rule.weapons.c_str(),rule.torso15.c_str(),rule.headPart,rule.extraParts.size(),(unsigned long long)rule.keepNative,rule.overlay.c_str(),rule.headless.c_str(),rule.blownPart,rule.blownGroup.c_str(),rule.cutParts);
    }
}
// Vertex/triangle/quad counts of a part's native mesh object (24 bytes: vertex, normal, count, triangle and quad
// references, then u16 triangle and quad counts, the MD2 object layout of the file). The file's u32 vertex count
// is zero above 16 bits; the engine keeps its own value in the upper half at runtime (seen in the October 2026
// log: 38 vertices read as 0x000D0026), so only the low half is the count.
static bool partMeshCounts(const re3bridge::PartSnapshot& part,uint32_t& vertices,uint16_t& triangles,uint16_t& quads){
    if(!part.runtimeMesh||!re3bridge::detail::Accessible(part.runtimeMesh,24))return false;
    vertices=re3bridge::detail::Read<uint16_t>(part.runtimeMesh,8);triangles=re3bridge::detail::Read<uint16_t>(part.runtimeMesh,20);quads=re3bridge::detail::Read<uint16_t>(part.runtimeMesh,22);
    return true;
}
static std::string partSignatureText(const re3bridge::ActorContext& context){
    std::string text;char item[48];
    for(size_t i=0;i<context.bones.size()&&i<32;++i){uint32_t v=0;uint16_t t=0,q=0;
        if(partMeshCounts(context.bones[i],v,t,q))sprintf_s(item,"%s%zu:%u/%u/%u",text.empty()?"":",",i,v,t,q);else sprintf_s(item,"%s%zu:?",text.empty()?"":",",i);
        text+=item;}
    return text;
}
static bool signatureMatches(const ActorRule& rule,const re3bridge::ActorContext& context){
    for(const auto& s:rule.signature){uint32_t v=0;uint16_t t=0,q=0;
        if(s.part>=context.bones.size()||!partMeshCounts(context.bones[s.part],v,t,q)||v!=s.vertices||t!=s.triangles||q!=s.quads)return false;}
    return true;
}
// Evidence for zombie looks and gore states: every change of a part's flags, render attributes or mesh object
// on an enemy of actors.txt (head blow-off and similar), capped; diagnostic runs also dump the actor and part
// records once per actor and room.
static void logEnemyPartStates(const re3bridge::ActorContext& context){
    if(context.isPlayer)return;
    if(std::none_of(modelActorRules.begin(),modelActorRules.end(),[&](const ActorRule& r){return !r.player&&r.modelId==context.modelId;}))return;
    struct PartState{uint32_t flags=0;uint16_t render=0;void* mesh=nullptr;int16_t scale[3]{};};
    static std::unordered_map<void*,std::pair<uint8_t,std::vector<PartState>>> previous;static unsigned lines=0;
    if(previous.size()>256)previous.clear();
    auto& entry=previous[context.actor];const bool fresh=entry.first!=context.modelId||entry.second.size()!=context.bones.size();
    if(fresh){entry.first=context.modelId;entry.second.assign(context.bones.size(),PartState{});}
    for(size_t i=0;i<context.bones.size();++i){const auto& b=context.bones[i];auto& old=entry.second[i];
        const bool changed=old.flags!=b.flags||old.render!=b.renderAttributes||old.mesh!=b.runtimeMesh||std::memcmp(old.scale,b.scale,sizeof(old.scale));
        if(changed&&!fresh&&lines<3000){++lines;uint32_t v=0;uint16_t t=0,q=0;partMeshCounts(b,v,t,q);
            log("MODEL_PART_STATE actor=%p model=%02x part=%zu flags=%x->%x render=%x->%x mesh=%p->%p counts=%u/%u/%u scale=%d,%d,%d->%d,%d,%d visible=%u room=%u%02x",
                context.actor,context.modelId,i,old.flags,b.flags,old.render,b.renderAttributes,old.mesh,b.runtimeMesh,v,t,q,old.scale[0],old.scale[1],old.scale[2],b.scale[0],b.scale[1],b.scale[2],b.visible,
                *(uint16_t*)(gameBase+0x661fa6),*(uint16_t*)(gameBase+0x661fa8));}
        old.flags=b.flags;old.render=b.renderAttributes;old.mesh=b.runtimeMesh;std::memcpy(old.scale,b.scale,sizeof(old.scale));
    }
    static bool diagnostics=GetPrivateProfileIntA("pilot","debug_warp",0,(root+"\\pilot.ini").c_str())!=0;static unsigned actorDumps=0;
    if(!diagnostics||actorDumps>=96)return;
    char key[64];sprintf_s(key,"dump:%p:%u:%u",context.actor,*(uint16_t*)(gameBase+0x661fa6),*(uint16_t*)(gameBase+0x661fa8));
    if(modelObserved.insert(key).second&&re3bridge::detail::Accessible(context.actor,0x200)){++actorDumps;
        auto hex=[](const void* data,size_t size){static const char* digits="0123456789abcdef";std::string text;text.reserve(size*2);for(size_t k=0;k<size;++k){const auto c=static_cast<const uint8_t*>(data)[k];text+=digits[c>>4];text+=digits[c&15];}return text;};
        log("MODEL_ACTOR_DUMP actor=%p model=%02x parts=%u room=%u%02x bytes=%s",context.actor,context.modelId,context.partCount,*(uint16_t*)(gameBase+0x661fa6),*(uint16_t*)(gameBase+0x661fa8),hex(context.actor,0x200).c_str());
        for(size_t i=0;i<context.bones.size();++i)log("MODEL_PART_DUMP actor=%p part=%zu bytes=%s mesh=%s",context.actor,i,hex(context.bones[i].nativePart,re3bridge::kPartStride).c_str(),
            context.bones[i].runtimeMesh&&re3bridge::detail::Accessible(context.bones[i].runtimeMesh,24)?hex(context.bones[i].runtimeMesh,24).c_str():"-");
    }
}
// ---------------------------------------------------------------- zombie looks (model-pack/looks.txt)
//   look <model hex> <slot> <triangle key> <quad key> <record> <group|-|!> <region> [body=<asset>]
// Every main (section 14) and swap (section 13) mesh record of the zombie EMDs, written by
// models/characters/variants/make_looks.py. The engine dresses each zombie from these records part by part (the
// swap records of EM1E/EM16 have the main vertex counts, only other UVs, so counts cannot tell them apart). The
// key of a part is (mesh object pointer - triangle pointer, mesh object pointer - quad pointer) = the record's
// index*24 minus its file offsets, the same wherever the EMD was loaded. group '-' = main (base texture), '!' = a
// record without an HD counterpart yet (the actor stays native), else var-<group>.png of the asset paints
// <region>. Two records of one file may share a key (EM13/EM18 first swap part): the one whose group other parts
// of the actor also use wins, else the main one. body=<asset>: the record belongs to another HD body with the same
// skeleton (the women of EM19/EM1D/EM1F are the EM1C body); an actor switches body only when every part names
// the same one, mixed bodies stay native.
struct LookRecord{uint8_t slot=0;std::string record,group,region,body;};
static std::unordered_map<uint8_t,std::unordered_map<int64_t,std::vector<LookRecord>>> modelLooks;
// Player weapons (model-pack/weapons.txt, v9): weapon <player model hex> <weapon id hex> <asset|-> [aux22=<asset>] [hide22]
// <asset> is the weapon-only mesh on hand bone 4; aux22 an HD mesh for the PLW's second mesh, actor part 22 (gatling
// barrels, mine-thrower front, the whole M37 of the lever spin), drawn with part 22's own motion relative to the hand;
// hide22 hides that native part (grenade-launcher barrel, which the HD weapon already carries). Ids not in the table
// keep the earlier rules (Jill: knife/M92F/M4A1/native weapons, Carlos: actors.txt weapons= prefix).
struct WeaponEntry{std::string main,aux22;bool hide22=false;};
static std::map<uint16_t,WeaponEntry> modelWeapons;
// Round glock18c: item <player model hex> <inventory item hex> <asset|-> [aux22=..] [hide22] -- the equipped inventory item
// (A623E4+129) picks the HD weapon when the native weapon id is only an alias (Glock 18C items 53/54 load as M92F 03).
static std::map<uint16_t,WeaponEntry> modelItemWeapons;
// Fix 2026-10-24, per HD weapon asset (player main or NPC weapon15), hand-4 frame:
//   muzzle <asset> dx dy dz [px py pz]   native muzzle effects move by d (HD muzzle - native muzzle), casing/port
//                                        effects by p (the shift this asset got relative to the accepted casings)
//   support <asset> fx fy fz px py pz    the left hand's palm point p (left-hand local) reaches foregrip f (ReachForegrip)
//   move22 <aux asset> dx dy dz          the aux22 piece (gatling barrels) moves by d in the hand frame with its weapon
struct WeaponFit{bool muzzle=false,support=false,move22=false;float shift[3]{},port[3]{},foregrip[3]{},palm[3]{},hand22[3]{};};
static std::map<std::string,WeaponFit> modelWeaponFits;
static std::vector<re3handik::Row> modelHandIk;   // fix 2026-10-25b: model-pack/hand-ik.txt (model_hand_ik.h)
// hand matrix (part 4 +0x40, the pointer the gun routines pass to 43D370) -> shifts of the HD weapon drawn on it
struct MuzzleHand{jillpose::Display display;float shift[3],port[3];uint32_t serial;bool dropped;float drop[9],pivot[3];re3model::Matrix3x4 hand;};
static std::unordered_map<const void*,MuzzleHand> muzzleHands;
static void loadWeapons(){
    modelWeapons.clear();modelItemWeapons.clear();modelWeaponFits.clear();std::ifstream in(root+"/model-pack/weapons.txt");std::string line;unsigned number=0;
    while(std::getline(in,line)){
        ++number;const auto hash=line.find('#');if(hash!=std::string::npos)line.resize(hash);
        std::istringstream fields(line);std::string kind,model,weapon,main,option;if(!(fields>>kind))continue;
        if(kind=="muzzle"||kind=="support"||kind=="move22"){
            std::string asset;float v[6]{};unsigned n=0;bool ok=bool(fields>>asset)&&!asset.empty()&&asset.find_first_of("/\\.")==std::string::npos;
            while(ok&&n<6&&(fields>>v[n]))++n;
            std::string extra;ok=ok&&!(fields>>extra);
            ok=ok&&std::all_of(v,v+6,[](float x){return std::isfinite(x)&&std::fabs(x)<4000.f;})&&(kind=="muzzle"?(n==3||n==6):kind=="move22"?n==3:n==6);
            if(!ok){log("MODEL_WEAPON_RULE_INVALID line=%u",number);continue;}
            auto& fit=modelWeaponFits[asset];
            if(kind=="muzzle"){fit.muzzle=true;std::copy(v,v+3,fit.shift);std::copy(v+3,v+6,fit.port);}
            else if(kind=="move22"){fit.move22=true;std::copy(v,v+3,fit.hand22);}
            else{fit.support=true;std::copy(v,v+3,fit.foregrip);std::copy(v+3,v+6,fit.palm);}
            continue;
        }
        char* end=nullptr;bool ok=(kind=="weapon"||kind=="item")&&(fields>>model>>weapon>>main);WeaponEntry entry;unsigned long m=0,w=0;
        if(ok){m=strtoul(model.c_str(),&end,16);ok=*end==0&&m<256;w=strtoul(weapon.c_str(),&end,16);ok=ok&&*end==0&&w<256;}
        auto safe=[](const std::string& v){return !v.empty()&&v.find_first_of("/\\.")==std::string::npos;};
        if(ok){if(main!="-"){ok=safe(main);entry.main=main;}}
        while(ok&&(fields>>option)){if(option=="hide22")entry.hide22=true;else if(option.compare(0,6,"aux22=")==0){entry.aux22=option.substr(6);ok=safe(entry.aux22);}else ok=false;}
        if(!ok){log("MODEL_WEAPON_RULE_INVALID line=%u",number);continue;}
        (kind=="item"?modelItemWeapons:modelWeapons)[uint16_t((m<<8)|w)]=entry;
    }
    log("MODEL_WEAPON_TABLE entries=%zu items=%zu fits=%zu",modelWeapons.size(),modelItemWeapons.size(),modelWeaponFits.size());
}
static void loadLooks(){
    modelLooks.clear();std::ifstream in(root+"/model-pack/looks.txt");std::string line;unsigned count=0,bad=0;
    while(std::getline(in,line)){
        const auto hash=line.find('#');if(hash!=std::string::npos)line.resize(hash);
        std::istringstream fields(line);std::string kind,model;unsigned slot=0;long long tri=0,quad=0;LookRecord r;
        if(!(fields>>kind))continue;
        if(kind!="look"||!(fields>>model>>slot>>tri>>quad>>r.record>>r.group>>r.region)||slot>=32){++bad;continue;}
        std::string option;if(fields>>option){if(option.compare(0,5,"body=")||option.size()<6||option.find_first_of("/\\.")!=std::string::npos){++bad;continue;}r.body=option.substr(5);}
        char* end=nullptr;const unsigned long id=strtoul(model.c_str(),&end,16);if(*end||id>255){++bad;continue;}
        r.slot=uint8_t(slot);modelLooks[uint8_t(id)][(int64_t(int32_t(tri))<<32)|uint32_t(int32_t(quad))].push_back(r);++count;
    }
    if(count||bad)log("MODEL_LOOKS records=%u models=%zu invalid_lines=%u",count,modelLooks.size(),bad);
}
// ---------------------------------------------------------------- zombie kit (model-pack/kit.txt, round models-2026-11-02)
//   part <body> <region> <native-group|-> <part-asset> [w=<weight>]
// Per actor and region (upper, lower, head) of an HD body with regions.txt: the region's materials of <body> are replaced by
// <part-asset>, its own pack skinned to the same native skeleton (same bone count, inverse binds equal to the body's within
// 1e-3 relative), drawn with the actor's bones. <native-group>: '-' = the region shows the native main look, else the
// looks.txt group the region resolves to (ResolvedLook::regionGroup, composites a+b literally). Several rows of one
// (body, region, group): one is picked per actor by a stable hash of room, actor slot, body and region, weighted by w=
// (default 1, 1..1000). No file or no matching row: the body draws exactly as before. See runtime\MODELS-2026-11-02-RUNTIME.ru.txt.
// <part-asset> 'body' (reserved): the body's own region as before (var texture or base albedo) is one of the weighted choices.
// pair=<tag> ([a-z0-9_-], 1..32): parts of one donor stay together. Regions resolve upper, lower, head; once a region picked a
// row tagged T, a later region whose candidate rows include T-tagged rows picks only among those (same weights and hash).
// Round models-2026-11-03 (anti-repeat, user D6 "the same head five times in a room"): identity of a row = the look it shows,
// the same look on several bodies counts once: the part-asset name without its "kit-<em>-" prefix and without a variant
// suffix from the first "--" (kit-em16-head-young, kit-em10-head-young--blood2 are both "head-young"); a `body` row =
// "<body>-<region>-<group>". See resolveKit below.
struct KitRow{std::string asset,pair,identity;unsigned weight=1;};
static std::unordered_map<std::string,std::vector<KitRow>> modelKit;   // "<body>|<region 0..2>|<group or ->"
static std::unordered_set<std::string> modelKitAssets;                // every part pack named in kit.txt (room eviction)
static const char* const kitRegionName[3]={"upper","lower","head"};
// Orchestrator addition (3 Nov): then an optional variant suffix from the first "--" goes too: kit-em18-head-young--flay,
// kit-em16-head-young and kit-em10-head-young--blood2 are all "head-young" (the same face with other blood or skin).
static std::string kitIdentity(const std::string& body,unsigned region,const std::string& group,const std::string& asset){
    if(asset=="body")return body+"-"+kitRegionName[region]+"-"+group;   // no variant cut here (group '-' gives "...-head--")
    std::string name=asset;
    if(!asset.compare(0,4,"kit-")){
        const size_t dash=asset.find('-',4);
        // "kit-" + "em" + hex digits + "-": the body tag goes; other names keep everything after "kit-"
        if(dash!=std::string::npos&&dash>6&&dash+1<asset.size()&&(asset[4]=='e'||asset[4]=='E')&&(asset[5]=='m'||asset[5]=='M')&&
            asset.find_first_not_of("0123456789abcdefABCDEF",6)==dash)name=asset.substr(dash+1);
        else name=asset.substr(4);
    }
    const size_t variant=name.find("--");
    if(variant!=std::string::npos&&variant>0)name.resize(variant);
    return name;
}
static void kitPicksForget();
static void loadKit(){
    kitPicksForget();   // cached picks point into the old table
    modelKit.clear();modelKitAssets.clear();std::ifstream in(root+"/model-pack/kit.txt");if(!in)return;std::string line;unsigned number=0,rows=0,bad=0;std::unordered_set<std::string> bodies,assets;
    auto safe=[](const std::string& v){return !v.empty()&&v.size()<=64&&v.find_first_of("/\\.")==std::string::npos;};
    while(std::getline(in,line)){
        ++number;const auto hash=line.find('#');if(hash!=std::string::npos)line.resize(hash);
        std::istringstream fields(line);std::string kind,body,region,group,asset,option;if(!(fields>>kind))continue;
        bool ok=kind=="part"&&(fields>>body>>region>>group>>asset)&&safe(body)&&safe(asset)&&!group.empty()&&group.size()<=96&&group.find_first_of("/\\.")==std::string::npos;
        const int r=region=="upper"?0:region=="lower"?1:region=="head"?2:-1;ok=ok&&r>=0;KitRow row;row.asset=asset;
        while(ok&&(fields>>option)){char* end=nullptr;
            if(option.compare(0,2,"w=")==0){const unsigned long w=strtoul(option.c_str()+2,&end,10);ok=option.size()>2&&*end==0&&w>=1&&w<=1000;row.weight=unsigned(w);}
            else if(option.compare(0,5,"pair=")==0){row.pair=option.substr(5);ok=!row.pair.empty()&&row.pair.size()<=32&&row.pair.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_-")==std::string::npos;}
            else ok=false;}
        if(!ok){++bad;log("MODEL_KIT_RULE_INVALID line=%u",number);continue;}
        row.identity=kitIdentity(body,unsigned(r),group,asset);
        modelKit[body+"|"+char('0'+r)+"|"+group].push_back(row);++rows;bodies.insert(body);if(asset!="body"){assets.insert(asset);modelKitAssets.insert(asset);}
    }
    log("MODEL_KIT_TABLE rows=%u bodies=%zu parts=%zu invalid=%u",rows,bodies.size(),assets.size(),bad);
}
static bool partLookKey(const re3bridge::PartSnapshot& part,int64_t& key){
    if(!part.runtimeMesh||!re3bridge::detail::Accessible(part.runtimeMesh,24))return false;
    const uint32_t object=uint32_t(reinterpret_cast<uintptr_t>(part.runtimeMesh));
    const uint32_t triangles=re3bridge::detail::Read<uint32_t>(part.runtimeMesh,12),quads=re3bridge::detail::Read<uint32_t>(part.runtimeMesh,16);
    key=(int64_t(int32_t(object-triangles))<<32)|uint32_t(object-quads);return true;
}
struct ResolvedLook{bool valid=false;std::string text,regionGroup[3],body;};
static ResolvedLook modelLastLook;
static bool resolveLook(const ActorRule& rule,const re3bridge::ActorContext& context,const std::unordered_map<int64_t,std::vector<LookRecord>>& table,ResolvedLook& out){
    out=ResolvedLook{};const LookRecord* chosen[32]{};std::vector<const std::vector<LookRecord>*> candidates(rule.bones,nullptr);
    for(unsigned slot=0;slot<rule.bones&&slot<context.bones.size();++slot){
        if(!((rule.geometry>>slot)&1u))continue;
        int64_t key=0;if(!partLookKey(context.bones[slot],key))return false;
        auto hit=table.find(key);const std::vector<LookRecord>* list=hit==table.end()?nullptr:&hit->second;
        bool slotMatch=false;if(list)for(const auto& r:*list)slotMatch|=r.slot==slot;
        if(!slotMatch){char note[96];sprintf_s(note,"look-unknown:%02x:%u:%lld",context.modelId,slot,key);
            if(modelObserved.size()<4000&&modelObserved.insert(note).second)log("MODEL_LOOK_UNKNOWN model=%02x slot=%u key=%d/%d",context.modelId,slot,int32_t(key>>32),int32_t(uint32_t(key)));
            return false;}
        candidates[slot]=list;
    }
    // unambiguous records first, then ambiguous keys by the groups the other parts use
    std::unordered_set<std::string> groups;
    for(unsigned slot=0;slot<candidates.size();++slot)if(candidates[slot]){unsigned n=0;const LookRecord* only=nullptr;
        for(const auto& r:*candidates[slot])if(r.slot==slot){++n;only=&r;}
        if(n==1){chosen[slot]=only;if(only->group!="-")groups.insert(only->group);}}
    for(unsigned slot=0;slot<candidates.size();++slot)if(candidates[slot]&&!chosen[slot]){const LookRecord* main=nullptr;
        for(const auto& r:*candidates[slot])if(r.slot==slot){if(r.group=="-")main=&r;else if(groups.count(r.group))chosen[slot]=&r;}
        if(!chosen[slot])for(const auto& r:*candidates[slot])if(r.slot==slot){chosen[slot]=main?main:&r;break;}}
    bool supported=true;unsigned withBody=0,parts=0;
    for(unsigned slot=0;slot<candidates.size();++slot)if(chosen[slot]){++parts;const auto& r=*chosen[slot];
        if(!r.body.empty()){if(out.body.empty())out.body=r.body;if(out.body==r.body)++withBody;}
        if(!out.text.empty())out.text+=",";out.text+=r.record;
        if(r.group=="!"){supported=false;continue;}
        if(r.group=="-")continue;
        const int region=r.region=="upper"?0:r.region=="lower"?1:r.region=="head"?2:-1;
        if(region<0)continue;
        // several sets on one region (EM13 boots with the patterned skirt): sorted "a+b" names the composite
        // var-a+b.png (variants/make_combos.py); prepareModelActor falls back to the first set without it
        auto& names=out.regionGroup[region];std::vector<std::string> list;
        for(size_t start=0;!names.empty()&&start<=names.size();){const size_t plus=names.find('+',start);list.push_back(names.substr(start,plus==std::string::npos?std::string::npos:plus-start));if(plus==std::string::npos)break;start=plus+1;}
        if(std::find(list.begin(),list.end(),r.group)==list.end()){list.push_back(r.group);std::sort(list.begin(),list.end());
            names.clear();for(const auto& n:list){if(!names.empty())names+="+";names+=n;}}
    }
    if(!supported){if(modelObserved.size()<4000&&modelObserved.insert("look-native:"+out.text).second)log("MODEL_LOOK_NATIVE model=%02x look=%s (no HD variant yet)",context.modelId,out.text.c_str());return false;}
    if(withBody&&withBody!=parts){if(modelObserved.size()<4000&&modelObserved.insert("look-mixed-body:"+out.text).second)log("MODEL_LOOK_NATIVE model=%02x look=%s (parts of two bodies)",context.modelId,out.text.c_str());return false;}
    out.valid=true;return true;
}
// The rule and look of an actor change with its mesh objects only (the engine dresses and swaps parts by those pointers).
// Matching them is strings and memory queries for every part: 0.55 ms per frame in the first alley, re-done for nothing.
struct RuleMemo{uint64_t key=0;const ActorRule* rule=nullptr;ResolvedLook look;uint32_t serial=0;};
static std::unordered_map<void*,RuleMemo> ruleMemos;
static const ActorRule* matchActorRule(const re3bridge::ActorContext& context);
static const ActorRule* findActorRule(const re3bridge::ActorContext& context){
    logEnemyPartStates(context);
    uint64_t key=0xcbf29ce484222325ull;auto mix=[&](uint64_t v){key=(key^v)*0x100000001b3ull;};
    mix(context.modelId);mix(context.isPlayer);mix(hdJillCostume(context));mix(context.bones.size());
    for(const auto& b:context.bones)mix(reinterpret_cast<uintptr_t>(b.runtimeMesh));
    if(ruleMemos.size()>96)ruleMemos.clear();
    auto& memo=ruleMemos[context.actor];
    if(memo.serial&&memo.key==key){memo.serial=context.serial;modelLastLook=memo.look;return memo.rule;}
    memo.rule=matchActorRule(context);memo.key=key;memo.look=modelLastLook;memo.serial=context.serial;return memo.rule;
}
static const ActorRule* matchActorRule(const re3bridge::ActorContext& context){
    // every distinct enemy look is logged once: this is how in-game swap sets show up in runtime.log
    if(!context.isPlayer){const auto text=partSignatureText(context);char key[16];sprintf_s(key,"sig:%02x:",context.modelId);
        if(modelObserved.size()<4000&&modelObserved.insert(key+text).second)log("MODEL_PART_SIGNATURE model=%02x parts=%u %s",context.modelId,context.partCount,text.c_str());}
    modelLastLook=ResolvedLook{};
    const auto looks=context.isPlayer?modelLooks.end():modelLooks.find(context.modelId);
    for(const auto& rule:modelActorRules)
        if(rule.player==context.isPlayer&&rule.modelId==context.modelId&&(!rule.player||rule.anyCostume||rule.costume==hdJillCostume(context))){
            if(looks!=modelLooks.end()){if(resolveLook(rule,context,looks->second,modelLastLook))return &rule;}
            else if(signatureMatches(rule,context))return &rule;
        }
    return nullptr;
}
struct ModelAsset;
static void driveFace(const std::shared_ptr<ModelAsset>& asset,ActorRuntime& actor,int speaker,const std::vector<re3model::Matrix3x4>& bones);
static bool pilotRoom(){return *(uint16_t*)(gameBase+0x661fa6)==0&&*(uint16_t*)(gameBase+0x661fa8)<=1;}
// gem.txt (crystals round 2026-11-07): 'key value...' lines; every material of the pack becomes a Gem + AlphaBlend material
// (model_runtime.h Gem, model_gpu.h GEM shaders). Packs without the file are unchanged. Order = shader constants c14..c18:
//   c14 opacity (alpha of a near facet seen head-on), glow (self-lit share of the albedo), specular, shininess
//   c15 rim_colour r g b, rim (fresnel reflection at grazing angles)
//   c16 (pass selector), inner (brightness of the far facets seen through the near ones), gain (albedo x), saturation (+)
//   c17 inner_opacity, fresnel_power, inner_specular, facets (tone contrast between facets)
//   c18 sheen (reflection of a facet facing the eye), env_floor (darkest reflected environment), glint (highlight of a light
//       just above the eye), glint_height (how far above: 0 = at the eye)
static void loadGemMaterials(ModelAsset& asset,const std::string& directory){
    std::ifstream text(directory+"gem.txt");if(!text)return;
    float p[re3model::kGemParams]={0.6f,0.5f,1.5f,48.f, 0.85f,0.92f,1.f,0.8f, 0.f,0.7f,1.f,0.f, 0.45f,4.f,0.35f,0.f, 0.08f,0.12f,0.f,0.6f};
    std::string line;
    while(std::getline(text,line)){
        std::istringstream f(line);std::string key;if(!(f>>key)||key[0]=='#')continue;float a=0,b=0,c=0;
        auto set=[&](unsigned i,float lo,float hi){if(f>>a)p[i]=(std::min)(hi,(std::max)(lo,a));};
        if(key=="opacity")set(0,0,1);else if(key=="glow")set(1,0,4);else if(key=="specular")set(2,0,8);else if(key=="shininess")set(3,1,512);
        else if(key=="rim_colour"){if(f>>a>>b>>c){p[4]=(std::max)(0.f,a);p[5]=(std::max)(0.f,b);p[6]=(std::max)(0.f,c);}}
        else if(key=="rim")set(7,0,4);else if(key=="inner")set(9,0,2);else if(key=="gain")set(10,0,8);else if(key=="saturation")set(11,-1,2);
        else if(key=="inner_opacity")set(12,0,1);else if(key=="fresnel_power")set(13,0.5f,16);else if(key=="inner_specular")set(14,0,4);else if(key=="facets")set(15,0,0.95f);
        else if(key=="sheen")set(16,0,1);else if(key=="env_floor")set(17,0,1);else if(key=="glint")set(18,0,8);else if(key=="glint_height")set(19,0,4);
    }
    for(auto& m:asset.mesh.materials){m.flags|=re3model::Gem|re3model::AlphaBlend;std::memcpy(m.gem,p,sizeof(p));}
    log("MODEL_GEM %s materials=%zu opacity=%.2f glow=%.2f specular=%.2f shininess=%.0f rim=%.2f inner=%.2f/%.2f gain=%.2f saturation=%.2f fresnel=%.1f facets=%.2f sheen=%.2f glint=%.2f/%.2f",asset.id.c_str(),
        asset.mesh.materials.size(),p[0],p[1],p[2],p[3],p[7],p[9],p[12],p[10],p[11],p[13],p[15],p[16],p[18],p[19]);
}
// metal.txt (door round 2026-11-11): 'key value...' lines; the pack's materials (all, or the 'materials' list) become Metal
// materials (model_runtime.h Metal, model_gpu.h METAL shaders, GPU path only). Packs without the file are unchanged.
// Order = pixel shader constants c14..c17:
//   c14 diffuse (share of the albedo lit by the native light), specular (highlights of the native lights), shininess,
//       reflect (sky/floor environment reflection)
//   c15 sky r g b (environment above, x the scene light level), fresnel (extra reflection at grazing angles, Schlick)
//   c16 floor r g b (environment below), tint (1 = highlights and reflection take the albedo colour, 0 = white)
//   c17 gain (albedo x), follow (how much the environment follows the scene light: 1 dark rooms give dark metal),
//       horizon (height of the sky/floor change, -1..1), softness (width of that change)
static void loadMetalMaterials(ModelAsset& asset,const std::string& directory){
    float p[re3model::kMetalParams];std::vector<unsigned> only;
    if(!re3model::LoadMetalParams(directory+"metal.txt",p,only))return;
    const unsigned count=re3model::ApplyMetal(asset.mesh,p,only);
    log("MODEL_METAL %s materials=%u/%zu diffuse=%.2f specular=%.2f shininess=%.0f reflect=%.2f fresnel=%.2f tint=%.2f gain=%.2f follow=%.2f",asset.id.c_str(),
        count,asset.mesh.materials.size(),p[0],p[1],p[2],p[3],p[7],p[11],p[12],p[13]);
}
// leather.txt (fx 2026-11-11e): 'key value...' lines; the pack's materials (all, or the 'materials' list) become Leather
// materials (model_runtime.h Leather, model_gpu.h LEATHER shaders, GPU path only). Packs without the file are unchanged.
// Order = pixel shader constants c21..c26:
//   c21 diffuse (x the albedo where it is leather), specular (highlights of the native lights), gloss (exponent of the wide
//       sheen), coat (share of the tight highlight)
//   c22 coat_gloss (its exponent), fresnel (reflection of a surface facing the eye, Schlick f0), rim (sky/floor reflection
//       toward grazing angles), follow (how much that reflection follows the scene light: 1 dark rooms give dark leather)
//   c23 folds (height of the folds painted into the albedo, world units per unit of brightness), grain (height of the
//       grain, world units), grain_size (one grain cell, world units), grain_gloss (gloss change from groove to cell)
//   c24 mask_chroma lo hi (albedo colourfulness: leather below lo, none above hi), mask_luma lo hi (albedo brightness:
//       leather below lo, none above hi; colourless and brighter than hi = a buckle)
//   c25 sky r g b (environment above), buckle (highlights of the metal bits, x)
//   c26 floor r g b (environment below), fill (sheen of a surface facing the eye, x the scene light)
static void loadLeatherMaterials(ModelAsset& asset,const std::string& directory){
    float p[re3model::kLeatherParams];std::vector<unsigned> only;
    if(!re3model::LoadLeatherParams(directory+"leather.txt",p,only))return;
    const unsigned count=re3model::ApplyLeather(asset.mesh,p,only);
    log("MODEL_LEATHER %s materials=%u/%zu diffuse=%.2f specular=%.2f gloss=%.0f coat=%.2f/%.0f fresnel=%.3f rim=%.2f follow=%.2f folds=%.1f grain=%.2f mask=%.2f-%.2f/%.2f-%.2f buckle=%.1f fill=%.2f",asset.id.c_str(),
        count,asset.mesh.materials.size(),p[0],p[1],p[2],p[3],p[4],p[5],p[6],p[7],p[8],p[9],p[12],p[13],p[14],p[15],p[19],p[23]);
}
static std::shared_ptr<ModelAsset> getModel(const std::string& id){
    static IDirect3DDevice9* assetDevice=nullptr;if(assetDevice!=gameDevice){modelAssets.clear();modelObserved.clear();modelFatal=false;assetDevice=gameDevice;}
    auto found=modelAssets.find(id);
    if(found!=modelAssets.end()&&found->second->retryBuild&&int32_t(re3bridge::BuildSerial()-found->second->retryBuild)>=0){log("MODEL_TEXTURE_RETRY %s",id.c_str());modelAssets.erase(found);found=modelAssets.end();}
    if(found!=modelAssets.end()){found->second->lastUsed=re3bridge::BuildSerial();return found->second->missing?nullptr:found->second;}
    auto asset=std::make_shared<ModelAsset>();asset->id=id;asset->lastUsed=re3bridge::BuildSerial();modelAssets[id]=asset;
    std::string relative="model-pack/"+id+"/",error;
    {std::ifstream mode(root+"/"+relative+"skinning.txt");std::string selected;if(mode>>selected){if(selected=="dual-quaternion")asset->dualQuaternion=true;else if(selected=="affine-dual-quaternion")asset->affineDualQuaternion=true;else if(selected!="linear"){asset->missing=true;log("MODEL_UNAVAILABLE %s unknown skinning mode",id.c_str());return nullptr;}}}
    if(!re3model::LoadMesh(root+"/"+relative+"model.r3mesh",asset->mesh,&error)){asset->missing=true;log("MODEL_UNAVAILABLE %s %s",id.c_str(),error.c_str());return nullptr;}
    asset->bytes=asset->mesh.vertices.size()*sizeof(re3model::Vertex)+asset->mesh.indices.size()*sizeof(uint32_t)+asset->mesh.canonicalVertex.capacity()*sizeof(uint32_t);
    const int outfit=jillBodySlot(id);
    asset->jillBody=outfit>=0;
    // A clone with PL05 hands opts in once for both variants of its mesh.
    asset->pl05Palm=outfit==4||(outfit>0&&GetFileAttributesA((root+"/model-pack/"+
        jillOutfits[outfit].asset+"/pl05-palm.txt").c_str())!=INVALID_FILE_ATTRIBUTES);
    if(asset->jillBody && asset->affineDualQuaternion &&
       GetFileAttributesA((root+"/"+relative+"skirt.r3cloth").c_str())!=INVALID_FILE_ATTRIBUTES){
        if(asset->skirt.Load(root+"/"+relative,asset->mesh)){
            asset->bytes+=asset->skirt.points.capacity()*sizeof(pl05cloth::Record);
            log("MODEL_SKIRT %s vertices=%zu mesh-identity=verified",id.c_str(),asset->skirt.points.size());
        }else log("MODEL_SKIRT_UNAVAILABLE %s invalid profile, static weights kept",id.c_str());
    }
    {std::string note;auto& light=re3model::AssetLightingStore()[id];light=re3model::LoadAssetLighting(root+"/"+relative,asset->mesh,note);asset->bytes+=light.occlusion.size();
        if(!note.empty())log("%s %s",note.c_str(),id.c_str());}
    loadGemMaterials(*asset,root+"/"+relative);
    loadMetalMaterials(*asset,root+"/"+relative);
    // A pack-specific metal.txt always takes precedence over this default.
    const bool steel=blacksteel::accepts(id,asset->mesh)&&
        !(asset->mesh.materials[0].flags&re3model::Metal)&&blacksteel::apply(asset->mesh);
    if(steel)log("MODEL_BLACK_STEEL %s masked diffuse + GPU reflection",id.c_str());
    loadLeatherMaterials(*asset,root+"/"+relative);   // fx 2026-11-11e
    {std::ifstream wrap(root+"/"+relative+"wrap.r3wrap",std::ios::binary);
        if(wrap){
            static_assert(sizeof(ModelAsset::WrapEntry)==44,"R3WRAP1 entry layout");
            char magic[8]{};uint32_t head[4]{};wrap.read(magic,8);wrap.read(reinterpret_cast<char*>(head),sizeof(head));
            bool ok=wrap&&!std::memcmp(magic,"R3WRAP1",8)&&head[0]==1&&head[1]==asset->mesh.vertices.size()&&head[2]>0;
            if(ok){asset->wrap.resize(head[1]);wrap.read(reinterpret_cast<char*>(asset->wrap.data()),std::streamsize(head[1]*sizeof(ModelAsset::WrapEntry)));ok=bool(wrap);}
            for(size_t i=0;ok&&i<asset->wrap.size();++i)for(unsigned k=0;k<3;++k)ok=ok&&asset->wrap[i].v[k]<head[2];
            if(!ok){asset->missing=true;log("MODEL_UNAVAILABLE %s invalid wrap.r3wrap",id.c_str());return nullptr;}
            asset->wrapBodyVertices=head[2];asset->bytes+=asset->wrap.size()*sizeof(ModelAsset::WrapEntry);
            for(const auto& w:asset->wrap)asset->wrapAnchors.insert(asset->wrapAnchors.end(),w.v,w.v+3);
            std::sort(asset->wrapAnchors.begin(),asset->wrapAnchors.end());asset->wrapAnchors.erase(std::unique(asset->wrapAnchors.begin(),asset->wrapAnchors.end()),asset->wrapAnchors.end());
        }}
    {std::ifstream follow(root+"/"+relative+"follow.txt");std::string line;
        while(follow&&std::getline(follow,line)){std::istringstream f(line);std::string key;if(!(f>>key)||key[0]=='#')continue;
            if(key=="vertices")f>>asset->followVertices;
            else if(key=="station"){std::vector<uint16_t> s;unsigned i=0;while(f>>i)s.push_back(uint16_t(i));asset->followStations.push_back(s);}}
        bool ok=asset->followStations.empty()||(asset->followVertices&&asset->followVertices<=1024&&asset->followStations.size()==asset->mesh.inverseBind.size());
        for(const auto& s:asset->followStations){ok=ok&&!s.empty();for(auto i:s)ok=ok&&i<asset->followVertices;}
        if(!ok){asset->missing=true;log("MODEL_UNAVAILABLE %s invalid follow.txt",id.c_str());return nullptr;}}
    if(asset->affineDualQuaternion){
        if(!re3shoulder::LoadShoulderCorrective(root+"/"+relative+"shoulder.r3corrective",root+"/"+relative+"model.r3mesh",asset->mesh,asset->shoulderCorrective,&error)){
            asset->missing=true;log("MODEL_UNAVAILABLE %s required shoulder corrective: %s",id.c_str(),error.c_str());return nullptr;
        }
        asset->bytes+=asset->shoulderCorrective.MemoryBytes();
        log("MODEL_SHOULDER_CORRECTIVE %s format=%u entries=%zu raised=%u headLift=%.3f mesh-identity=verified",id.c_str(),asset->shoulderCorrective.FormatVersion(),asset->shoulderCorrective.EntryCount(),asset->shoulderCorrective.HasRaised()?1u:0u,asset->shoulderCorrective.HeadPitchLiftDegrees());
    }
    {const std::string posePath=root+"/"+relative+"pose-weights.txt";
        if(GetFileAttributesA(posePath.c_str())!=INVALID_FILE_ATTRIBUTES){
            if(re3poseweights::Load(posePath,root+"/"+relative+"model.r3mesh",asset->mesh,asset->poseWeights,&error)){
                asset->bytes+=asset->poseWeights.MemoryBytes();
                log("MODEL_POSE_WEIGHTS %s entries=%zu mesh-identity=verified",id.c_str(),asset->poseWeights.entries.size());
            }else log("MODEL_POSE_WEIGHTS_UNAVAILABLE %s %s; plain skin kept",id.c_str(),error.c_str());
        }
    }
    if(modelFaceEnabled){
        const std::string facePath=root+"/"+relative+"face.r3face";
        if(GetFileAttributesA(facePath.c_str())!=INVALID_FILE_ATTRIBUTES){
            if(re3face::LoadFaceRig(facePath,root+"/"+relative+"model.r3mesh",asset->mesh,asset->face,&error)){
                asset->bytes+=asset->face.MemoryBytes();
                log("MODEL_FACE_RIG %s deformers=%zu affected=%zu mesh-identity=verified",id.c_str(),asset->face.DeformerCount(),asset->face.AffectedCount());
            }else log("MODEL_FACE_RIG_UNAVAILABLE %s %s; static face kept",id.c_str(),error.c_str());
        }
    }
    if(asset->affineDualQuaternion && id.compare(0,5,"jill-")==0 && GetFileAttributesA((root+"/"+relative+"neck.r3pivot").c_str())!=INVALID_FILE_ATTRIBUTES){
        if(!asset->cervical.Load(root+"/"+relative,asset->mesh,asset->shoulderCorrective))
            log("MODEL_CERVICAL_UNAVAILABLE %s invalid profile",id.c_str());
    }
    if(outfit==4&&asset->affineDualQuaternion){
        const unsigned n=pl05draw::BindTips(asset->mesh);
        if(n)log("MODEL_PL05_FINGERS %s rebound=%u",id.c_str(),n);
    }
    if(id=="m37" && westernpose::fit(asset->mesh))
        log("MODEL_WESTERN_FIT centered mesh, rigid wrist");
    const UINT mipLevels=id.compare(0,7,"parity-")?8:1; // diagnostic native-palette parity assets stay single-level
    std::unordered_map<std::string,IDirect3DTexture9*> loaded; // materials sharing one image share one texture
    auto load=[&](const std::string& path)->IDirect3DTexture9*{
        auto hit=loaded.find(path);if(hit!=loaded.end()){if(hit->second)hit->second->AddRef();return hit->second;}
        const bool metalMap=steel&&path==asset->mesh.materials[0].albedoPath;
        auto tex=loadReplacement(gameDevice,0,relative+path,mipLevels,metalMap?blacksteel::colour:nullptr);loaded[path]=tex;
        if(tex){D3DSURFACE_DESC desc{};if(SUCCEEDED(tex->GetLevelDesc(0,&desc)))(desc.Pool==D3DPOOL_DEFAULT?asset->textureBytes:asset->bytes)+=size_t(desc.Width)*desc.Height*4;}
        return tex;};
    for(const auto& material:asset->mesh.materials){
        re3model::MaterialTextures texture;
        texture.albedo=load(material.albedoPath);
        if(!material.stpPath.empty())texture.stp=load(material.stpPath);
        asset->textures.push_back(texture);
        if(!texture.albedo||(!material.stpPath.empty()&&!texture.stp)){asset->missing=true;
            // a failed load (address space, video memory) may pass: native model meanwhile, another try after 10 s, doubling up to ~5 min
            static std::unordered_map<std::string,unsigned> retries;const unsigned n=(std::min)(retries[id]++,5u);
            asset->retryBuild=(std::max)(1u,re3bridge::BuildSerial()+(300u<<n));log("MODEL_TEXTURE_UNAVAILABLE %s retry_in_builds=%u",id.c_str(),300u<<n);return nullptr;}
    }
    {std::ifstream regions(root+"/"+relative+"regions.txt");std::string name;
        while(regions>>name)asset->materialRegion.push_back(name=="upper"?ModelAsset::Upper:name=="lower"?ModelAsset::Lower:name=="head"?ModelAsset::Head:name=="stump"?ModelAsset::Stump:ModelAsset::Other);
        if(!asset->materialRegion.empty()&&asset->materialRegion.size()!=asset->mesh.materials.size()){log("MODEL_REGIONS_INVALID %s materials=%zu regions=%zu",id.c_str(),asset->mesh.materials.size(),asset->materialRegion.size());asset->materialRegion.clear();}}
    // parts.txt: one line per material, '*' or a +P/-P list (P<32): drawn while every +P part is present and every -P part absent
    {std::ifstream parts(root+"/"+relative+"parts.txt");std::string line;bool ok=true;
        while(parts&&std::getline(parts,line)){if(!line.empty()&&line.back()=='\r')line.pop_back();if(line.empty()||line[0]=='#')continue;std::pair<uint32_t,uint32_t> c{0,0};
            if(line!="*"){std::istringstream list(line);std::string item;while(ok&&std::getline(list,item,',')){char* end=nullptr;const unsigned long n=item.size()>1?strtoul(item.c_str()+1,&end,10):99;
                ok=(item[0]=='+'||item[0]=='-')&&end&&*end==0&&n<32;if(ok)(item[0]=='+'?c.first:c.second)|=1u<<n;}}
            asset->materialParts.push_back(c);}
        if(!asset->materialParts.empty()&&(!ok||asset->materialParts.size()!=asset->mesh.materials.size())){log("MODEL_PARTS_INVALID %s materials=%zu lines=%zu",id.c_str(),asset->mesh.materials.size(),asset->materialParts.size());asset->materialParts.clear();}}
    // Budgets: in-process memory (meshes, rigs, MANAGED fallback textures) of the 2 GB 32-bit process, and
    // video memory for DEFAULT-pool textures. Assets of the current frame are never evicted.
    for(;;){size_t total=0,textureTotal=0;auto victim=modelAssets.end();for(auto it=modelAssets.begin();it!=modelAssets.end();++it){total+=it->second->bytes;textureTotal+=it->second->textureBytes;if(it->first!=id&&it->second.use_count()==1&&it->second->lastUsed!=re3bridge::BuildSerial()&&(victim==modelAssets.end()||it->second->lastUsed<victim->second->lastUsed))victim=it;}
        if((total<=128u*1024*1024&&textureTotal<=768u*1024*1024)||victim==modelAssets.end())break;log("MODEL_CACHE_EVICT %s bytes=%zu texture_bytes=%zu",victim->first.c_str(),victim->second->bytes,victim->second->textureBytes);modelAssets.erase(victim);
    }
    log("MODEL_READY %s vertices=%zu triangles=%zu bones=%zu materials=%zu",id.c_str(),asset->mesh.vertices.size(),asset->mesh.indices.size()/3,asset->mesh.inverseBind.size(),asset->mesh.materials.size());return asset;
}
static void driveFace(const std::shared_ptr<ModelAsset>& asset,ActorRuntime& actor,int speaker,const std::vector<re3model::Matrix3x4>& bones){
    if(!modelFaceEnabled||!asset->face.Valid()||bones.size()<2||asset->mesh.inverseBind.size()<2)return;
    auto& record=actor.face;auto& st=record.face;
    const double now=faceClock();
    if(!st.lastTime){st.random^=uint32_t(reinterpret_cast<uintptr_t>(asset.get()))*2654435761u+uint32_t((speaker&15)*977);st.nextBlink=now+1.0+st.Random()*3.0;st.nextSaccade=now+0.5;}
    const float dt=float(st.lastTime?(std::min)(0.1,(std::max)(0.0,now-st.lastTime)):1.0/30);st.lastTime=now;
    // head transform of this actor and its eye midpoint in world space
    const auto head=re3model::Multiply(bones[1],asset->mesh.inverseBind[1]);
    record.eyeWorld=re3model::TransformPoint(head,asset->face.EyeCentre());record.eyeTime=now;
    // lip sync from the voice clips of this actor's speaker id (-1: none)
    float lip[3]={0,0,0};const char* clipName=nullptr;const char* clipSource="en";int clipPack=-1;
    for(int c=0;c<0x15&&speaker>=0;++c){auto& v=voiceChannels[c];
        if(!v.track&&v.autoJob&&v.autoJob->state.load(std::memory_order_acquire)==1){v.track=v.autoJob->track.get();v.clip=v.track->Find(v.name);}   // automatic track ready
        if(!v.started||!v.clip||!v.track||v.speaker!=speaker)continue;   // voice packs: speaker as resolved at the clip load
        if(now-v.startTime>0.25&&!voiceStillPlaying(c)){v.started=false;continue;}
        if(v.track->Sample(*v.clip,now-v.startTime,lip)){clipName=v.name;clipSource=v.source;clipPack=v.pack;break;}
    }
    if(clipName&&!record.lipActive)log("FACE_LIPSYNC %s clip=%s source=%s pack=\"%s\"",asset->id.c_str(),clipName,clipSource,voicePackFolder(clipPack));
    record.lipActive=clipName!=nullptr;
    st.values[re3face::Jaw]=re3face::Approach(st.values[re3face::Jaw],lip[0],dt,0.025f);
    st.values[re3face::Wide]=re3face::Approach(st.values[re3face::Wide],lip[1],dt,0.04f);
    st.values[re3face::Round]=re3face::Approach(st.values[re3face::Round],lip[2],dt,0.04f);
    if(st.values[re3face::Jaw]<1.e-3f&&lip[0]==0)st.values[re3face::Jaw]=0;
    if(st.values[re3face::Wide]<1.e-3f&&lip[1]==0)st.values[re3face::Wide]=0;
    if(st.values[re3face::Round]<1.e-3f&&lip[2]==0)st.values[re3face::Round]=0;
    // blinks (occasional double blink)
    if(now>=st.nextBlink){st.blinkStart=now;st.nextBlink=now+(st.Random()<0.12f?0.35:2.0+st.Random()*4.5);}
    st.values[re3face::Blink]=re3face::BlinkCurve(now-st.blinkStart);
    // gaze: toward another HD face in front of this one (the one speaking first, else the nearest), else
    // small idle saccades
    // idle saccades: up to ~10 deg sideways / ~3.5 deg up-down, and now and then a short ~20 deg glance
    if(now>=st.nextSaccade){
        const bool glance=st.Random()<0.2f;
        st.saccadeYaw=(st.Random()-0.5f)*(glance?1.4f:0.72f);st.saccadePitch=(st.Random()-0.5f)*(glance?0.5f:0.4f);
        st.nextSaccade=now+(glance?0.35+st.Random()*0.5:0.5+st.Random()*2.3);
    }
    float targetYaw=st.saccadeYaw,targetPitch=st.saccadePitch;
    const float* m=head.m;
    const float a00=m[0],a01=m[1],a02=m[2],a10=m[4],a11=m[5],a12=m[6],a20=m[8],a21=m[9],a22=m[10];
    const float c00=a11*a22-a12*a21,c01=a02*a21-a01*a22,c02=a01*a12-a02*a11,c10=a12*a20-a10*a22,c11=a00*a22-a02*a20,c12=a02*a10-a00*a12,c20=a10*a21-a11*a20,c21=a01*a20-a00*a21,c22=a00*a11-a01*a10;
    const float det=a00*c00+a01*c10+a02*c20;
    bool lookSpeaking=false;float lookDistance=0;
    for(const auto& entry:actorRuntime){
        const auto& other=entry.second.face;
        if(&other==&record||!(other.eyeTime>0&&now-other.eyeTime<0.5)||std::abs(det)<=1.e-6f)continue;
        const re3model::Vec3 d=other.eyeWorld-record.eyeWorld;
        const re3model::Vec3 b{(c00*d.x+c01*d.y+c02*d.z)/det,(c10*d.x+c11*d.y+c12*d.z)/det,(c20*d.x+c21*d.y+c22*d.z)/det};
        const float horizontal=std::sqrt(b.x*b.x+b.z*b.z);
        const float yaw=std::atan2(-b.z,b.x),pitch=std::atan2(b.y,horizontal);
        const float maxYaw=0.4887f,maxPitch=0.3142f; // authored limits: 28 and 18 degrees
        if(!(b.x>0&&std::abs(yaw)<maxYaw*1.6f))continue;
        const float distance=re3model::Dot(d,d);
        if(lookDistance>0&&((lookSpeaking&&!other.lipActive)||(lookSpeaking==other.lipActive&&distance>=lookDistance)))continue;
        lookSpeaking=other.lipActive;lookDistance=(std::max)(distance,1.e-6f);
        targetYaw=(std::max)(-1.f,(std::min)(1.f,yaw/maxYaw))+st.saccadeYaw*0.2f;targetPitch=(std::max)(-1.f,(std::min)(1.f,pitch/maxPitch))+st.saccadePitch*0.2f;
    }
    st.values[re3face::GazeYaw]=re3face::Approach(st.values[re3face::GazeYaw],targetYaw,dt,0.045f);
    st.values[re3face::GazePitch]=re3face::Approach(st.values[re3face::GazePitch],targetPitch,dt,0.045f);
    if(!asset->face.Apply(asset->mesh,st.values)&&modelObserved.insert("face-apply-failed:"+asset->id).second)log("MODEL_FACE_APPLY_FAILED %s; static face restored",asset->id.c_str());
}
static re3model::Projection actorProjection(const re3bridge::ActorContext& context){
    re3model::Projection projection;
    projection.camera=re3model::FromNativeMatrix(context.camera);
    re3model::SetNativeProjectionRegisters(projection,context.gte.data(),context.gte.size());
    D3DVIEWPORT9 viewport{};gameDevice->GetViewport(&viewport);
    projection.scaleX=viewport.Width/320.f;projection.scaleY=viewport.Height/240.f;
    projection.pixelOffsetX=projection.pixelOffsetY=-.5f;
    projection.mode=modelParity?re3model::ProjectionMode::NativeInteger:re3model::ProjectionMode::SmoothSubpixel;
    projection.nearPlane=16;projection.perspectiveCorrect=!modelParity;
    projection.cull=re3model::FaceCull::None;projection.sortWithinBucketByDepth=true;
    return projection;
}
// Fix 2026-10-25d (perf): with many HD enemies the per-actor prepare (projection, lighting, triangle order) ran one actor
// after another on the game thread: 20+ ms per frame in the first alley (Jill + 8 zombies), the game slowed below 30 fps.
// A small actor (< 30000 vertices, pure lighting, no depth callback, wholly beyond the near plane, all buckets >= 8) now
// gets its OT jobs at build time for every bucket of its vertex depth range (each emitted triangle's three depths lie
// inside it, DepthBucket is monotonic, so every slice finds its job; empty buckets draw nothing), and its PrepareFrame
// runs at the first draw of any deferred job, together with all other queued actors: one actor per worker on the pool.
// The geometry is byte-identical to the prepare at build time; everything else (near actors, Jill, Carlos, doors,
// props) is prepared at build time as before. pilot.ini defer_prepare=0 turns it off.
static std::vector<std::vector<re3model::SkinnedVertex>> skinSpares;   // game thread only
static std::vector<re3model::SkinnedVertex> takeSkinSpare(){if(skinSpares.empty())return {};auto array=std::move(skinSpares.back());skinSpares.pop_back();return array;}
static void giveSkinSpare(std::vector<re3model::SkinnedVertex>&& array){if(array.capacity()&&skinSpares.size()<24){array.clear();skinSpares.push_back(std::move(array));}}
struct PendingFrame {
    std::shared_ptr<ModelAsset> asset;std::vector<re3model::SkinnedVertex> skinned;re3model::Projection projection;
    std::vector<uint8_t> hiddenMaterials,hiddenTriangles;std::vector<uint32_t> vertexTint;
    re3model::NativeLighting native;re3model::SculptedLighting sculpted;std::vector<std::uint8_t> occlusion;
    std::vector<re3model::MaterialTextures> textures;re3model::FrameGeometry geometry;std::string error;
    int state=0;bool queued=false;   // 0 waiting, 1 prepared, 2 prepare failed, 3 uploaded, 4 upload failed
    std::shared_ptr<re3model::GpuFrame> gpu;uint16_t bucketLow=0,bucketHigh=0;std::vector<int16_t> sliceOf;
    double skinMs=0,prepareMs=0;
    uint64_t epoch=0;   // fix 2026-10-25e: the renderer epoch of the build that queued it (uploadAt)
    std::shared_ptr<re3fps60::InterpData> interp;   // fps60: attached to the uploaded frame
};
static std::vector<std::shared_ptr<PendingFrame>> pendingFrames;
static bool modelDeferPrepare=true;static unsigned modelFrameDeferred=0;
// ---------------------------------------------------------------- HD actors at a masked wall (fix 2026-11-07, wall split 2026-11-08)
// Player bug 3 ("Hide in the back" in the post office R20F: Nemesis' legs shown from behind the wall) and Carlos cut by the
// WANTED poster while he crouches under that window (user 2026-11-08). The background masks give the window wall one depth
// per group: camera 04 (back room from inside) bricks / box / pipes 404, window bars 328 (desk 323 is not the wall); camera 10
// (the same wall, the poster) 115..156 (the near pillar on the right, 80..86, is not the wall). Native depths then cut what
// stands in the room just in front of the wall (Carlos' face under the poster) and show what is beyond it (Nemesis' legs,
// an original artifact: F8 shows it too). The 07.11 fix moved Nemesis whole behind the masks, which hid his torso as well.
// Wall split: a plane at the wall's inner face (z -13500: camera 04 floor lines on the background; Nemesis' root at the window
// is z -13786, bodies in the room stay above -13300) cuts every HD draw of such a camera per pixel. The room side keeps its
// buckets up to frontMax, the slot before the nearest wall mask, so it is drawn over the wall; an actor near the wall also
// gets a copy at `beyond`, the slot behind the farthest wall mask, that keeps only what lies beyond the plane: the masks
// cover it, the window opening shows it. Camera on the room side: along a ray the room side is always nearer than what
// is beyond, so the shared model depth buffer never hides a room pixel behind a beyond one. Main OT only (where the masks
// are; the corridor beyond is a zone OT walked first). GPU path; the CPU build path keeps the 07.11 rule (whole actor
// behind the masks when its root is beyond, else its slices clamped to frontMax).
// pilot.ini: wall_split=0 off (native depths), wall_split_shift=<units> moves every plane (positive = further beyond).
// boneModels/beyondBones (user 2026-11-08): while the root of such a model lies beyond the plane, its body is split by bone
// instead: those bones' triangles (dominant bone) whole at the beyond slot, the rest whole at the room side. Nemesis (EM34/35)
// hangs in the R20F04 window with his torso, arms and head in the room and his pelvis and legs hanging THROUGH the wall: the
// animation puts knees and feet 50-380 units on the room side of the bricks, among the arms, so no plane parts them
// (MODEL_WALL_BONES trace, run 20261108-020812-wall3). HD bones 9-15 = pelvis + legs (bind pose, models/characters/runtime-v9).
struct WallSplitRule{uint16_t stage,room,camera;float normal[3],offset;uint16_t frontMax,beyond;float nearRoot;const char* what;uint8_t boneModels[2];uint32_t beyondBones;};
static const WallSplitRule kWallSplit[]={   // plane value at a world point p: dot(normal,p)+offset, positive = the room side
    {1,0x0f,0x04,{0,0,1},13500.f,327,405,2500.f,"R20F04 back-room window wall (masks 404 bricks, 328 bars; desk 323 kept)",{0x34,0x35},0xfe00u},
    {1,0x0f,0x10,{0,0,1},13500.f,114,157,2500.f,"R20F10 window wall with the WANTED poster (masks 115-156; pillar 80-86 kept)",{0x34,0x35},0xfe00u},
};
struct GpuWallSplit{const WallSplitRule* rule=nullptr;bool beyondCopy=false,planeValid=false;float plane[4]{};uint32_t beyondBones=0;};
static GpuWallSplit gpuWallSplit;   // while an actor's jobs are prepared (wallSplitBegin)
static int gpuForcedBucket=-1;   // CPU build path: >= 0 = all slices of this actor at this OT slot (root beyond the wall)
static int wallSplitShift(){static const int v=(int)GetPrivateProfileIntA("pilot","wall_split_shift",0,(root+"\\pilot.ini").c_str());return v;}
static bool wallSplitOn(){static const bool v=GetPrivateProfileIntA("pilot","wall_split",1,(root+"\\pilot.ini").c_str())!=0;return v;}
// fx3 2026-11-08 wall (user: "under his hanging right hand a bit of the legs still shows through the wall"): hanging in the
// R20F04 window, EM34 has native parts 9 (lower pelvis), 12 and 15 (feet) hidden (MODEL_PART_SPLIT gone=9200); the HD body
// hides their triangles and limbCaps closes the holes (nemesis-coat-caps: a flat disc of one texel each, at the waist, the
// thigh tops and both ankles). Only the body took the bone split; the caps took the plane split, and the ankle caps lie
// 280-540 units on the room side (MODEL_WALL_BONES: bone 12/15 origins), so they were drawn whole over the bricks: the flat
// (16,16,17) patch and the thin stripe under his right hand, inside the brick masks (404 coverage 255 there). Now the caps
// of a bone-split body take its bone split (each cap triangle by its dominant bone: ankles and thigh tops behind the wall
// masks with the legs' own depth, the rest over the wall). pilot.ini wall_bone_caps=0: the caps take the plane split again.
static bool wallBoneCapsOn(){static const bool v=GetPrivateProfileIntA("pilot","wall_bone_caps",1,(root+"\\pilot.ini").c_str())!=0;return v;}
static void wallBoneCapsNote(const ModelAsset& caps,std::shared_ptr<re3gpu::IndexSet>& front,std::shared_ptr<re3gpu::IndexSet>& back){
    auto triangles=[](const std::shared_ptr<re3gpu::IndexSet>& s){size_t n=0;if(s)for(const auto& c:s->chunks)n+=c.indices/3;return n;};
    const size_t f=triangles(front),b=triangles(back);
    char note[96];sprintf_s(note,"wall-bone-caps:%s:%zu:%zu",caps.id.c_str(),f,b);
    if(modelObserved.size()<4000&&modelObserved.insert(note).second)log("MODEL_WALL_BONE_SPLIT_CAPS %s triangles=%zu front=%zu behind=%zu",caps.id.c_str(),caps.mesh.indices.size()/3,f,b);
    if(!f)front.reset();if(!b)back.reset();
}
// Sets gpuWallSplit for this actor; returns the CPU path's forced slot (-1 none).
static int wallSplitBegin(const re3bridge::ActorContext& context,const std::string& name){
    gpuWallSplit=GpuWallSplit{};
    if(!wallSplitOn())return -1;
    const uint16_t stage=*(uint16_t*)(gameBase+0x661fa6),room=*(uint16_t*)(gameBase+0x661fa8),camera=*(uint16_t*)(gameBase+0x661faa);
    for(const auto& r:kWallSplit){
        if(r.stage!=stage||r.room!=room||r.camera!=camera||!re3bridge::detail::Accessible(context.positionContext,12))continue;
        int32_t pos[3];std::memcpy(pos,context.positionContext,12);
        const float side=r.normal[0]*float(pos[0])+r.normal[1]*float(pos[1])+r.normal[2]*float(pos[2])+r.offset+float(wallSplitShift());
        const bool beyond=side<0,nearWall=side<r.nearRoot;
        const bool mainOt=context.orderingTable==*(uint32_t**)(gameBase+0x65c7a4);
        char note[128];sprintf_s(note,"wall:%p:%u:%u:%u:%u:%u",context.actor,unsigned(room),unsigned(camera),unsigned(beyond),unsigned(nearWall),unsigned(mainOt));
        if(modelObserved.size()<4000&&modelObserved.insert(note).second)
            log("MODEL_WALL_SPLIT %s model=%02x room=R%X%02X cam=%02X root=%d,%d,%d side=%.0f beyond=%u near=%u main_ot=%u front_max=%u beyond_slot=%u shift=%d (%s)",name.c_str(),context.modelId,
                (stage+1)&15u,room&0xffu,camera,pos[0],pos[1],pos[2],side,unsigned(beyond),unsigned(nearWall),unsigned(mainOt),unsigned(r.frontMax),unsigned(r.beyond),wallSplitShift(),r.what);
        if(!mainOt)return -1;
        gpuWallSplit.rule=&r;gpuWallSplit.beyondCopy=nearWall;
        if(beyond&&side>=-700.f&&r.beyondBones&&context.modelId&&(context.modelId==r.boneModels[0]||context.modelId==r.boneModels[1])){   // hanging in the window, not walking up outside
            gpuWallSplit.beyondBones=r.beyondBones;
            if(modelObserved.size()<4000&&modelObserved.insert(std::string("wall-bones:")+note).second)log("MODEL_WALL_BONE_SPLIT %s model=%02x bones_behind=%x (pelvis+legs behind the wall masks, the rest over them)",name.c_str(),context.modelId,r.beyondBones);}
        return beyond?int(r.beyond):-1;
    }
    return -1;
}
static void wallSplitEnd(){gpuWallSplit=GpuWallSplit{};gpuForcedBucket=-1;}
// The rule's plane in the camera space of a draw (its cameraRows act on world - origin).
static bool wallPlaneOf(const re3gpu::Draw& d,const WallSplitRule& r,float* out){
    re3model::Matrix3x4 camera,view;std::memcpy(camera.m,d.cameraRows,sizeof(camera.m));
    if(!re3model::InverseAffine(camera,view))return false;
    const float offset=r.offset+float(wallSplitShift());
    for(unsigned c=0;c<3;++c)out[c]=r.normal[0]*view.m[c]+r.normal[1]*view.m[4+c]+r.normal[2]*view.m[8+c];
    out[3]=r.normal[0]*(view.m[3]+d.origin[0])+r.normal[1]*(view.m[7]+d.origin[1])+r.normal[2]*(view.m[11]+d.origin[2])+offset;
    for(unsigned k=0;k<4;++k)if(!(out[k]==out[k])||out[k]>1e9f||out[k]<-1e9f)return false;
    return true;
}
// CPU build path slices (pre-transformed geometry: no per-pixel plane)
static uint16_t wallSliceBucket(uint16_t bucket){
    if(gpuForcedBucket>=0)return uint16_t(gpuForcedBucket);
    if(gpuWallSplit.rule&&bucket>gpuWallSplit.rule->frontMax)return gpuWallSplit.rule->frontMax;
    return bucket;
}
static bool deferModelJobs(const std::shared_ptr<ModelAsset>& asset,std::vector<re3model::SkinnedVertex>& skinned,const re3model::Projection& p,re3bridge::ActorPlan& plan,
    const std::vector<re3model::MaterialTextures>* actorTextures,std::vector<re3model::SkinnedVertex>* skinnedOut,double skinMs,const std::shared_ptr<re3fps60::InterpData>& interp=nullptr){
    if(!modelDeferPrepare||modelParity||asset->mesh.vertices.size()>=30000||skinned.size()!=asset->mesh.vertices.size()||p.depth||p.triangleDepth)return false;
    if(gpuForcedBucket>=0||gpuWallSplit.rule)return false;   // fix 2026-11-07/08: the build path re-slots its slices (wallSliceBucket)
    const bool sculpt=p.shadeVertex==&re3model::ShadeSculpted&&p.shadeContext;
    if((p.shadeVertex&&!sculpt)||(!p.shadeVertex&&p.shade&&p.shade!=&re3model::ShadeNativeNccs))return false;
    float zmin=(std::numeric_limits<float>::max)(),zmax=-(std::numeric_limits<float>::max)();
    for(const auto& v:skinned){const auto c=re3model::TransformPoint(p.camera,v.position);if(!re3model::Finite(c))return false;zmin=(std::min)(zmin,c.z);zmax=(std::max)(zmax,c.z);}
    if(!(zmin>=p.nearPlane))return false;   // reaches the near plane: clipped triangles and the native near cut stay on the build path
    auto depthOf=[](float z){return re3model::StoredDepth((std::max)(0.f,(std::min)(65535.f,z)));};
    const auto dl=depthOf(zmin),dh=depthOf(zmax);
    const uint16_t low=re3model::DepthBucket(dl,dl,dl,p.zsf3),high=re3model::DepthBucket(dh,dh,dh,p.zsf3);
    if(low<8||high>=p.bucketLimit||high>re3bridge::kMaxBucket||high-low>=512)return false;
    auto pf=std::make_shared<PendingFrame>();pf->asset=asset;pf->projection=p;
    if(skinnedOut)pf->skinned=skinned;else{pf->skinned=takeSkinSpare();pf->skinned.swap(skinned);}
    if(p.hiddenMaterials){pf->hiddenMaterials=*p.hiddenMaterials;pf->projection.hiddenMaterials=&pf->hiddenMaterials;}
    if(p.hiddenTriangles){pf->hiddenTriangles=*p.hiddenTriangles;pf->projection.hiddenTriangles=&pf->hiddenTriangles;}
    if(p.vertexTint){pf->vertexTint=*p.vertexTint;pf->projection.vertexTint=&pf->vertexTint;}
    if(sculpt){pf->sculpted=*static_cast<const re3model::SculptedLighting*>(p.shadeContext);
        if(pf->sculpted.occlusion){pf->occlusion=*pf->sculpted.occlusion;pf->sculpted.occlusion=&pf->occlusion;}pf->projection.shadeContext=&pf->sculpted;}
    else if(p.shade==&re3model::ShadeNativeNccs&&p.shadeContext){pf->native=*static_cast<const re3model::NativeLighting*>(p.shadeContext);pf->projection.shadeContext=&pf->native;}
    pf->textures=actorTextures?*actorTextures:asset->textures;pf->bucketLow=low;pf->bucketHigh=high;pf->skinMs=skinMs;pf->epoch=modelRenderer.epoch();pf->interp=interp;
    for(int b=high;b>=int(low);--b){auto job=std::make_shared<ModelJob>();job->pending=pf;job->bucket=uint16_t(b);job->name=asset->id;plan.jobs.push_back({uint16_t(b),reinterpret_cast<uintptr_t>(job.get()),job});}
    pf->queued=true;pendingFrames.push_back(pf);++modelFrameDeferred;
    if(modelObserved.insert("deferred:"+asset->id).second)log("MODEL_DEFERRED %s buckets=%u-%u (prepared at the first draw with the other queued actors)",asset->id.c_str(),unsigned(low),unsigned(high));
    if(skinnedOut)*skinnedOut=std::move(skinned);
    return true;
}
// Prepares every queued frame (and `needed`, if it was dropped from the queue): one actor per pool worker, each actor on
// one thread; one or two actors keep the internally parallel prepare.
static void runPendingFrames(const std::shared_ptr<PendingFrame>& needed){
    std::vector<std::shared_ptr<PendingFrame>> work;work.swap(pendingFrames);
    if(needed&&needed->state==0&&!needed->queued)work.push_back(needed);
    work.erase(std::remove_if(work.begin(),work.end(),[](const std::shared_ptr<PendingFrame>& pf){pf->queued=false;return pf->state!=0;}),work.end());
    if(work.empty())return;
    auto prepare=[](PendingFrame& pf){std::string error;
        try{if(re3model::PrepareFrame(pf.asset->mesh,pf.skinned,pf.projection,pf.geometry,&error)&&!pf.geometry.vertices.empty())pf.state=1;else{pf.error=error.empty()?"no triangles":error;pf.state=2;}}
        catch(...){pf.error="exception";pf.state=2;}};
    const double started=modelClockMs();
    if(work.size()<3)for(auto& pf:work)prepare(*pf);
    else{
        const std::function<void(std::size_t)> task=[&](std::size_t i){re3model::parallel::InlineOnly()=true;prepare(*work[i]);re3model::parallel::InlineOnly()=false;};
        if(!re3model::parallel::Pool::Get().Run(work.size(),task))for(auto& pf:work)if(pf->state==0){pf->state=2;pf->error="worker failure";}
    }
    const double each=(modelClockMs()-started)/double(work.size());
    for(auto& pf:work){pf->prepareMs=each;giveSkinSpare(std::move(pf->skinned));
        if(pf->state==2&&modelObserved.insert("failed:"+pf->asset->id).second)log("MODEL_PREPARE_FAILED %s %s (deferred)",pf->asset->id.c_str(),pf->error.c_str());}
}
// A deferred job: its frame prepared (with every queued one) and uploaded at the first draw; false = nothing to draw
// in this bucket.
static bool resolvePendingJob(ModelJob& job){
    auto& pf=*job.pending;
    if(pf.state==0)runPendingFrames(job.pending);
    if(pf.state==1){
        const double started=modelClockMs();HRESULT hr;
        // the epoch of its build, not the current one: one depth surface for the whole OT (fix 2026-10-25e)
        auto sources=std::move(pf.geometry.sources);
        pf.gpu=modelRenderer.uploadAt(pf.epoch,pf.asset->mesh,std::move(pf.geometry),pf.textures,false,&hr);pf.geometry=re3model::FrameGeometry{};
        if(pf.gpu&&pf.interp&&sources.size()==pf.gpu->vertexCount){pf.interp->sources=std::move(sources);pf.gpu->interp=pf.interp;}
        if(!pf.gpu){pf.state=4;if(!re3model::IsTransientDrawStatus(hr))log("MODEL_UPLOAD_FAILED %s hr=%08lx (deferred)",pf.asset->id.c_str(),hr);return false;}
        pf.state=3;pf.sliceOf.assign(size_t(pf.bucketHigh-pf.bucketLow)+1,-1);
        for(size_t i=0;i<pf.gpu->slices.size();++i){const auto b=pf.gpu->slices[i].bucket;
            if(b>=pf.bucketLow&&b<=pf.bucketHigh)pf.sliceOf[b-pf.bucketLow]=int16_t(i);
            else if(modelObserved.insert("defer-miss:"+pf.asset->id).second)log("MODEL_DEFER_BUCKET_MISS %s bucket=%u range=%u-%u",pf.asset->id.c_str(),unsigned(b),unsigned(pf.bucketLow),unsigned(pf.bucketHigh));}
        auto& perf=modelPerf[pf.asset->id];perf.count++;perf.skin+=pf.skinMs;perf.prepare+=pf.prepareMs;perf.upload+=modelClockMs()-started;perf.maximum=(std::max)(perf.maximum,pf.skinMs+pf.prepareMs+modelClockMs()-started);
        if(perf.count==300){log("MODEL_PERF %s samples=%u skin_avg_ms=%.3f prepare_avg_ms=%.3f upload_avg_ms=%.3f total_max_ms=%.3f deferred",pf.asset->id.c_str(),perf.count,perf.skin/perf.count,perf.prepare/perf.count,perf.upload/perf.count,perf.maximum);perf=ModelPerf{};}
        if(modelObserved.insert("prepared:"+pf.asset->id).second)log("MODEL_PREPARED %s triangles=%zu slices=%zu deferred buckets=%u-%u",pf.asset->id.c_str(),size_t(pf.gpu->vertexCount/3),pf.gpu->slices.size(),unsigned(pf.bucketLow),unsigned(pf.bucketHigh));
    }
    if(pf.state!=3)return false;
    const int slice=pf.sliceOf[job.bucket-pf.bucketLow];if(slice<0)return false;
    job.geometry=pf.gpu;job.slice=size_t(slice);return true;
}
// ---------------------------------------------------------------- GPU path (model_gpu.h)
// pilot.ini gpu_models=0 or a device without hardware shader model 3: every model takes the CPU path below. Also per
// draw: anything the static mesh cannot express returns -1 from appendGpuJobs and goes the CPU way.
static bool modelGpuEnabled=true;
static std::vector<re3gpu::Entry> gpuList;static std::uint32_t gpuListSerial=1;
static bool gpuFlushing=false,gpuInJob=false,gpuBodySkinWanted=false;
static bool gpuPlainLight=false;   // props: the plain native light, as their CPU path (lighting.txt is for actors and doors)
// Doors (extra_model_integration.h): their own depth map (OTZ >> shift, 7 or 12 instead of 3, no native near cut) and light
static unsigned gpuBucketShift=3;static bool gpuNearCut=true;static const re3model::SculptedLighting* gpuDoorLight=nullptr;
static const std::vector<uint32_t>* gpuBodySkinOnly=nullptr;   // the overlay's anchors, when nothing else needs the body
static std::vector<re3model::SkinnedVertex> gpuOverlayBody;     // kept between frames: full size, anchors rewritten
static std::vector<std::weak_ptr<re3gpu::Draw>> gpuLiveDraws;
static std::shared_ptr<re3gpu::Draw> gpuLastBody;
static re3gpu::Stats gpuStats;
// ---------------------------------------------------------------- lighting round 2026-11-10: dynamic shadows, flash light
// User 10.11.2026: an experimental lighting with dynamic shadows of characters and enemies as the feature of the next big
// release, and muzzle flashes with volume light as in the Dino Crisis 2 project. What the game gives: per actor three light
// rows in world space (the room's lights as seen from that actor, context.worldLight) and a shadow object (actor+0x160: a
// soft black blob on the floor, its world y is the floor under the actor, flag 4 = drawn this frame). What is added:
//  - floor shadows: every HD draw of an actor (body, kit parts, weapon, harness) flattened along its key light onto the floor
//    plane under it, soft (tight near the feet, wide and lighter for what is high up), multiplied into the picture right
//    after the room background, so masks, models and effects come over it as over the floor itself. The native blob of such
//    an actor is not drawn. The light's elevation is kept above light_min_elevation: a low light would throw the shadow
//    across the walls of the picture (the floor plane is all the geometry there is);
//  - shadows on the models: a shadow map per actor along the same light (its own body and weapon, and the neighbours that
//    stand toward the light); a shadowed pixel loses most of the key light, the other lights and the ambient stay;
//  - muzzle flash: a point light on the HD models for 5 builds, a light on the floor under it, and the halo / hot core /
//    afterglow sprites over the native flash (fx_muzzle.h).
// pilot.ini: dynamic_shadows=0|1|2 (off, floor only, floor and models; F5 row), flash_light=0|1 (F5 row), shadow_strength
// (percent, 100), shadow_self_strength (percent, 75), light_min_elevation (degrees, 52), shadow_map_tile (1024 | 512),
// flash_light_gain (percent, 100). Needs the GPU path (gpu_models=1); the CPU path draws as before.
// Log: MODEL_LIGHTING ... (targets, shader failures), LIGHT_FX_STATS per 300 builds, LIGHT_ACTOR once per actor and room.
static int lightShadowMode=2;
// fix 2026-11-11d: lightShadowEdges (pilot.ini shadow_edges) is defined in proxy.cpp next to lightMaskShadowOn
static bool lightFlashOn=true;
// fx 2026-11-11f (user 11.11: "can the fire have volume effects like our muzzle flashes?"): the fire sources of the last effect
// loop as lights (fx_fire.h light::commit: a few clusters of flames / fireballs, this tick's flicker already in the colour).
// A draw takes ONE point light (model_gpu.h flashData): the strongest of the muzzle flash and these at its actor's place.
// pilot.ini fire_light=0|1 (F5 row "Light of fire"), fire_light_gain (percent, 100); pilot.command light-fire-0|1.
static bool lightFireOn=true;static float lightFireGain=1.f;
struct LightFire{re3model::Vec3 position{};float radius=0,colour[3]{},floorY=0,pool=0;};   // colour x power; pool = the share of it on the floor
static std::vector<LightFire> lightFires;static uint32_t lightFiresSerial=0;   // and the build of the effect loop that made them
static re3model::Vec3 lightActorCentre{};static bool lightActorCentreKnown=false;   // the actor being prepared: all its draws take the same light
static uint64_t lightFireDraws=0;
static double lightGlowJobMs=0;static uint64_t lightGlowJobs=0;   // drawLightJob: time and count of light sprite jobs (flash and fire)
static bool lightFiresNow(uint32_t serial){return lightFireOn&&!lightFires.empty()&&serial-lightFiresSerial<=3u;}
static re3gpu::LightingConfig lightConfig;
static float lightMinElevation=52.f,lightStrengthScale=1.f,lightFlashGain=1.f;
static std::shared_ptr<re3gpu::ShadowGroup> gpuShadowGroup;            // while an actor's jobs are prepared
static std::vector<std::shared_ptr<re3gpu::ShadowFrame>> lightFrames;  // the last builds, newest last
static std::unordered_map<const void*,uint32_t> lightNativeShadow;     // actor -> build that last saw its native shadow shown
static std::unordered_map<const void*,uint32_t> lightHdShadow;         // actor -> build of its last HD shadow
// A muzzle flash as a light: its place is fixed at the shot; build = the first model build after the shot (0 = not yet).
struct LightFlash{re3model::Vec3 position{};float radius=0,power=0,floorY=0;uint32_t build=0,born=0;};
static std::vector<LightFlash> lightFlashes;
static uint64_t lightGroupsMade=0,lightFramesDrawn=0,lightFlashCount=0,lightNativeHidden=0;
static bool lightOn(){return (lightShadowMode>0||lightFlashOn||lightFireOn)&&modelGpuEnabled&&!modelParity;}
// The colour of a native shadow object (+0x1C): black-ish = the shadow of a living actor; the two stains are a corpse's blood
// pool (808010) and the downed Nemesis' purple puddle (10AF10), which other modules replace.
// Release 1.50 (green blood): the creatures' green and olive stains are stains too (model_wounds.h stainKind); before, they
// counted as the black blob of a living actor and the lighting hid them - no pool at all under a dead spider in HD.
static bool lightPlainShadow(uint32_t colour){return re3wound::stainKind(colour)<0;}
static const float kLightFlashCurve[5]={1.f,0.8f,0.45f,0.2f,0.08f};
static const float kLightFlashColour[3]={1.f,0.74f,0.40f};
// The flash light of a build: the strongest one alive (age in builds).
static bool lightFlashNow(uint32_t serial,re3gpu::FlashLight& out){
    bool any=false;float best=0;
    for(auto& f:lightFlashes){if(!f.build)f.build=serial;const uint32_t age=serial-f.build;if(age>=5)continue;
        const float power=f.power*kLightFlashCurve[age]*lightFlashGain;if(power<=best)continue;best=power;any=true;
        out.position[0]=f.position.x;out.position[1]=f.position.y;out.position[2]=f.position.z;out.radius=f.radius;out.floorY=f.floorY;out.fresh=age==0;
        for(unsigned k=0;k<3;++k)out.colour[k]=kLightFlashColour[k]*power;}
    return any;
}
static void lightAddFlash(const re3model::Vec3& position,float radius,float power,float floorY,uint32_t bornTick){
    if(!lightFlashOn)return;
    if(lightFlashes.size()>=24)lightFlashes.erase(lightFlashes.begin());
    LightFlash f;f.position=position;f.radius=radius;f.power=power;f.floorY=floorY;f.born=bornTick;lightFlashes.push_back(f);++lightFlashCount;
}
static std::shared_ptr<re3gpu::ShadowFrame> lightFrame(uint32_t serial,bool create){
    for(auto it=lightFrames.rbegin();it!=lightFrames.rend();++it)if((*it)->serial==serial)return *it;
    if(!create)return {};
    lightFrames.erase(std::remove_if(lightFrames.begin(),lightFrames.end(),[&](const std::shared_ptr<re3gpu::ShadowFrame>& f){return serial-f->serial>12;}),lightFrames.end());
    auto made=std::make_shared<re3gpu::ShadowFrame>();made->serial=serial;
    if(lightFlashOn){re3gpu::FlashLight flash;
        for(auto& f:lightFlashes){if(!f.build)f.build=serial;const uint32_t age=serial-f.build;if(age>=5)continue;
            flash.position[0]=f.position.x;flash.position[1]=f.position.y;flash.position[2]=f.position.z;flash.radius=f.radius;flash.floorY=f.floorY;flash.fresh=age==0;
            for(unsigned k=0;k<3;++k)flash.colour[k]=kLightFlashColour[k]*f.power*kLightFlashCurve[age]*lightFlashGain;
            made->flashes.push_back(flash);}}
    // fx 2026-11-11f: the floor under a fire: the same pool as a flash's, at its share of the light
    if(lightFiresNow(serial))for(const auto& f:lightFires){if(!(f.pool>0)||made->flashes.size()>=24)continue;re3gpu::FlashLight fire;
        fire.position[0]=f.position.x;fire.position[1]=f.position.y;fire.position[2]=f.position.z;fire.radius=f.radius;fire.floorY=f.floorY;fire.fresh=false;
        for(unsigned k=0;k<3;++k)fire.colour[k]=f.colour[k]*f.pool;made->flashes.push_back(fire);}
    lightFrames.push_back(made);return made;
}
// The shadow group of an actor about to be prepared: its key light, the floor under it and its bounds. Null: no shadow
// (shadows off, no direct light, or the game shows no shadow for it: flying and wall-crawling enemies, hidden actors).
static std::shared_ptr<re3gpu::ShadowGroup> lightBeginActor(const re3bridge::ActorContext& context,const re3model::NativeLighting& native,const std::vector<re3model::Matrix3x4>& bones,const std::string& name){
    if(!lightShadowMode||!lightOn()||bones.empty())return {};
    const auto* actor=static_cast<const uint8_t*>(context.actor);
    re3model::Vec3 feet{bones[0].m[3],bones[0].m[7],bones[0].m[11]};
    if(re3bridge::detail::Accessible(context.positionContext,12)){int32_t p[3];std::memcpy(p,context.positionContext,12);feet={float(p[0]),float(p[1]),float(p[2])};}
    float floorY=feet.y;bool wanted=false,blob=false;uint32_t shadowColour=0;unsigned shadowFlags=0;
    if(re3bridge::detail::Accessible(actor,0x164)){const auto* shadow=re3bridge::detail::Read<const uint8_t*>(actor,0x160);
        if(shadow&&re3bridge::detail::Accessible(shadow,0x20)){
            const uint32_t colour=re3bridge::detail::Read<uint32_t>(shadow,0x1c)&0xffffffu;
            // black = the shadow of a living actor: wanted while the game's last update of it showed it (the update's flag 4,
            // which lightOnNativeShadow takes away so that the blob is not drawn); a coloured stain = the pool of a corpse
            const bool shown=lightNativeShadow.find(actor)!=lightNativeShadow.end();
            shadowColour=colour;shadowFlags=shadow[0xe];
            blob=lightPlainShadow(colour);wanted=blob?(shown||(shadow[0xe]&4)!=0):true;
            const float y=float(re3bridge::detail::Read<int16_t>(shadow,0xa));if(std::abs(y-feet.y)<3000.f)floorY=y;}}
    if(!wanted)return {};
    float strength[3]{},ambient=0;unsigned key=0;re3model::Vec3 rows[3];
    for(unsigned i=0;i<3;++i){rows[i]={native.worldLight[i*3]/4096.f,native.worldLight[i*3+1]/4096.f,native.worldLight[i*3+2]/4096.f};
        float peak=0;for(unsigned k=0;k<3;++k)peak=(std::max)(peak,native.color[k*3+i]/4096.f);
        strength[i]=std::sqrt(re3model::Dot(rows[i],rows[i]))*peak;if(strength[i]>strength[key])key=i;}
    for(unsigned k=0;k<3;++k)ambient+=float(native.ambient[k])/4096.f/3.f;
    if(!(strength[key]>0.03f))return {};
    auto group=std::make_shared<re3gpu::ShadowGroup>();group->actor=context.actor;group->keyLight=key;
    const re3model::Vec3 toLight=re3model::Normalize(rows[key]);
    // the floor shadow's light stays above the minimum elevation (Y down: up = negative y)
    re3model::Vec3 floorDir=toLight;const float across=std::sqrt(floorDir.x*floorDir.x+floorDir.z*floorDir.z),rise=std::tan(lightMinElevation*3.14159265f/180.f);
    if(across<1e-4f)floorDir={0,-1,0};else if(-floorDir.y<across*rise)floorDir.y=-across*rise;
    floorDir=re3model::Normalize(floorDir);
    std::memcpy(group->toLight,&toLight,12);std::memcpy(group->floorDir,&floorDir,12);
    const float others=strength[0]+strength[1]+strength[2]-strength[key],share=strength[key]/(strength[key]+0.6f*others+(std::max)(0.f,ambient)+1e-3f);
    // run 2: 0.24..0.62 was hardly visible next to the native blob it replaces; now 0.5..0.85
    group->strength=(std::min)(0.85f,(std::max)(0.5f,0.45f+0.6f*share))*lightStrengthScale;
    re3model::Vec3 centre{};for(const auto& b:bones)centre=centre+re3model::Vec3{b.m[3],b.m[7],b.m[11]};centre=centre*(1.f/float(bones.size()));
    float radius=0;for(const auto& b:bones){const re3model::Vec3 d=re3model::Vec3{b.m[3],b.m[7],b.m[11]}-centre;radius=(std::max)(radius,std::sqrt(re3model::Dot(d,d)));}
    group->radius=(std::min)(3200.f,(std::max)(500.f,radius+450.f));std::memcpy(group->centre,&centre,12);
    group->floorY=floorY;group->feet[0]=feet.x;group->feet[1]=floorY;group->feet[2]=feet.z;
    ++lightGroupsMade;
    char note[96];sprintf_s(note,"light:%s:%x",name.c_str(),unsigned(*(uint16_t*)(gameBase+0x661fa8)));
    if(modelObserved.size()<4000&&modelObserved.insert(note).second)
        log("LIGHT_ACTOR %s actor=%p key=%u strengths=%.2f,%.2f,%.2f ambient=%.2f to_light=%.2f,%.2f,%.2f floor_dir=%.2f,%.2f,%.2f darkness=%.2f floor_y=%.0f root=%.0f,%.0f,%.0f radius=%.0f native=%s colour=%06x flags=%02x seen_by_hook=%u",name.c_str(),context.actor,key,
            strength[0],strength[1],strength[2],ambient,toLight.x,toLight.y,toLight.z,floorDir.x,floorDir.y,floorDir.z,group->strength,floorY,feet.x,feet.y,feet.z,group->radius,blob?"shadow":"stain",shadowColour,shadowFlags,unsigned(lightNativeShadow.find(actor)!=lightNativeShadow.end()));
    return group;
}
static void lightCommitActor(const std::shared_ptr<re3gpu::ShadowGroup>& group){
    if(!group||group->casters.empty())return;
    const uint32_t serial=re3bridge::BuildSerial();auto built=lightFrame(serial,true);
    built->groups.push_back(group);lightHdShadow[group->actor]=serial;
    if(!built->camera)for(const auto& weak:group->casters){const auto d=weak.lock();if(!d||d->skin==re3gpu::Skin::World)continue;
        built->camera=true;std::memcpy(built->cameraRows,d->cameraRows,sizeof(built->cameraRows));std::memcpy(built->origin,d->origin,sizeof(built->origin));
        built->bucketDepth=d->bucketDepth;   // fix 2026-11-11c
        built->h=d->h;built->offsetX=d->offsetX;built->offsetY=d->offsetY;built->pixelOffsetX=d->pixelOffsetX;built->pixelOffsetY=d->pixelOffsetY;break;}
}
// A draw of the actor being prepared: caster and receiver of its group, lit by the flash of this build.
// fx 2026-11-11f: how bright a point light is at a place: its peak colour x the shader's fall-off (1 - d / radius)^2
static float lightLevelAt(const re3gpu::FlashLight& l,const re3model::Vec3& at){
    const float dx=l.position[0]-at.x,dy=l.position[1]-at.y,dz=l.position[2]-at.z,a=(std::max)(0.f,1.f-std::sqrt(dx*dx+dy*dy+dz*dz)/(std::max)(1.f,l.radius));
    return (std::max)(l.colour[0],(std::max)(l.colour[1],l.colour[2]))*a*a;
}
// own: the middle of this draw (for draws outside an actor: props, doors)
static void lightAttach(const std::shared_ptr<re3gpu::Draw>& draw,bool caster,const re3model::Vec3* own=nullptr){
    if(gpuShadowGroup){draw->shadow=gpuShadowGroup;if(caster)gpuShadowGroup->casters.push_back(draw);}
    const uint32_t serial=re3bridge::BuildSerial();
    re3gpu::FlashLight light;bool have=false;
    if(lightFlashOn&&!lightFlashes.empty())have=lightFlashNow(serial,light);
    // fx 2026-11-11f: a fire that is stronger at this actor than the flash (or there is no flash): its light instead
    const re3model::Vec3* at=lightActorCentreKnown?&lightActorCentre:own;
    if(at&&lightFiresNow(serial)&&lightOn()){
        float level=have?lightLevelAt(light,*at):0.f;bool fire=false;
        for(const auto& f:lightFires){re3gpu::FlashLight l;l.position[0]=f.position.x;l.position[1]=f.position.y;l.position[2]=f.position.z;l.radius=f.radius;l.floorY=f.floorY;
            for(unsigned k=0;k<3;++k)l.colour[k]=f.colour[k];
            const float v=lightLevelAt(l,*at);if(v>level&&v>0.004f){light=l;level=v;have=true;fire=true;}}
        if(fire)++lightFireDraws;
        // the floor light needs the frame of this build and its camera, also when no actor casts a shadow
        if(draw->skin!=re3gpu::Skin::World){auto built=lightFrame(serial,true);
            if(!built->camera){built->camera=true;std::memcpy(built->cameraRows,draw->cameraRows,sizeof(built->cameraRows));std::memcpy(built->origin,draw->origin,sizeof(built->origin));
                built->bucketDepth=draw->bucketDepth;built->h=draw->h;built->offsetX=draw->offsetX;built->offsetY=draw->offsetY;built->pixelOffsetX=draw->pixelOffsetX;built->pixelOffsetY=draw->pixelOffsetY;}}
    }
    if(have){for(unsigned k=0;k<3;++k){draw->flash[k]=light.position[k];draw->flash[4+k]=light.colour[k];}draw->flash[3]=1.f/(std::max)(1.f,light.radius);}
}
// fix 2026-11-11c (user 11.11, warehouse R10102 catwalk: the floor shadow is missing in rectangles near the railing, cut off
// along straight lines): the shadow is multiplied into the picture right after the background, and a mask tile drawn later
// repaints that background without it - right for a tile in front of the shadowed floor, wrong for one that is not: the
// catwalk floor of R10102 is itself masks (strips that hide Jill when she walks UNDER the catwalk) whose slots lie behind
// the catwalk surface they show. So the shadow goes over such a tile again (ModelRenderer::shadowOverMask) when
//  - the tile's own ordering-table slot (proxy.cpp: the u16 array at A4BAA4) is not nearer than the floor plane of a caster
//    at the nearest corner / centre of the tile (slot = camera depth / bucketDepth of the frame, kLightMaskSlack slots of
//    slack); a zone-OT tile (slot >= 0x400) lies beyond the main room and always takes it. R10102 (RDT camera 2): catwalk
//    strips slot 185..650, each behind the floor of its own rows; railing / stairs in front (slot 135 against floor
//    200..300) keep cutting it;
//  - without a slot (tile not identified): it is drawn before that caster's first HD job (the ordering table runs far to
//    near), as the native blob shadow sorted at the actor's depth.
// Only inside the screen rectangle that caster's shadow can reach (the floor square of fadeEnd round its feet + the blur).
struct LightMaskCaster {const re3gpu::ShadowGroup* group=nullptr;float rect[4]{},floorY=0;bool reached=false;};
struct LightMaskCamera {bool valid=false;float inverse[9]{},eye[3]{},origin[3]{},h=256,offsetX=160,offsetY=120,pixelOffsetX=0,pixelOffsetY=0,bucketDepth=0;D3DVIEWPORT9 vp{};};
static std::vector<LightMaskCaster> lightMaskCasters;static LightMaskCamera lightMaskCamera;static unsigned lightMaskFrame=~0u;static bool lightMaskValid=false;
static std::uint64_t lightMaskTiles=0,lightMaskFailures=0,lightMaskInFront=0;
static constexpr int kLightMaskSlack=8;   // ordering-table slots (~32 world units each at zsf3 341)
static void lightMaskReached(const re3gpu::ShadowGroup* group){
    if(!lightMaskValid||!group)return;for(auto& c:lightMaskCasters)if(c.group==group)c.reached=true;
}
// camera of the frame for the per-pixel floor depth: the inverse of the 3x3 rows and the eye (world - origin)
static void lightMaskSetCamera(const re3gpu::ShadowFrame& f,const D3DVIEWPORT9& vp){
    auto& m=lightMaskCamera;m.valid=false;if(!f.camera||!(f.bucketDepth>0.f)||!(f.h>0.f))return;
    const float* r=f.cameraRows;
    const float a=r[0],b=r[1],c=r[2],d=r[4],e=r[5],g=r[6],h=r[8],i=r[9],k=r[10];
    const float A=e*k-g*i,B=-(d*k-g*h),C=d*i-e*h,det=a*A+b*B+c*C;if(!std::isfinite(det)||std::abs(det)<1e-12f)return;
    const float s=1.f/det;
    const float inv[9]={A*s,-(b*k-c*i)*s,(b*g-c*e)*s, B*s,(a*k-c*h)*s,-(a*g-c*d)*s, C*s,-(a*i-b*h)*s,(a*e-b*d)*s};
    std::memcpy(m.inverse,inv,sizeof(inv));
    for(unsigned row=0;row<3;++row)m.eye[row]=-(inv[row*3]*r[3]+inv[row*3+1]*r[7]+inv[row*3+2]*r[11]);
    std::memcpy(m.origin,f.origin,sizeof(m.origin));m.h=f.h;m.offsetX=f.offsetX;m.offsetY=f.offsetY;m.pixelOffsetX=f.pixelOffsetX;m.pixelOffsetY=f.pixelOffsetY;
    m.bucketDepth=f.bucketDepth;m.vp=vp;m.valid=true;
}
// camera depth of the floor plane y = floorY (world) seen at a target pixel; <= 0: that pixel looks above the horizon
static float lightMaskFloorDepth(float sx,float sy,float floorY){
    const auto& m=lightMaskCamera;const float W=float(m.vp.Width),H=float(m.vp.Height);
    const float px=((sx-float(m.vp.X)-m.pixelOffsetX)*320.f/W-m.offsetX)/m.h,py=((sy-float(m.vp.Y)-m.pixelOffsetY)*240.f/H-m.offsetY)/m.h;
    const float wy=m.inverse[3]*px+m.inverse[4]*py+m.inverse[5];if(std::abs(wy)<1e-9f)return -1.f;
    const float s=(floorY-m.origin[1]-m.eye[1])/wy;return std::isfinite(s)?s:-1.f;
}
// the screen rectangle (target pixels) a group's floor shadow can reach: the floor square of +-fadeEnd round its feet,
// plus the blur; the whole viewport when the camera is unknown or the square reaches behind it
static void lightMaskRect(const re3gpu::ShadowFrame& f,const re3gpu::ShadowGroup& g,const D3DVIEWPORT9& vp,float rect[4]){
    const float X=float(vp.X),Y=float(vp.Y),W=float(vp.Width),H=float(vp.Height),margin=0.03f*W;
    rect[0]=X;rect[1]=Y;rect[2]=X+W;rect[3]=Y+H;if(!f.camera)return;
    const float R=lightConfig.fadeEnd;const float* cam=f.cameraRows;float l=1e30f,t=1e30f,r=-1e30f,b=-1e30f;
    for(unsigned k=0;k<4;++k){
        const float wx=g.feet[0]+((k&1)?R:-R)-f.origin[0],wy=g.floorY-f.origin[1],wz=g.feet[2]+((k&2)?R:-R)-f.origin[2];
        const float cx=cam[0]*wx+cam[1]*wy+cam[2]*wz+cam[3],cy=cam[4]*wx+cam[5]*wy+cam[6]*wz+cam[7],cz=cam[8]*wx+cam[9]*wy+cam[10]*wz+cam[11];
        if(!(cz>=64.f))return;
        const float sx=(f.h*cx/cz+f.offsetX)*W/320.f+f.pixelOffsetX+X,sy=(f.h*cy/cz+f.offsetY)*H/240.f+f.pixelOffsetY+Y;
        if(!std::isfinite(sx)||!std::isfinite(sy))return;
        l=(std::min)(l,sx);r=(std::max)(r,sx);t=(std::min)(t,sy);b=(std::max)(b,sy);}
    // the feet and the actor above them lie inside the projected square; the shadow is blurred past it
    rect[0]=(std::max)(X,l-margin);rect[1]=(std::max)(Y,t-margin);rect[2]=(std::min)(X+W,r+margin);rect[3]=(std::min)(Y+H,b+margin);
}
// whether the tile takes this caster's shadow (see above)
static bool lightMaskBehind(const LightMaskCaster& c,const float tile[4],int maskDepth){
    if(maskDepth<0||!lightMaskCamera.valid)return !c.reached;
    if(maskDepth>=0x400)return true;
    float nearest=1e30f;
    const float xs[3]={tile[0],0.5f*(tile[0]+tile[2]),tile[2]},ys[3]={tile[1],0.5f*(tile[1]+tile[3]),tile[3]};
    for(float x:xs)for(float y:ys){const float z=lightMaskFloorDepth(x,y,c.floorY);if(z>0.f)nearest=(std::min)(nearest,z);}
    if(!(nearest<1e29f))return false;   // the floor is not seen in this tile
    return maskDepth>=int(nearest/lightMaskCamera.bucketDepth)-kLightMaskSlack;
}
// fix 2026-11-11d: the mask tiles one frame drew (target pixels, alpha texture, slot), for the next frame's floor shadow
// pass (ModelRenderer::renderMaskDepth: a mask nearer than the floor point hides its shadow). Kept with the camera they
// belong to; a frame of another camera, an old list or a device reset / release drops them. The list holds a reference to
// each texture (the scene may be unloaded meanwhile) and lets go of them before a reset or a device release.
static std::vector<re3model::ModelRenderer::MaskOccluder> lightMaskTileList;static unsigned lightMaskTileFrame=~0u;static uint32_t lightMaskTileCamera=0;
static uint32_t lightCameraKey(){return (uint32_t(*(uint16_t*)(gameBase+0x661fa6))<<16)|(uint32_t(*(uint16_t*)(gameBase+0x661fa8))<<8)|*(uint16_t*)(gameBase+0x661faa);}
static void lightMaskClearTiles(){for(auto& m:lightMaskTileList)if(m.cover)m.cover->Release();lightMaskTileList.clear();}
static void lightMaskRecord(float left,float top,float right,float bottom,IDirect3DTexture9* cover,float u0,float v0,float u1,float v1,int maskDepth){
    const uint32_t key=lightCameraKey();
    if(lightMaskTileFrame!=frame||lightMaskTileCamera!=key){lightMaskClearTiles();lightMaskTileFrame=frame;lightMaskTileCamera=key;}
    if(!cover||maskDepth<0||lightMaskTileList.size()>=1024)return;
    cover->AddRef();re3model::ModelRenderer::MaskOccluder m{{left,top,right,bottom},cover,{u0,v0,u1,v1},maskDepth};lightMaskTileList.push_back(m);
}
static void lightMaskForget(){modelRenderer.maskOccluders.clear();lightMaskClearTiles();lightMaskTileFrame=~0u;}
// proxy.cpp spriteHook, right after an HD mask tile was drawn (target pixels; cover = the texture holding its alpha;
// maskDepth = its ordering-table slot, -1 unknown)
static void lightShadowOverMask(float left,float top,float right,float bottom,IDirect3DTexture9* cover,float u0,float v0,float u1,float v1,int maskDepth){
    lightMaskRecord(left,top,right,bottom,cover,u0,v0,u1,v1,maskDepth);   // fix 2026-11-11d
    if(!lightMaskShadowOn||!lightMaskValid||lightMaskFrame!=frame||!cover||gpuFlushing||!gameDevice||!gogWrapper||!modelRenderer.maskShadowReady())return;
    const float tile[4]={left,top,right,bottom};
    float clip[4]={1e30f,1e30f,-1e30f,-1e30f};bool any=false,overlap=false;
    for(const auto& c:lightMaskCasters){const float* q=c.rect;
        if(!(q[0]<right&&left<q[2]&&q[1]<bottom&&top<q[3]))continue;overlap=true;
        if(!lightMaskBehind(c,tile,maskDepth))continue;
        clip[0]=(std::min)(clip[0],q[0]);clip[1]=(std::min)(clip[1],q[1]);clip[2]=(std::max)(clip[2],q[2]);clip[3]=(std::max)(clip[3],q[3]);any=true;}
    if(!any){if(overlap)++lightMaskInFront;return;}
    clip[0]=(std::max)(clip[0],left);clip[1]=(std::max)(clip[1],top);clip[2]=(std::min)(clip[2],right);clip[3]=(std::min)(clip[3],bottom);
    if(!(clip[2]>clip[0])||!(clip[3]>clip[1]))return;
    auto dd=gogWrapper;
    {auto critical=reinterpret_cast<CRITICAL_SECTION*>(dd+0x181fb0);EnterCriticalSection(critical);((void(__cdecl*)())(dd+0x45b30))();LeaveCriticalSection(critical);}
    bool ownScene=!*(uint32_t*)(dd+0x181fe4);if(ownScene&&FAILED(gameDevice->BeginScene()))return;
    const float uv[4]={u0,v0,u1,v1};
    gpuFlushing=true;const HRESULT hr=modelRenderer.shadowOverMask(tile,clip,cover,uv);gpuFlushing=false;
    if(ownScene)gameDevice->EndScene();
    if(hr==S_OK)++lightMaskTiles;
    else if(FAILED(hr)&&!re3model::IsTransientDrawStatus(hr)&&++lightMaskFailures==1)log("LIGHT_MASK_SHADOW_FAILED hr=%08lx (%s)",hr,modelRenderer.gpuShaderError().c_str());
}
// fix 2026-11-11d (user 11.11: shadows running past the floor -> cut them at the floor edge and lay the cut part on the
// walls; F5 "Shadow at floor edges" = pilot.ini shadow_edges 0 endless floor / 1 cut / 2 cut + walls): the room's floor
// model baked from its collision data (tools\rdt_floor\bake_floors.py over rdt_sca.RoomModel: the exe's ground query with
// see-through railings / invisible barriers opened -> model-pack\floors\<room>.r3floor): per walkable height the floor
// cells numbered by connected area, the wall faces bordering each area, and the solids that can hide the floor from the
// camera. Per actor and frame: the area under its feet at its floor height (no file, no such height or the feet off the
// floor - stairs, ramps -: nothing, the endless plane as before), the blocks between it and the eye (never one holding the
// eye) and, for 2, up to 4 wall faces near it that its light falls on and the camera sees.
struct LightFloorLevel {int y=0;std::vector<uint16_t> labels;std::vector<std::pair<re3gpu::ShadowFace,uint16_t>> faces;};
struct LightRoomFloors {uint32_t key=~0u;bool valid=false;int x0=0,z0=0,cell=64,nx=0,nz=0;std::vector<re3gpu::ShadowBlock> blocks;std::vector<LightFloorLevel> levels;
    std::vector<std::pair<uint32_t,std::shared_ptr<const re3gpu::FloorArea>>> areas;};
static LightRoomFloors lightFloors;
static std::uint64_t lightFloorHits=0,lightFloorMisses=0;
static void lightLoadRoomFloors(){
    const uint32_t stage=*(uint16_t*)(gameBase+0x661fa6),room=*(uint16_t*)(gameBase+0x661fa8),key=(stage<<8)|(room&0xff);
    if(lightFloors.key==key)return;
    lightFloors=LightRoomFloors{};lightFloors.key=key;
    char name[16];sprintf_s(name,"R%X%02X",unsigned(stage+1)&0xf,unsigned(room&0xff));
    const std::string path=root+"/model-pack/floors/"+name+".r3floor";
    std::ifstream in(path,std::ios::binary);if(!in){log("LIGHT_FLOORS %s none: shadows on the endless floor",name);return;}
    const std::vector<char> b((std::istreambuf_iterator<char>(in)),std::istreambuf_iterator<char>());
    std::size_t o=0;bool bad=false;
    auto rd=[&](void* dst,std::size_t n){if(bad||o+n>b.size()){bad=true;std::memset(dst,0,n);return;}std::memcpy(dst,b.data()+o,n);o+=n;};
    char magic[4];uint16_t version=0,levels=0,cell=0,nx=0,nz=0,blocks=0;int32_t x0=0,z0=0;
    rd(magic,4);rd(&version,2);rd(&levels,2);rd(&x0,4);rd(&z0,4);rd(&cell,2);rd(&nx,2);rd(&nz,2);rd(&blocks,2);
    if(bad||std::memcmp(magic,"R3FL",4)||version!=1||!cell||!nx||!nz||nx>4096||nz>4096){log("LIGHT_FLOORS %s unreadable header",name);return;}
    auto& F=lightFloors;F.x0=x0;F.z0=z0;F.cell=cell;F.nx=nx;F.nz=nz;
    for(unsigned k=0;k<blocks&&!bad;++k){float v[10];rd(v,40);re3gpu::ShadowBlock s;std::memcpy(s.q,v,32);s.top=v[8];s.bottom=v[9];F.blocks.push_back(s);}
    for(unsigned l=0;l<levels&&!bad;++l){
        int32_t y=0;uint16_t areas=0,faces=0;uint32_t runs=0;rd(&y,4);rd(&areas,2);rd(&faces,2);rd(&runs,4);
        LightFloorLevel L;L.y=y;L.labels.assign(std::size_t(nx)*nz,0);std::size_t p=0;
        for(uint32_t r=0;r<runs&&!bad;++r){uint16_t length=0,label=0;rd(&length,2);rd(&label,2);if(p+length>L.labels.size()){bad=true;break;}std::fill_n(L.labels.begin()+p,length,label);p+=length;}
        for(unsigned f=0;f<faces&&!bad;++f){float v[8];uint16_t label=0,pad=0;rd(v,32);rd(&label,2);rd(&pad,2);
            re3gpu::ShadowFace face;face.a[0]=v[0];face.a[1]=v[1];face.b[0]=v[2];face.b[1]=v[3];face.n[0]=v[4];face.n[1]=v[5];face.top=v[6];face.bottom=v[7];L.faces.push_back({face,label});}
        F.levels.push_back(std::move(L));}
    if(bad){log("LIGHT_FLOORS %s truncated: shadows on the endless floor",name);lightFloors=LightRoomFloors{};lightFloors.key=key;return;}
    F.valid=true;std::string ys;for(const auto& L:F.levels)ys+=(ys.empty()?"":",")+std::to_string(L.y);
    log("LIGHT_FLOORS %s heights=%s blocks=%u grid=%ux%u cell=%u",name,ys.c_str(),unsigned(F.blocks.size()),unsigned(nx),unsigned(nz),unsigned(cell));
}
static bool lightQuadHolds(const float* q,float x,float z){
    float lo=1e30f,hi=-1e30f;
    for(int k=0;k<4;++k){const float ax=q[k*2],az=q[k*2+1],bx=q[(k+1)%4*2],bz=q[(k+1)%4*2+1];const float s=(bx-ax)*(z-az)-(bz-az)*(x-ax);lo=(std::min)(lo,s);hi=(std::max)(hi,s);}
    return lo>=-1.f||hi<=1.f;
}
static std::shared_ptr<const re3gpu::ShadowReceivers> lightReceivers(const re3gpu::ShadowGroup& g,const float eye[3]){
    if(lightShadowEdges<=0)return nullptr;
    lightLoadRoomFloors();auto& F=lightFloors;if(!F.valid)return nullptr;
    int level=-1;for(std::size_t i=0;i<F.levels.size();++i)if(std::abs(float(F.levels[i].y)-g.floorY)<=60.f){level=int(i);break;}
    if(level<0){++lightFloorMisses;return nullptr;}
    const auto& L=F.levels[level];
    const int ci=int(std::floor((g.feet[0]-float(F.x0))/float(F.cell))),cj=int(std::floor((g.feet[2]-float(F.z0))/float(F.cell)));
    uint16_t label=0;
    for(int r=0;r<=3&&!label;++r)for(int dj=-r;dj<=r&&!label;++dj)for(int di=-r;di<=r&&!label;++di){const int i=ci+di,j=cj+dj;if(i>=0&&i<F.nx&&j>=0&&j<F.nz)label=L.labels[std::size_t(j)*F.nx+i];}
    if(!label){++lightFloorMisses;return nullptr;}
    const uint32_t key=(uint32_t(level)<<16)|label;std::shared_ptr<const re3gpu::FloorArea> area;
    for(const auto& a:F.areas)if(a.first==key){area=a.second;break;}
    if(!area){auto a=std::make_shared<re3gpu::FloorArea>();a->x0=F.x0;a->z0=F.z0;a->cell=F.cell;a->nx=F.nx;a->nz=F.nz;a->inside.resize(L.labels.size());
        for(std::size_t k=0;k<L.labels.size();++k)a->inside[k]=L.labels[k]==label?255:0;
        area=a;F.areas.push_back({key,area});}
    auto rc=std::make_shared<re3gpu::ShadowReceivers>();rc->mode=lightShadowEdges;rc->area=area;++lightFloorHits;
    // blocks: in the box spanned by the eye and the actor's shadow square, nearest to the feet first
    const float R=lightConfig.fadeEnd+600.f,fx=g.feet[0],fz=g.feet[2];
    const float bx0=(std::min)(eye[0],fx-R),bx1=(std::max)(eye[0],fx+R),bz0=(std::min)(eye[2],fz-R),bz1=(std::max)(eye[2],fz+R);
    std::vector<std::pair<float,const re3gpu::ShadowBlock*>> nearBlocks;
    for(const auto& k:F.blocks){float x0=1e30f,x1=-1e30f,z0=1e30f,z1=-1e30f;
        for(int c=0;c<4;++c){x0=(std::min)(x0,k.q[c*2]);x1=(std::max)(x1,k.q[c*2]);z0=(std::min)(z0,k.q[c*2+1]);z1=(std::max)(z1,k.q[c*2+1]);}
        if(x1<bx0||x0>bx1||z1<bz0||z0>bz1)continue;
        if(eye[1]>=k.top&&eye[1]<=k.bottom&&lightQuadHolds(k.q,eye[0],eye[2]))continue;
        const float dx=(std::max)(0.f,(std::max)(x0-fx,fx-x1)),dz=(std::max)(0.f,(std::max)(z0-fz,fz-z1));nearBlocks.push_back({dx*dx+dz*dz,&k});}
    std::sort(nearBlocks.begin(),nearBlocks.end(),[](const auto& a,const auto& b){return a.first<b.first;});
    for(std::size_t k=0;k<nearBlocks.size()&&k<32;++k)rc->blocks.push_back(*nearBlocks[k].second);
    if(lightShadowEdges>=2){
        std::vector<std::pair<float,re3gpu::ShadowFace>> faces;
        const float lx=g.floorDir[0],lz=g.floorDir[2];
        for(const auto& f:L.faces){if(f.second!=label)continue;const auto& s=f.first;
            const float ex=s.b[0]-s.a[0],ez=s.b[1]-s.a[1],len2=(std::max)(1.f,ex*ex+ez*ez);
            const float t=(std::max)(0.f,(std::min)(1.f,((fx-s.a[0])*ex+(fz-s.a[1])*ez)/len2));
            const float dx=fx-(s.a[0]+t*ex),dz=fz-(s.a[1]+t*ez),d2=dx*dx+dz*dz;if(d2>R*R)continue;
            if((fx-s.a[0])*s.n[0]+(fz-s.a[1])*s.n[1]<50.f)continue;                 // the actor in front of it
            if(lx*s.n[0]+lz*s.n[1]<0.1f)continue;                                     // its light falls on it
            if((eye[0]-s.a[0])*s.n[0]+(eye[2]-s.a[1])*s.n[1]<=0.f)continue;            // the camera sees its front
            faces.push_back({d2,s});}
        std::sort(faces.begin(),faces.end(),[](const auto& a,const auto& b){return a.first<b.first;});
        for(std::size_t k=0;k<faces.size()&&k<4;++k)rc->faces.push_back(faces[k].second);
    }
    return rc;
}
// Right after the room background of a frame (proxy.cpp backgroundHook): the shadow maps and floor shadows of the build in
// the renderer's queue, the floor light of its flashes. The in-between frame comes here too and blends the palettes.
static void lightAfterBackground(void* renderer){
    lightMaskValid=false;lightMaskCasters.clear();   // fix 2026-11-11c: set again once this frame's floor shadow is down
    if(!lightOn()||!modelActive||!enabled||gpuFlushing||!gameDevice||!gogWrapper||lightFrames.empty())return;
    bool mode=false;uint32_t serial=0;
    if(!re3bridge::detail::QueuedMode(renderer,mode,serial)||!mode)return;
    const auto shadowFrame=lightFrame(serial,false);if(!shadowFrame||(shadowFrame->groups.empty()&&shadowFrame->flashes.empty()))return;
    const double started=modelClockMs();
    flushGame(renderer);auto dd=gogWrapper;
    {auto critical=reinterpret_cast<CRITICAL_SECTION*>(dd+0x181fb0);EnterCriticalSection(critical);((void(__cdecl*)())(dd+0x45b30))();LeaveCriticalSection(critical);}
    bool ownScene=!*(uint32_t*)(dd+0x181fe4);if(ownScene&&FAILED(gameDevice->BeginScene()))return;
    re3gpu::LightingConfig config=lightConfig;config.floor=lightShadowMode>=1;config.self=lightShadowMode>=2;config.pool=lightFlashOn||lightFireOn;
    // fix 2026-11-11d: the masks of the last frames of this camera hide the floor shadow behind them
    modelRenderer.maskOcclusion=lightMaskShadowOn;
    if(lightMaskTileCamera!=lightCameraKey()||frame-lightMaskTileFrame>4u)lightMaskClearTiles();
    if(lightMaskShadowOn)modelRenderer.maskOccluders=lightMaskTileList;else modelRenderer.maskOccluders.clear();
    if(lightShadowEdges<=0){for(auto& gp:shadowFrame->groups)if(gp)gp->receivers=nullptr;}   // fix 2026-11-11d3: the endless floor, nothing to look up
    else{float eye[3]{};const bool eyeKnown=re3model::ModelRenderer::frameEye(*shadowFrame,eye);   // fix 2026-11-11d: the floor model round each actor
        for(auto& gp:shadowFrame->groups)if(gp)gp->receivers=eyeKnown?lightReceivers(*gp,eye):nullptr;}
    gpuFlushing=true;
    const HRESULT hr=modelRenderer.renderLighting(*shadowFrame,fps60Pass?fps60PassWeight:1.f,config,gpuStats);
    gpuFlushing=false;modelRenderer.maskOccluders.clear();   // fix 2026-11-11d: not kept past this pass (the list owns the references)
    if(ownScene)gameDevice->EndScene();
    ++lightFramesDrawn;
    if(SUCCEEDED(hr)&&modelRenderer.maskShadowReady()){   // fix 2026-11-11c: the casters whose shadow went down, for the masks after it
        D3DVIEWPORT9 vp{};gameDevice->GetViewport(&vp);lightMaskSetCamera(*shadowFrame,vp);
        for(const auto& gp:shadowFrame->groups){if(!gp||gp->casters.empty()||!(gp->strength>0.01f))continue;
            LightMaskCaster c;c.group=gp.get();c.floorY=gp->floorY;lightMaskRect(*shadowFrame,*gp,vp,c.rect);lightMaskCasters.push_back(c);}
        lightMaskFrame=frame;lightMaskValid=!lightMaskCasters.empty();}
    const double spent=modelClockMs()-started;if(fps60Pass)fps60PassDrawMs+=spent;else modelFrameDrawMs+=spent;
    if(FAILED(hr)&&!re3model::IsTransientDrawStatus(hr)&&modelObserved.insert("lighting-failed").second){
        log("LIGHT_FX_FAILED hr=%08lx: dynamic shadows and the flash light are off for this session (%s)",hr,modelRenderer.gpuShaderError().c_str());lightShadowMode=0;lightFlashOn=false;}
}
// Light sprites of a muzzle flash (fx_muzzle.h): a job in the ordering table at the flash's depth.
static bool drawLightJob(ModelJob& job,void* renderer){
    if(!job.glow||job.glow->empty()||!gameDevice)return true;
    if(fps60Pass&&job.glowFresh)return true;   // born in this build: not in the in-between frame before it (as the native flash)
    struct GlowCost{double started=modelClockMs();~GlowCost(){lightGlowJobMs+=modelClockMs()-started;++lightGlowJobs;}} glowCost;   // fx 2026-11-11f
    gpuFlushPending();
    flushGame(renderer);auto dd=gogWrapper;if(!dd)return false;
    {auto critical=reinterpret_cast<CRITICAL_SECTION*>(dd+0x181fb0);EnterCriticalSection(critical);((void(__cdecl*)())(dd+0x45b30))();LeaveCriticalSection(critical);}
    bool ownScene=!*(uint32_t*)(dd+0x181fe4);if(ownScene&&FAILED(gameDevice->BeginScene()))return false;
    D3DVIEWPORT9 viewport{};gameDevice->GetViewport(&viewport);
    static std::vector<re3gpu::GlowQuad> placed;placed=*job.glow;for(auto& q:placed){q.x+=float(viewport.X);q.y+=float(viewport.Y);}
    gpuFlushing=true;
    const HRESULT hr=modelRenderer.drawGlow(placed.data(),placed.size(),job.glowGain);
    gpuFlushing=false;
    if(ownScene)gameDevice->EndScene();
    return SUCCEEDED(hr)||re3model::IsTransientDrawStatus(hr);
}
// fx 2026-11-11e: a slime body (fx_nemesis_cloud.h slimeUpdate): a job in the ordering table at its depth, drawn into the
// current target and the HD models' depth buffer; the in-between frame of the 60 fps mode blends the build before with this one.
static bool drawSlimeJob(ModelJob& job,void* renderer){
    if(!job.slime||!gameDevice)return true;
    gpuFlushPending();
    flushGame(renderer);auto dd=gogWrapper;if(!dd)return false;
    {auto critical=reinterpret_cast<CRITICAL_SECTION*>(dd+0x181fb0);EnterCriticalSection(critical);((void(__cdecl*)())(dd+0x45b30))();LeaveCriticalSection(critical);}
    bool ownScene=!*(uint32_t*)(dd+0x181fe4);if(ownScene&&FAILED(gameDevice->BeginScene()))return false;
    gpuFlushing=true;
    const HRESULT hr=modelRenderer.drawSlime(*job.slime,fps60Pass?fps60PassWeight:1.f);
    gpuFlushing=false;
    if(ownScene)gameDevice->EndScene();
    return SUCCEEDED(hr)||re3model::IsTransientDrawStatus(hr);
}
static void lightLoadConfig(){
    const std::string ini=root+"\\pilot.ini";
    auto percent=[&](const char* key,int def,int lo,int hi){return float((std::max)(lo,(std::min)(hi,int(GetPrivateProfileIntA("pilot",key,def,ini.c_str())))))/100.f;};
    lightShadowMode=(std::max)(0,(std::min)(2,int(GetPrivateProfileIntA("pilot","dynamic_shadows",2,ini.c_str()))));
    lightFlashOn=GetPrivateProfileIntA("pilot","flash_light",1,ini.c_str())!=0;
    lightStrengthScale=percent("shadow_strength",100,0,200);
    modelRenderer.lightingSelfStrength=percent("shadow_self_strength",75,0,100);
    lightFlashGain=percent("flash_light_gain",100,0,300);
    lightFireOn=GetPrivateProfileIntA("pilot","fire_light",1,ini.c_str())!=0;lightFireGain=percent("fire_light_gain",100,0,300);   // fx 2026-11-11f
    log("LIGHT_FX fire_light=%d fire_light_gain=%.2f (fx 2026-11-11f: halo, model and floor light of the native fire effects)",int(lightFireOn),lightFireGain);
    lightMinElevation=float((std::max)(20,(std::min)(85,int(GetPrivateProfileIntA("pilot","light_min_elevation",52,ini.c_str())))));
    lightConfig.tileSize=GetPrivateProfileIntA("pilot","shadow_map_tile",1024,ini.c_str())>=1024?1024u:512u;
    lightMaskShadowOn=GetPrivateProfileIntA("pilot","shadow_over_masks",1,ini.c_str())!=0;   // fix 2026-11-11c
    modelRenderer.leatherOn=GetPrivateProfileIntA("pilot","leather_fx",1,ini.c_str())!=0;   // fx 2026-11-11e: Leather materials (Nemesis' suit)
    lightShadowEdges=0;   // fix 2026-11-11d3 (user 11.11: the cut modes have problems in many places, not offered): pilot.ini shadow_edges is not read; QA command light-edges-1|2 still switches
    log("LIGHT_FX dynamic_shadows=%d flash_light=%d shadow_strength=%.2f shadow_self_strength=%.2f light_min_elevation=%.0f shadow_map_tile=%u flash_light_gain=%.2f (lighting round 2026-11-10; needs gpu_models=1)",
        lightShadowMode,int(lightFlashOn),lightStrengthScale,modelRenderer.lightingSelfStrength,lightMinElevation,lightConfig.tileSize,lightFlashGain);
    log("LIGHT_FX shadow_over_masks=%d shadow_edges=%d (fix 2026-11-11c/d: masks hide / keep the floor shadow; 0 endless floor, 1 cut at the floor edge, 2 + walls)",int(lightMaskShadowOn),lightShadowEdges);
}
// once per build (beginModelBuild): the renderer's switches follow the menu, old flashes and actors go, statistics
static void lightBeginBuild(uint32_t serial){
    if(lightShadowRequest>=0){lightShadowMode=lightShadowRequest;lightShadowRequest=-1;log("LIGHT_FX dynamic_shadows=%d (command)",lightShadowMode);}
    if(lightFlashRequest>=0){lightFlashOn=lightFlashRequest!=0;lightFlashRequest=-1;log("LIGHT_FX flash_light=%d (command)",int(lightFlashOn));}
    if(lightFireRequest>=0){lightFireOn=lightFireRequest!=0;lightFireRequest=-1;log("LIGHT_FX fire_light=%d (command)",int(lightFireOn));}   // fx 2026-11-11f
    modelRenderer.lightingFx=lightOn()&&(lightShadowMode>=2||lightFlashOn||lightFiresNow(serial));modelRenderer.lightingSelf=lightShadowMode>=2;
    lightFlashes.erase(std::remove_if(lightFlashes.begin(),lightFlashes.end(),[&](const LightFlash& f){return f.build&&serial-f.build>8;}),lightFlashes.end());
    static uint32_t lightRoom=~0u;const uint32_t roomNow=(uint32_t(*(uint16_t*)(gameBase+0x661fa6))<<16)|*(uint16_t*)(gameBase+0x661fa8);
    if(roomNow!=lightRoom){lightRoom=roomNow;lightNativeShadow.clear();lightHdShadow.clear();lightFlashes.clear();lightFires.clear();}   // actor slots are reused
    if(serial%300==0){
        if(modelRenderer.lightingPasses){const double n=double(modelRenderer.lightingPasses);
            log("LIGHT_FX_STATS builds=300 passes=%llu groups=%llu caster_draws_per_pass=%.1f shadow_tiles_per_pass=%.1f ms_per_pass=%.3f flashes=%llu native_shadows_hidden=%llu mode=%d flash=%d mask_tiles_per_pass=%.1f mask_in_front_per_pass=%.1f mask_failures=%llu camera_slot=%.1f occlusion_passes=%llu occluder_tiles_per_pass=%.1f edges=%d cut_groups=%llu wall_draws=%llu floor_hits=%llu floor_misses=%llu",
                (unsigned long long)modelRenderer.lightingPasses,(unsigned long long)lightGroupsMade,double(modelRenderer.lightingCasters)/n,double(modelRenderer.lightingTiles)/n,modelRenderer.lightingMs/n,
                (unsigned long long)lightFlashCount,(unsigned long long)lightNativeHidden,lightShadowMode,int(lightFlashOn),double(lightMaskTiles)/n,double(lightMaskInFront)/n,(unsigned long long)lightMaskFailures,lightMaskCamera.valid?lightMaskCamera.bucketDepth:0.f,
                (unsigned long long)modelRenderer.maskOcclusionPasses,modelRenderer.maskOcclusionPasses?double(modelRenderer.maskOcclusionTiles)/double(modelRenderer.maskOcclusionPasses):0.0,
                lightShadowEdges,(unsigned long long)modelRenderer.clipGroups,(unsigned long long)modelRenderer.clipFacePasses,(unsigned long long)lightFloorHits,(unsigned long long)lightFloorMisses);
            lightMaskTiles=0;lightMaskInFront=0;modelRenderer.maskOcclusionPasses=modelRenderer.maskOcclusionTiles=0;modelRenderer.clipGroups=modelRenderer.clipFacePasses=0;lightFloorHits=lightFloorMisses=0;
            modelRenderer.lightingPasses=modelRenderer.lightingCasters=modelRenderer.lightingTiles=0;modelRenderer.lightingMs=0;lightGroupsMade=0;lightFlashCount=0;lightNativeHidden=0;}}
}
// The native shadow update of an actor just ran (blood_fx.h shadowHook, black shadows only): whether it shows the shadow
// (flag 4) is remembered until its next update - an actor frozen by an event keeps its shadow - and the blob itself is not
// drawn while that actor has an HD shadow.
static void lightOnNativeShadow(std::uint8_t* shadow,const void* actor){
    if(!actor)return;
    if(!(shadow[0xe]&4)){lightNativeShadow.erase(actor);return;}
    const uint32_t serial=re3bridge::BuildSerial();lightNativeShadow[actor]=serial;
    if(!lightShadowMode||!lightOn())return;
    const auto hd=lightHdShadow.find(actor);
    if(hd!=lightHdShadow.end()&&serial-hd->second<=2){shadow[0xe]=std::uint8_t(shadow[0xe]&~4u);++lightNativeHidden;}
}
static bool gpuPathOn(){
    if(!modelGpuEnabled||modelParity)return false;
    std::string why;const bool usable=modelRenderer.gpuUsable(&why);
    if(!usable&&!why.empty())log("MODEL_GPU_UNAVAILABLE %s; HD models stay on the CPU path",why.c_str());
    return usable;
}
static re3gpu::Mesh* gpuMeshOf(ModelAsset& asset){
    if(asset.gpu)return asset.gpu.get();if(asset.gpuFailed)return nullptr;
    std::vector<uint8_t> deformed(asset.mesh.vertices.size(),0);
    for(const auto& pt:asset.skirt.points)deformed[pt.vertex]=1;
    if(modelFaceEnabled&&asset.face.Valid())for(const auto v:asset.face.Affected())deformed[v]=1;
    if(asset.affineDualQuaternion)for(const auto& e:asset.shoulderCorrective.Entries())deformed[e.vertexIndex]=1;
    const auto lit=re3model::AssetLightingStore().find(asset.id);
    const std::vector<uint8_t>* occlusion=lit!=re3model::AssetLightingStore().end()&&lit->second.sculpted&&!lit->second.occlusion.empty()?&lit->second.occlusion:nullptr;
    HRESULT hr=S_OK;asset.gpu=re3gpu::BuildMesh(modelRenderer.device(),asset.mesh,deformed,occlusion,asset.poseWeights.valid?&asset.poseWeights:nullptr,asset.affineDualQuaternion,&hr);
    if(!asset.gpu){asset.gpuFailed=true;log("MODEL_GPU_MESH_FAILED %s hr=%08lx; CPU path",asset.id.c_str(),hr);return nullptr;}
    // This opt-in tag belongs only to the GPU copy. Shoulder/face validation
    // continues to compare the unmodified source mesh to its disk image.
    if(asset.jillBody&&asset.affineDualQuaternion){
        asset.gpu->reginaLeather=asset.id=="jill-pl06"||asset.id=="jill-pl06-headless";
        unsigned count=0;
        for(size_t m=0;m<asset.mesh.materials.size();++m){
            const auto& material=asset.mesh.materials[m];
            const bool beret=asset.id=="jill-pl03" && material.stpPath=="beret-matte.png";
            if((!beret && material.stpPath!="fabric.png")||(material.flags&~uint32_t(re3model::TwoSided|re3model::AlphaCutout)))continue;
            asset.gpu->materialFlags[m]|=re3model::Fabric;
            ++count;
        }
        if(count)log("MODEL_FABRIC %s materials=%u source=%s",asset.id.c_str(),count,
            asset.id=="jill-pl03"&&count>1?"fabric.png+beret-matte.png":"fabric.png");
    }
    log("MODEL_GPU_MESH %s vertices=%u dynamic=%zu morphed=%zu pose=%u kb=%zu",asset.id.c_str(),asset.gpu->vertexCount,asset.gpu->dynamicSource.size(),asset.gpu->morphed.size(),unsigned(asset.gpu->pose!=nullptr),asset.gpu->bytes>>10);
    return asset.gpu.get();
}
static std::shared_ptr<re3gpu::IndexSet> gpuIndices(ModelAsset& asset,re3gpu::Mesh& mesh,uint32_t keep){
    if(keep==0xffffffffu)return mesh.base;
    const auto hit=mesh.variants.find(keep);if(hit!=mesh.variants.end())return hit->second;
    HRESULT hr=S_OK;auto set=re3gpu::BuildIndices(modelRenderer.device(),asset.mesh,mesh,&asset.triangleBone,keep,&hr);
    if(!set)log("MODEL_GPU_INDICES_FAILED %s keep=%x hr=%08lx",asset.id.c_str(),keep,hr);else mesh.variants[keep]=set;
    return set;
}
// The CPU skin of a body, for what still needs its vertices: a wound's ray cast (only in the frame of a hit) and overlay anchors.
static bool gpuCpuSkin(const ModelAsset& asset,const std::vector<re3model::Matrix3x4>& bones,std::vector<re3model::SkinnedVertex>& out,std::string& error){
    bool okay=asset.affineDualQuaternion?re3affine::SkinAffineDualQuaternionCorrected(asset.mesh,bones,asset.shoulderCorrective,out,&error,nullptr,nullptr,gpuBodySkinOnly):re3model::Skin(asset.mesh,bones,out,&error);
    if(okay&&asset.poseWeights.valid){float factors[2]{};okay=re3poseweights::Apply(asset.poseWeights,asset.mesh,bones,out,factors,&error);}
    return okay;
}
static uint64_t fps60DrawKey(const void* asset){
    unsigned occurrence=0;bool found=false;
    for(auto& entry:fps60Occurrences)if(entry.first==asset){occurrence=++entry.second;found=true;break;}
    if(!found)fps60Occurrences.push_back({asset,0});
    return re3fps60::Key(fps60Actor,asset,occurrence);
}
static void gpuQueueJobs(const std::shared_ptr<re3gpu::Draw>& draw,const std::string& name,re3bridge::ActorPlan& plan){
    const unsigned count=unsigned(draw->bucketHigh)-draw->bucketLow+1;
    auto jobs=std::make_shared<std::vector<ModelJob>>(count);std::shared_ptr<void> keep=jobs;
    for(unsigned i=0;i<count;++i){auto& job=(*jobs)[i];job.gpu=draw;job.bucket=uint16_t(draw->bucketHigh-i);job.name=name;plan.jobs.push_back({job.bucket,reinterpret_cast<uintptr_t>(&job),keep});}
    if(gpuLiveDraws.size()>1024)gpuLiveDraws.erase(std::remove_if(gpuLiveDraws.begin(),gpuLiveDraws.end(),[](const std::weak_ptr<re3gpu::Draw>& w){return w.expired();}),gpuLiveDraws.end());
    gpuLiveDraws.push_back(draw);
}
// fix 2026-11-08 (wall split, kWallSplit): the room side of the plane keeps its buckets up to frontMax; an actor near the
// wall also gets a copy at the slot behind the wall masks that keeps only what lies beyond the plane.
static void gpuAddJobs(const std::shared_ptr<re3gpu::Draw>& draw,const std::string& name,re3bridge::ActorPlan& plan);
// fix 2026-11-08 (bone split, WallSplitRule::beyondBones): `back` (those bones) whole at the beyond slot, `front` whole at
// the room side (buckets up to frontMax); no plane clip on either.
static void gpuAddBoneSplit(const std::shared_ptr<re3gpu::Draw>& draw,const std::shared_ptr<re3gpu::IndexSet>& front,const std::shared_ptr<re3gpu::IndexSet>& back,const std::string& name,re3bridge::ActorPlan& plan){
    const auto* r=gpuWallSplit.rule;
    if(back&&r->beyond<=re3bridge::kMaxBucket){auto legs=std::make_shared<re3gpu::Draw>(*draw);legs->indices=back;legs->chunkDepth.clear();
        legs->bucketHigh=legs->bucketLow=r->beyond;legs->nearClosed=false;legs->wallSide=0;legs->ownDepth=true;gpuQueueJobs(legs,name,plan);}
    if(front){draw->indices=front;draw->chunkDepth.clear();draw->wallSide=0;
        if(draw->bucketHigh>r->frontMax){draw->bucketHigh=r->frontMax;if(draw->bucketLow>draw->bucketHigh){draw->bucketLow=draw->bucketHigh;draw->nearClosed=false;}}
        gpuQueueJobs(draw,name,plan);}
}
static void gpuAddJobs(const std::shared_ptr<re3gpu::Draw>& draw,const std::string& name,re3bridge::ActorPlan& plan){
    if(const auto* r=gpuWallSplit.rule){
        float plane[4];   // wound decals carry the body's camera rows but no origin: they reuse the body's plane
        if(draw->skin!=re3gpu::Skin::Decal&&wallPlaneOf(*draw,*r,plane)){std::memcpy(gpuWallSplit.plane,plane,sizeof(plane));gpuWallSplit.planeValid=true;}
        if(gpuWallSplit.planeValid){
            std::memcpy(draw->wallPlane,gpuWallSplit.plane,sizeof(draw->wallPlane));
            if(gpuWallSplit.beyondCopy&&r->beyond<=re3bridge::kMaxBucket){
                auto back=std::make_shared<re3gpu::Draw>(*draw);back->bucketHigh=back->bucketLow=r->beyond;back->nearClosed=false;back->wallSide=-1;
                gpuQueueJobs(back,name,plan);draw->wallSide=1;}
            if(draw->bucketHigh>r->frontMax){draw->bucketHigh=r->frontMax;if(draw->bucketLow>draw->bucketHigh){draw->bucketLow=draw->bucketHigh;draw->nearClosed=false;}}
        }
    }
    gpuQueueJobs(draw,name,plan);
}
// The bucket range of a draw from its camera depth range, as the CPU path's vertex depths give it; false = nothing to draw
// (only for a body: behind the camera or wholly in the near cut, the actor stays native like the CPU path).
static bool gpuBuckets(const ModelAsset& asset,re3gpu::Draw& draw,const re3model::Projection& p,float zmin,float zmax,bool& empty){
    empty=false;
    if(!(zmax>=p.nearPlane)){if(modelObserved.insert("failed:"+asset.id).second)log("MODEL_PREPARE_FAILED %s no triangles (behind the near plane)",asset.id.c_str());return false;}
    auto depthOf=[](float z){return re3model::StoredDepth((std::max)(0.f,(std::min)(65535.f,z)));};
    const auto dl=depthOf(zmin),dh=depthOf(zmax);
    auto bucketOf=[&](uint16_t d){const int64_t product=int64_t(3u*unsigned(d))*p.zsf3;const int64_t otz=product<=0?0:(std::min)(int64_t(gpuBucketShift==3?65535:0x1fff),product/4096);return uint16_t(otz>>gpuBucketShift);};
    uint16_t low=bucketOf(dl),high=bucketOf(dh);
    // fix 2026-11-08: a masked wall of this camera (kWallSplit) is handled per pixel by gpuAddJobs
    high=uint16_t((std::min)(unsigned(high),(std::min)(p.bucketLimit-1u,re3bridge::kMaxBucket)));low=(std::min)(low,high);
    // 423F6B/423FA7: without bit 31 the native near cut drops buckets 0-7 (re3bridge::detail::ApplyNativeActorCutoff)
    if(gpuNearCut&&!(*(uint32_t*)(gameBase+0x65cbd4)&0x80000000u)){
        if(high<8){
            if(asset.characterBody||asset.id=="jill-standard"||asset.id=="dario"){if(modelObserved.insert("near-native-fallback:"+asset.id).second)log("MODEL_BODY_NATIVE_NEAR_FALLBACK %s all body slices lie below native OT cut8",asset.id.c_str());return false;}
            empty=true;return true;}
        if(low<8){low=8;draw.nearClosed=true;}
    }
    draw.bucketHigh=high;draw.bucketLow=low;draw.bucketDepth=float(4096u<<gpuBucketShift)/(3.f*float(p.zsf3));
    return true;
}
// The in-between frame shows the model anywhere between its two builds.
static void notePlayerRows(const float* rect,float scaleY){   // round 2 widescreen
    if(!modelActorIsPlayer||!(scaleY>0)||!(rect[3]>rect[1])||!(rect[1]>-20000.f)||!(rect[3]<20000.f))return;
    const float top=rect[1]/scaleY,bottom=rect[3]/scaleY;const uint32_t build=re3bridge::BuildSerial();
    if(modelPlayerRowsBuild!=build){modelPlayerRowsBuild=build;modelPlayerRows[0]=top;modelPlayerRows[1]=bottom;}
    else{modelPlayerRows[0]=(std::min)(modelPlayerRows[0],top);modelPlayerRows[1]=(std::max)(modelPlayerRows[1],bottom);}
    modelPlayerRowsTick=GetTickCount();   // round 4 widescreen: rows older than 200 ms are stale (proxy.cpp gPlayerRows)
}
static void gpuUniteRect(float* rect,const float* other){rect[0]=(std::min)(rect[0],other[0]);rect[1]=(std::min)(rect[1],other[1]);rect[2]=(std::max)(rect[2],other[2]);rect[3]=(std::max)(rect[3],other[3]);}
// fix 2026-11-08 (diagnostic, pilot.ini wall_split_trace=1): bone origins of a body at a kWallSplit wall and their plane value
// (positive = the room side), every 6th build, 240 lines at most.
static void wallSplitTrace(const ModelAsset& asset,const std::vector<re3model::Matrix3x4>& bones){
    static const bool on=GetPrivateProfileIntA("pilot","wall_split_trace",0,(root+"\\pilot.ini").c_str())!=0;
    static std::map<std::string,std::pair<unsigned,unsigned>> budget;   // per asset: calls, lines (80 at most)
    if(!on||!gpuWallSplit.rule||!gpuWallSplit.beyondCopy||!(asset.characterBody||asset.id=="jill-standard"))return;
    auto& b=budget[asset.id];if(b.second>=400||(b.first++%3))return;++b.second;
    const auto& r=*gpuWallSplit.rule;std::string text;char item[64];
    for(size_t i=0;i<bones.size()&&i<24;++i){const float* m=bones[i].m;
        sprintf_s(item," %zu:%.0f,%.0f,%.0f/%.0f",i,m[3],m[7],m[11],r.normal[0]*m[3]+r.normal[1]*m[7]+r.normal[2]*m[11]+r.offset+float(wallSplitShift()));text+=item;}
    log("MODEL_WALL_BONES %s cam=%02X build=%u%s",asset.id.c_str(),unsigned(r.camera),unsigned(re3bridge::BuildSerial()),text.c_str());
}
static void ensureTriangleBones(ModelAsset& asset);
// 1 jobs added, 0 the actor stays native (as a failed CPU prepare), -1 not for this path.
static int appendGpuJobs(const std::shared_ptr<ModelAsset>& asset,const std::vector<re3model::Matrix3x4>& worldBones,const re3model::Projection& worldProjection,re3bridge::ActorPlan& plan,
    const std::vector<re3model::MaterialTextures>* actorTextures,std::vector<re3model::SkinnedVertex>* skinnedOut,const std::vector<re3model::SkinnedVertex>* preskinned){
    if(!preskinned)wallSplitTrace(*asset,worldBones);
    // skinned draws work relative to the rounded camera eye (re3gpu::Draw::origin); overlays keep their world vertices
    float origin[3]{},eye[3]{};std::vector<re3model::Matrix3x4> localBones;re3model::Projection localProjection=worldProjection;re3model::Matrix3x4 view;
    if(!preskinned&&re3model::InverseAffine(worldProjection.camera,view)){
        for(unsigned k=0;k<3;++k){origin[k]=std::floor(view.m[k*4+3]+.5f);eye[k]=view.m[k*4+3]-origin[k];}   // eye: Gem materials (crystals round)
        localBones=worldBones;for(auto& b:localBones)for(unsigned k=0;k<3;++k)b.m[k*4+3]-=origin[k];
        // in double: the terms are around 30000 and float rounding here would shift the whole model
        for(unsigned r=0;r<3;++r){const float* c=worldProjection.camera.m+r*4;localProjection.camera.m[r*4+3]=float(double(c[3])+double(c[0])*origin[0]+double(c[1])*origin[1]+double(c[2])*origin[2]);}
    }else localBones=worldBones;
    const auto& bones=localBones;const auto& projection=localProjection;
    if((projection.depth&&!gpuDoorLight)||projection.triangleDepth||asset->dualQuaternion||!gpuPathOn())return -1;
    if((projection.hiddenTriangles&&projection.keepBones==0xffffffffu)||(projection.vertexTint&&!projection.boneTint))return -1;
    if(asset->mesh.inverseBind.size()>re3gpu::kMaxBones||asset->mesh.materials.size()>64)return -1;
    const double started=modelClockMs();
    auto* mesh=gpuMeshOf(*asset);if(!mesh)return -1;
    auto draw=std::make_shared<re3gpu::Draw>();draw->owner=asset;draw->mesh=mesh;draw->name=asset->id;
    draw->indices=gpuIndices(*asset,*mesh,projection.keepBones);if(!draw->indices)return -1;
    std::memcpy(draw->cameraRows,projection.camera.m,sizeof(draw->cameraRows));std::memcpy(draw->origin,origin,sizeof(origin));std::memcpy(draw->eye,eye,sizeof(eye));
    draw->h=projection.h;draw->offsetX=projection.offsetX;draw->offsetY=projection.offsetY;draw->pixelOffsetX=projection.pixelOffsetX;draw->pixelOffsetY=projection.pixelOffsetY;draw->nearPlane=projection.nearPlane;
    for(unsigned k=0;k<3;++k)draw->tint[k]=float((projection.tintARGB>>(16-8*k))&255u)/255.f;draw->tint[3]=float(projection.tintARGB>>24)/255.f;
    draw->epoch=modelRenderer.epoch();draw->textures=actorTextures?*actorTextures:asset->textures;
    if(projection.hiddenMaterials)for(size_t m=0;m<projection.hiddenMaterials->size()&&m<64;++m)if((*projection.hiddenMaterials)[m])draw->hiddenMaterials|=1ull<<m;
    if(projection.shade==&re3model::ShadeNativeNccs&&projection.shadeContext){
        static const re3model::AssetLighting plain;const auto lit=re3model::AssetLightingStore().find(asset->id);
        const auto& source=lit!=re3model::AssetLightingStore().end()&&lit->second.sculpted&&!gpuPlainLight?lit->second:plain;
        re3gpu::MakeLight(re3model::MakeSculptedLighting(*static_cast<const re3model::NativeLighting*>(projection.shadeContext),source,{0,-1,0}),draw->light);draw->lit=true;
    }else if(gpuDoorLight){re3gpu::MakeLight(*gpuDoorLight,draw->light);draw->lit=true;
    }else if(projection.shade||projection.shadeVertex)return -1;
    float zmin=0,zmax=0;std::string error;double skinnedAt=started;
    if(preskinned){
        // an overlay placed on its body: world vertices of this build
        if(preskinned->size()!=asset->mesh.vertices.size()){if(modelObserved.insert("failed:"+asset->id).second)log("MODEL_PREPARE_FAILED %s overlay vertex count",asset->id.c_str());return 0;}
        draw->skin=re3gpu::Skin::World;const auto lit=re3model::AssetLightingStore().find(asset->id);
        const std::vector<uint8_t>* occlusion=lit!=re3model::AssetLightingStore().end()&&lit->second.sculpted?&lit->second.occlusion:nullptr;
        draw->world.resize(preskinned->size());
        auto positions=std::make_shared<std::vector<re3model::Vec3>>(preskinned->size());
        for(size_t i=0;i<preskinned->size();++i){const auto& v=(*preskinned)[i];auto& out=draw->world[i];
            std::memcpy(out.position,&v.position,12);std::memcpy(out.previous,&v.position,12);std::memcpy(out.normal,&v.normal,12);out.uv[0]=v.uv.x;out.uv[1]=v.uv.y;
            out.colour=re3gpu::OcclusionColour(occlusion&&i<occlusion->size()?(*occlusion)[i]:uint8_t(255));(*positions)[i]=v.position;}
        re3gpu::ScreenRectWorld(draw->world.data(),draw->world.size(),projection,draw->rect);notePlayerRows(draw->rect,projection.scaleY);
        if(fps60Enabled&&fps60Actor){re3fps60::GpuRecorded before;
            if(re3fps60::RecordGpu(fps60DrawKey(asset.get()),re3bridge::BuildSerial(),nullptr,{},positions,projection,nullptr,draw->rect,before)){
                for(size_t i=0;i<draw->world.size();++i)std::memcpy(draw->world[i].previous,&(*before.positions)[i],12);gpuUniteRect(draw->rect,before.rect);}}
        re3gpu::DepthRangeWorld(draw->world.data(),draw->world.size(),projection.camera.m+8,zmin,zmax);
    }else{
        const size_t boneCount=asset->mesh.inverseBind.size();const float* transforms=nullptr;unsigned stride=0;
        if(asset->affineDualQuaternion){
            modelLastSkinMode="affine-dual-quaternion";draw->skin=re3gpu::Skin::Affine;draw->paletteRegs=unsigned(boneCount)*re3gpu::kAffineRegs;
            draw->palette=std::make_shared<std::vector<float>>(size_t(draw->paletteRegs)*4);
            re3shoulder::Factors factors;re3model::Matrix3x4 head;
            bool okay=asset->shoulderCorrective.Evaluate(asset->mesh,bones,factors,&error);
            const bool lifted=okay&&re3gpu::CorrectiveHead(asset->shoulderCorrective,factors,bones,head);
            okay=okay&&re3gpu::AffinePalette(asset->mesh,bones,lifted?&head:nullptr,draw->palette->data(),&error);
            if(!okay){if(modelObserved.insert("failed:"+asset->id).second)log("MODEL_PREPARE_FAILED %s %s vertices=0",asset->id.c_str(),error.c_str());return 0;}
            modelLastShoulderFactors=factors;
            re3gpu::FillDynamic(asset->mesh,*mesh,&asset->shoulderCorrective,&factors,draw->dynamic);
            if(!asset->skirt.points.empty())asset->skirt.Upload(asset->mesh,*mesh,draw->dynamic);
            draw->affineRows.resize(boneCount*12);for(size_t i=0;i<boneCount;++i){const auto t=re3model::Multiply(lifted&&i==1?head:bones[i],asset->mesh.inverseBind[i]);std::memcpy(&draw->affineRows[i*12],t.m,48);}
            transforms=draw->affineRows.data();stride=12;
        }else{
            modelLastSkinMode="linear";modelLastShoulderFactors={};draw->paletteRegs=unsigned(boneCount)*re3gpu::kLinearRegs;
            draw->palette=std::make_shared<std::vector<float>>(size_t(draw->paletteRegs)*4);
            bool okay=re3gpu::LinearPalette(asset->mesh,bones,projection.boneTint,draw->palette->data(),&error);
            if(okay&&asset->poseWeights.valid&&mesh->pose){okay=re3poseweights::Factors(asset->poseWeights,bones,draw->poseFactor,&error);
                if(okay&&(draw->poseFactor[0]>0||draw->poseFactor[1]>0)){draw->skin=re3gpu::Skin::LinearPose;
                    if((draw->poseFactor[0]>0.5f||draw->poseFactor[1]>0.5f)&&modelObserved.insert("pose-weights-on:"+asset->id+":"+currentScene).second)
                        log("MODEL_POSE_WEIGHTS_ACTIVE %s scene=%s right=%.2f left=%.2f",asset->id.c_str(),currentScene.c_str(),draw->poseFactor[0],draw->poseFactor[1]);}}
            if(!okay){if(modelObserved.insert("failed:"+asset->id).second)log("MODEL_PREPARE_FAILED %s %s vertices=0",asset->id.c_str(),error.c_str());return 0;}
            if(!mesh->dynamicSource.empty())re3gpu::FillDynamic(asset->mesh,*mesh,nullptr,nullptr,draw->dynamic);
            transforms=draw->palette->data();stride=re3gpu::kLinearRegs*4;
        }
        re3gpu::DepthRange(*mesh,transforms,stride,projection.camera.m+8,zmin,zmax);
        re3gpu::ScreenRect(*mesh,transforms,stride,projection,draw->rect);notePlayerRows(draw->rect,projection.scaleY);
        if(fps60Enabled&&fps60Actor){std::vector<re3model::Vec3> origins;origins.reserve(boneCount);for(size_t i=0;i<boneCount;++i)origins.push_back({bones[i].m[3],bones[i].m[7],bones[i].m[11]});
            re3fps60::GpuRecorded before;
            const bool matched=re3fps60::RecordGpu(fps60DrawKey(asset.get()),re3bridge::BuildSerial(),draw->palette,std::move(origins),nullptr,worldProjection,draw->poseFactor,draw->rect,before);
            if(matched&&*before.palette!=*draw->palette){
                draw->previous=before.palette;draw->previousPoseFactor[0]=before.pose[0];draw->previousPoseFactor[1]=before.pose[1];gpuUniteRect(draw->rect,before.rect);
                // the second skin may have ended since the build before: the in-between frame still blends out of it
                if(mesh->pose&&(before.pose[0]>0||before.pose[1]>0))draw->skin=re3gpu::Skin::LinearPose;}}
        skinnedAt=modelClockMs();
        if(skinnedOut&&gpuBodySkinWanted&&!gpuCpuSkin(*asset,worldBones,*skinnedOut,error)){if(modelObserved.insert("failed:"+asset->id).second)log("MODEL_PREPARE_FAILED %s %s vertices=0",asset->id.c_str(),error.c_str());return 0;}
    }
    bool empty=false;if(!gpuBuckets(*asset,*draw,projection,zmin,zmax,empty))return 0;
    gpuLastBody=draw;if(empty)return 1;
    {re3model::Vec3 middle{};for(const auto& b:bones)middle=middle+re3model::Vec3{b.m[3],b.m[7],b.m[11]};if(!bones.empty())middle=middle*(1.f/float(bones.size()));
        lightAttach(draw,true,bones.empty()?nullptr:&middle);}   // lighting round 2026-11-10; fx 2026-11-11f: where it stands, for the fire light
    const bool boneCaps=asset->limbCap&&wallBoneCapsOn();   // fx3 2026-11-08 wall: the caps of a bone-split body split by bone too
    if(gpuWallSplit.rule&&gpuWallSplit.beyondBones&&!preskinned&&(asset->characterBody||boneCaps)&&asset->mesh.inverseBind.size()>=16){   // fix 2026-11-08: bone split
        ensureTriangleBones(*asset);   // filled lazily (parts gone); empty = every triangle in BOTH halves
        const uint32_t keep=projection.keepBones;
        auto front=(keep&~gpuWallSplit.beyondBones)?gpuIndices(*asset,*mesh,keep&~gpuWallSplit.beyondBones):nullptr,back=(keep&gpuWallSplit.beyondBones)?gpuIndices(*asset,*mesh,keep&gpuWallSplit.beyondBones):nullptr;
        if(boneCaps)wallBoneCapsNote(*asset,front,back);   // fx3 2026-11-08 wall (an empty half: no draw)
        gpuAddBoneSplit(draw,front,back,asset->id,plan);
    }else gpuAddJobs(draw,asset->id,plan);
    const double doneAt=modelClockMs();auto& perf=modelPerf[asset->id];perf.count++;perf.skin+=skinnedAt-started;perf.prepare+=doneAt-skinnedAt;perf.maximum=(std::max)(perf.maximum,doneAt-started);
    if(perf.count==300){log("MODEL_PERF %s samples=%u skin_avg_ms=%.3f prepare_avg_ms=%.3f upload_avg_ms=%.3f total_max_ms=%.3f gpu",asset->id.c_str(),perf.count,perf.skin/perf.count,perf.prepare/perf.count,0.0,perf.maximum);perf=ModelPerf{};}
    if(modelObserved.insert("prepared:"+asset->id).second)log("MODEL_PREPARED %s triangles=%zu buckets=%u-%u skin=%u H=%.1f offset=%.1f,%.1f scale=%.3f,%.3f zsf3=%d gpu",asset->id.c_str(),asset->mesh.indices.size()/3,unsigned(draw->bucketLow),unsigned(draw->bucketHigh),unsigned(draw->skin),projection.h,projection.offsetX,projection.offsetY,projection.scaleX,projection.scaleY,projection.zsf3);
    return 1;
}
// Release 1.50 (green blood): the hue of the wound decals drawn now (re3wound::BloodHue of the actor whose wounds these are;
// set around the wound block of the actor's preparation): the GPU path passes it to the shader in Draw::bloodHue, the CPU
// path as the material flags BloodGreen / BloodOlive.
static uint8_t woundHue=re3wound::HueRed;
// Wounds of a body drawn by the GPU path: the corners keep the body's bind vertex and weights, the shader adds the offset and
// the pull toward the eye of appendWounds. Rebuilt each frame (a few hundred vertices at most per wound).
// 03.11b: meshFilter = only the wounds of that mesh (Wound::mesh; "" = the body); null = all (unused).
static void appendWoundsGpu(re3wound::Window wounds,const ModelAsset& body,const std::shared_ptr<re3gpu::Draw>& bodyDraw,const std::vector<uint8_t>* hidden,
    const re3model::Projection& bodyProjection,re3bridge::ActorPlan& plan,const std::vector<uint8_t>* vertexBone,uint32_t goneBones,const std::string* meshFilter=nullptr){
    if(wounds.empty())return;
    if(meshFilter&&std::none_of(wounds.begin(),wounds.end(),[&](const re3wound::Wound& w){return w.mesh==*meshFilter;}))return;
    re3model::Matrix3x4 view;if(!re3model::InverseAffine(bodyProjection.camera,view))return;
    auto decals=getModel("wound-decals");
    if(!decals||decals->mesh.materials.size()!=re3wound::kTextures){if(modelObserved.insert("wound-decals-unavailable").second)log("MODEL_WOUND_DECALS_UNAVAILABLE materials=%zu",decals?decals->mesh.materials.size():0);return;}
    auto* mesh=gpuMeshOf(*decals);if(!mesh)return;
    const auto found=re3model::AssetLightingStore().find(body.id);
    const std::vector<uint8_t>* occlusion=found!=re3model::AssetLightingStore().end()&&found->second.sculpted&&!found->second.occlusion.empty()?&found->second.occlusion:nullptr;
    auto draw=std::make_shared<re3gpu::Draw>();draw->owner=decals;draw->mesh=mesh;draw->name="wound-decals";draw->skin=re3gpu::Skin::Decal;draw->textures=decals->textures;
    std::memcpy(draw->cameraRows,bodyDraw->cameraRows,sizeof(draw->cameraRows));draw->h=bodyDraw->h;draw->offsetX=bodyDraw->offsetX;draw->offsetY=bodyDraw->offsetY;draw->pixelOffsetX=bodyDraw->pixelOffsetX;draw->pixelOffsetY=bodyDraw->pixelOffsetY;draw->nearPlane=bodyDraw->nearPlane;
    std::memcpy(draw->tint,bodyDraw->tint,sizeof(draw->tint));for(unsigned k=0;k<3;++k)draw->tint[k]*=re3wound::bloodBrightness;   // fx 2026-11-11e: the blood brightness
    draw->bloodHue=float(woundHue);   // release 1.50: green blood of the creatures
    draw->light=bodyDraw->light;draw->lit=bodyDraw->lit;draw->palette=bodyDraw->palette;draw->previous=bodyDraw->previous;draw->paletteRegs=bodyDraw->paletteRegs;
    std::memcpy(draw->rect,bodyDraw->rect,sizeof(draw->rect));draw->epoch=bodyDraw->epoch;draw->bucketHigh=bodyDraw->bucketHigh;draw->bucketLow=bodyDraw->bucketLow;draw->bucketDepth=bodyDraw->bucketDepth;draw->nearClosed=bodyDraw->nearClosed;
    for(unsigned k=0;k<3;++k)draw->eye[k]=view.m[k*4+3]-bodyDraw->origin[k];
    size_t corners=0;
    for(const auto& patch:wounds)if(!meshFilter||patch.mesh==*meshFilter)corners+=patch.triangles.size();
    draw->decal.reserve(corners);
    for(unsigned texture=0;texture<re3wound::kTextures;++texture){
        const uint32_t first=uint32_t(draw->decal.size());
        for(const auto& wound:wounds){
            if(meshFilter&&wound.mesh!=*meshFilter)continue;
            if(wound.texture!=texture||std::any_of(wound.corners.begin(),wound.corners.end(),[&](uint32_t v){return v>=body.mesh.vertices.size();}))continue;
            for(size_t t=0;t<wound.material.size();++t){
                if(hidden&&wound.material[t]<hidden->size()&&(*hidden)[wound.material[t]])continue;
                if(vertexBone&&goneBones){const uint32_t v=wound.corners[wound.triangles[t*3]];if(v<vertexBone->size()&&((goneBones>>(*vertexBone)[v])&1u))continue;}
                for(unsigned k=0;k<3;++k){const uint32_t corner=wound.triangles[t*3+k],source=wound.corners[corner];const auto& v=body.mesh.vertices[source];re3gpu::GpuVertex out;
                    std::memcpy(out.position,&v.position,12);std::memcpy(out.normal,&v.normal,12);out.uv[0]=wound.uv[corner*2];out.uv[1]=wound.uv[corner*2+1];
                    for(unsigned b=0;b<4;++b){out.bone[b]=uint8_t(v.bone[b]);out.weight[b]=float(v.weight[b])/65535.f;}
                    out.colour=re3gpu::OcclusionColour(occlusion&&source<occlusion->size()?(*occlusion)[source]:uint8_t(255));draw->decal.push_back(out);}
            }
        }
        if(uint32_t(draw->decal.size())>first)draw->decalRuns.push_back({first,uint32_t(draw->decal.size())-first,texture});
    }
    if(draw->decal.empty())return;
    // lighting round 2026-11-10: the decals are shadowed and flash-lit as their body (its group's rows act on world - origin)
    draw->shadow=bodyDraw->shadow;std::memcpy(draw->flash,bodyDraw->flash,sizeof(draw->flash));std::memcpy(draw->origin,bodyDraw->origin,sizeof(draw->origin));
    gpuAddJobs(draw,"wound-decals",plan);
}
static void gpuDrawEntries(const re3gpu::Entry* entries,size_t count){
    gpuFlushing=true;const double started=modelClockMs();
    auto dd=gogWrapper;bool ownScene=dd&&!*(uint32_t*)(dd+0x181fe4);if(ownScene&&FAILED(gameDevice->BeginScene()))ownScene=false;
    const HRESULT hr=modelRenderer.drawGpu(entries,count,fps60Pass?fps60PassWeight:1.f,gpuStats);
    if(ownScene)gameDevice->EndScene();
    gpuFlushing=false;
    const double spent=modelClockMs()-started;gpuStats.milliseconds+=spent;
    if(!gpuInJob){if(fps60Pass)fps60PassDrawMs+=spent;else modelFrameDrawMs+=spent;}
    if(FAILED(hr)&&!re3model::IsTransientDrawStatus(hr)){
        log("MODEL_GPU_DRAW_FAILED hr=%08lx: the rest of the session uses the CPU path (%s)",hr,modelRenderer.gpuShaderError().c_str());modelGpuEnabled=false;}
}
// ---------------------------------------------------------------- CPU path AlphaBlend (round models-2026-11-03)
// The GPU path draws a gathered stretch of models in two phases: opaque materials with depth writes, then AlphaBlend (flag 4)
// materials with the depth test and without depth writes (ModelRenderer::drawGpu). The CPU path drew every run of a slice in
// its order, so a blended material could come before opaque surfaces behind it in the same bucket (another material of the
// model, the next model of the bucket: the body under Nemesis' pustules) and those painted over it. Now a CPU slice with
// AlphaBlend runs draws its other runs at once and queues the blended runs; the queue is drawn where native work is about to
// go over the models, the same points that put the GPU path's gathered models down (gpuFlushPending: every foreign device
// draw, EndScene, Clear, target and viewport changes, the flip; gpuFlushRect: masks and UI quads), i.e. after every opaque HD
// slice of that stretch, in OT order (far buckets first). Slices without AlphaBlend runs draw exactly as before.
struct CpuBlendSlice{std::shared_ptr<re3model::GpuFrame> geometry;size_t slice=0;re3model::DrawOptions options{};unsigned stamp=0;};
static std::vector<CpuBlendSlice> cpuBlendPending;
static bool cpuBlendHold=false,cpuBlendDrawing=false,cpuJobActive=false;
static uint64_t cpuBlendDeferred=0,cpuBlendDrawn=0,cpuBlendStale=0;
static void cpuBlendFlush(){
    if(cpuBlendPending.empty()||cpuBlendHold||cpuBlendDrawing||gpuFlushing||!gameDevice)return;
    cpuBlendDrawing=true;const double started=modelClockMs();
    if(!gpuList.empty()){gpuTraceNote("flush-full cpu-blend");++gpuStats.flushesFull;gpuDrawEntries(gpuList.data(),gpuList.size());gpuList.clear();++gpuListSerial;}
    auto dd=gogWrapper;bool ownScene=dd&&!*(uint32_t*)(dd+0x181fe4);if(ownScene&&FAILED(gameDevice->BeginScene()))ownScene=false;
    for(const auto& e:cpuBlendPending){
        if(e.stamp!=frame||!e.geometry){++cpuBlendStale;continue;}   // never a frame late
        const HRESULT hr=modelRenderer.drawSlice(*e.geometry,e.slice,e.options,2);
        if(SUCCEEDED(hr))++cpuBlendDrawn;
        else if(!re3model::IsTransientDrawStatus(hr)&&modelObserved.insert("cpu-blend-failed").second)log("MODEL_BLEND_DRAW_FAILED hr=%08lx (AlphaBlend runs of a CPU slice left out)",hr);}
    if(ownScene)gameDevice->EndScene();
    cpuBlendPending.clear();cpuBlendDrawing=false;
    if(!cpuJobActive){const double spent=modelClockMs()-started;if(fps60Pass)fps60PassDrawMs+=spent;else modelFrameDrawMs+=spent;}
}
static void cpuBlendDropStale(){
    if(cpuBlendPending.empty()||cpuBlendDrawing)return;const size_t before=cpuBlendPending.size();
    cpuBlendPending.erase(std::remove_if(cpuBlendPending.begin(),cpuBlendPending.end(),[](const CpuBlendSlice& e){return e.stamp!=frame;}),cpuBlendPending.end());
    cpuBlendStale+=before-cpuBlendPending.size();
}
// Native work is about to go over everything gathered so far: draw it. Called before the native queues reach the device,
// from every device draw that is not ours, the flip and EndScene; re-entered by our own draws.
static void gpuFlushPending(){
    if(!(gpuList.empty()||gpuFlushing||!gameDevice)){
    gpuTraceNote("flush-full");
    ++gpuStats.flushesFull;gpuDrawEntries(gpuList.data(),gpuList.size());gpuList.clear();++gpuListSerial;
    }
    if(!cpuBlendPending.empty())cpuBlendFlush();   // round models-2026-11-03 (held while our own CPU slices draw)
}
// A quad of known extent (mask, UI): only the models it touches have to be down first. The others stay gathered, their
// next jobs extend them: one draw instead of a split at every mask of the room.
static void gpuFlushRect(float left,float top,float right,float bottom){
    if(gpuTraceNow()){char text[128];sprintf_s(text,"quad %.0f,%.0f,%.0f,%.0f",left,top,right,bottom);gpuTraceNote(text);}
    if(!cpuBlendPending.empty())cpuBlendFlush();   // round models-2026-11-03: the CPU path's queued AlphaBlend runs (all; GPU list first)
    if(gpuList.empty()||gpuFlushing||!gameDevice)return;
    static std::vector<re3gpu::Entry> now;now.clear();size_t kept=0;
    for(size_t i=0;i<gpuList.size();++i){auto& entry=gpuList[i];const float* q=entry.draw->rect;
        if(q[0]<right&&left<q[2]&&q[1]<bottom&&top<q[3]){entry.draw->listSerial=0;now.push_back(std::move(entry));}
        else{entry.draw->listIndex=uint32_t(kept);if(kept!=i)gpuList[kept]=std::move(entry);++kept;}}
    if(gpuTraceNow()){char text[128];sprintf_s(text,"flush-rect %.0f,%.0f,%.0f,%.0f now=%zu kept=%zu",left,top,right,bottom,now.size(),kept);gpuTraceNote(text);}
    gpuList.resize(kept);if(!now.empty())gpuDrawEntries(now.data(),now.size());now.clear();
}
// A job only extends its model's bucket range while nothing native lies in between. Anything queued natively since the
// last job goes over the models gathered so far, and under this one: they are drawn, then the native queues.
static bool drawGpuJob(ModelJob& job,void* renderer){
    auto dd=gogWrapper;if(!dd||!gameDevice)return false;auto& draw=*job.gpu;
    if(draw.shadow)lightMaskReached(draw.shadow.get());   // fix 2026-11-11c: masks from here on lie in front of this caster
    if(!draw.ready())return true;
    keepDeviceHooks();   // the native draws after this job have to find the flush
    const uint32_t queuedGame=*(uint32_t*)(static_cast<uint8_t*>(renderer)+0x84+0x8088);
    // the wrapper's deferred queue: vertex and primitive counts the end of its flush 45B30 clears (47110, 47116); another
    // wrapper build reads as always queued, which only costs the merging
    static const bool wrapperKnown=*(uint16_t*)(dd+0x47110)==0x3d89&&*(uint32_t*)(dd+0x47112)==uint32_t(uintptr_t(dd+0x18197c))&&*(uint16_t*)(dd+0x47116)==0x3d89&&*(uint32_t*)(dd+0x47118)==uint32_t(uintptr_t(dd+0x4b1944));
    const bool queuedWrapper=!wrapperKnown||*(uint32_t*)(dd+0x18197c)||*(uint32_t*)(dd+0x4b1944);
    if(gpuTraceNow()){char text[160];sprintf_s(text,"gather %s bucket=%u game=%u wrapper=%u rect=%.0f,%.0f,%.0f,%.0f",job.name.c_str(),unsigned(job.bucket),queuedGame,unsigned(queuedWrapper),draw.rect[0],draw.rect[1],draw.rect[2],draw.rect[3]);gpuTraceNote(text);}
    if(gpuList.empty()||queuedGame||queuedWrapper){
        // round models-2026-11-03: the CPU path's queued AlphaBlend runs stay queued unless native work lies in between
        {const bool hold=cpuBlendHold;cpuBlendHold=hold||!(queuedGame||queuedWrapper);gpuFlushPending();cpuBlendHold=hold;}
        flushGame(renderer);
        auto critical=reinterpret_cast<CRITICAL_SECTION*>(dd+0x181fb0);EnterCriticalSection(critical);((void(__cdecl*)())(dd+0x45b30))();LeaveCriticalSection(critical);
    }
    if(draw.listSerial==gpuListSerial){auto& entry=gpuList[draw.listIndex];entry.high=(std::max)(entry.high,job.bucket);entry.low=(std::min)(entry.low,job.bucket);}
    else{draw.listSerial=gpuListSerial;draw.listIndex=uint32_t(gpuList.size());gpuList.push_back({job.gpu,job.bucket,job.bucket});}
    modelDraws++;
    if(jillBodySlot(job.name)>=0)modelRenderedActorMask|=1;else if(job.name=="dario")modelRenderedActorMask|=2;
    if(modelObserved.insert("drawn:"+job.name).second)log("MODEL_DRAWN %s epoch=%llu buckets=%u-%u gpu",job.name.c_str(),draw.epoch,unsigned(draw.bucketLow),unsigned(draw.bucketHigh));
    return true;
}
static size_t gpuPendingCount(){return gpuList.size();}
static bool gpuFlushingNow(){return gpuFlushing;}
static void gpuDropDraws(){
    cpuBlendPending.clear();   // round models-2026-11-03: queued AlphaBlend slices of the CPU path
    gpuList.clear();++gpuListSerial;gpuLastBody.reset();lightFrames.clear();gpuShadowGroup.reset();
    for(auto& weak:gpuLiveDraws)if(auto draw=weak.lock()){draw->owner.reset();draw->mesh=nullptr;draw->indices.reset();draw->textures.clear();}
    gpuLiveDraws.clear();
}
// skinnedOut: the skinned vertices of this asset for an overlay worn over it; preskinned: vertices already placed
// (overlays), skinning is skipped.
static bool appendModelJobs(const std::shared_ptr<ModelAsset>& asset,const std::vector<re3model::Matrix3x4>& bones,const re3model::Projection& projection,re3bridge::ActorPlan& plan,const std::vector<re3model::MaterialTextures>* actorTextures=nullptr,
    std::vector<re3model::SkinnedVertex>* skinnedOut=nullptr,const std::vector<re3model::SkinnedVertex>* preskinned=nullptr){
    {const int gpu=appendGpuJobs(asset,bones,projection,plan,actorTextures,skinnedOut,preskinned);if(gpu>=0)return gpu>0;}
    std::string error;std::vector<re3model::SkinnedVertex> skinned;re3model::FrameGeometry geometry;
    // Fix 2026-10-25d: skinned arrays of earlier calls are reused (no fresh 0.5-2 MB per actor per frame).
    skinned=takeSkinSpare();struct GiveBack {std::vector<re3model::SkinnedVertex>& array;~GiveBack(){giveSkinSpare(std::move(array));}} giveBack{skinned};
    const double started=modelClockMs();bool skinnedOkay=false;
    if(preskinned){skinned=*preskinned;skinnedOkay=skinned.size()==asset->mesh.vertices.size();if(!skinnedOkay)error="overlay vertex count";}
    else{
    modelLastSkinMode=asset->affineDualQuaternion?"affine-dual-quaternion":asset->dualQuaternion?"dual-quaternion":"linear";
    // The explicit v2 mode retains native affine stretch continuously. It never
    // switches the entire body to LBS because one leg matrix is non-rigid.
    // Invalid v2 transforms return to the native actor through the normal guard.
    modelLastShoulderFactors={};
    skinnedOkay=asset->affineDualQuaternion?re3affine::SkinAffineDualQuaternionCorrected(asset->mesh,bones,asset->shoulderCorrective,skinned,&error,nullptr,&modelLastShoulderFactors):asset->dualQuaternion?re3model::SkinDualQuaternion(asset->mesh,bones,skinned,&error):re3model::Skin(asset->mesh,bones,skinned,&error);
    }
    if(!skinnedOkay&&asset->dualQuaternion&&GetPrivateProfileIntA("pilot","debug_warp",0,(root+"\\pilot.ini").c_str())&&modelObserved.insert("failed-pose:"+asset->id).second){
        std::ofstream out(root+"/dq-failed-pose.json");out<<std::setprecision(9)<<"{\"asset\":\""<<asset->id<<"\",\"serial\":"<<re3bridge::BuildSerial()<<",\"scene\":\""<<currentScene<<"\",\"world_bones\":[";
        for(size_t i=0;i<bones.size();++i){if(i)out<<",";out<<"[";for(unsigned k=0;k<12;++k){if(k)out<<",";out<<bones[i].m[k];}out<<"]";}out<<"],\"inverse_bind\":[";
        for(size_t i=0;i<asset->mesh.inverseBind.size();++i){if(i)out<<",";out<<"[";for(unsigned k=0;k<12;++k){if(k)out<<",";out<<asset->mesh.inverseBind[i].m[k];}out<<"]";}out<<"]}";log("MODEL_DQ_FAILED_POSE saved original affine transforms for audit");
    }
    if(!skinnedOkay&&asset->dualQuaternion){
        std::string affineError;
        if(re3model::CanUseAffineSkinFallback(asset->mesh,bones,&affineError)){
            const auto dqReason=error;error.clear();skinnedOkay=re3model::Skin(asset->mesh,bones,skinned,&error);
            if(skinnedOkay){modelLastSkinMode="affine-linear";++modelAffineFallbacks;if(modelObserved.insert("affine-lbs:"+asset->id+":"+currentScene).second)log("MODEL_AFFINE_LBS %s scene=%s serial=%u reason=%s; original finite nonsingular affine transforms retained with HD geometry",asset->id.c_str(),currentScene.c_str(),re3bridge::BuildSerial(),dqReason.c_str());}
        }
    }
    if(skinnedOkay&&!preskinned&&asset->poseWeights.valid){
        float factors[2]{};std::string poseError;
        if(!re3poseweights::Apply(asset->poseWeights,asset->mesh,bones,skinned,factors,&poseError)){skinnedOkay=false;error=poseError;}
        else if((factors[0]>0.5f||factors[1]>0.5f)&&modelObserved.insert("pose-weights-on:"+asset->id+":"+currentScene).second)
            log("MODEL_POSE_WEIGHTS_ACTIVE %s scene=%s right=%.2f left=%.2f",asset->id.c_str(),currentScene.c_str(),factors[0],factors[1]);
    }
    const double skinnedAt=modelClockMs();
    // v20: this pack's lighting.txt/occlusion.r3ao over the captured native light (world-space normals, Y-down)
    re3model::SculptedLighting sculpted;re3model::Projection sculptedProjection;const re3model::Projection* used=&projection;
    const auto lit=re3model::AssetLightingStore().find(asset->id);
    if(lit!=re3model::AssetLightingStore().end()&&lit->second.sculpted&&projection.shade==&re3model::ShadeNativeNccs&&projection.shadeContext){
        sculpted=re3model::MakeSculptedLighting(*static_cast<const re3model::NativeLighting*>(projection.shadeContext),lit->second,{0,-1,0});
        sculptedProjection=projection;sculptedProjection.shade=nullptr;sculptedProjection.shadeVertex=&re3model::ShadeSculpted;sculptedProjection.shadeContext=&sculpted;used=&sculptedProjection;
    }
    std::shared_ptr<re3fps60::InterpData> interp;re3model::Projection recorded;
    if(skinnedOkay&&(interp=fps60Record(asset.get(),skinned,*used))){recorded=*used;recorded.recordSources=true;used=&recorded;}
    if(skinnedOkay&&deferModelJobs(asset,skinned,*used,plan,actorTextures,skinnedOut,skinnedAt-started,interp))return true;
    if(!skinnedOkay||!re3model::PrepareFrame(asset->mesh,skinned,*used,geometry,&error)||geometry.vertices.empty()){
        if(modelObserved.insert("failed:"+asset->id).second)log("MODEL_PREPARE_FAILED %s %s vertices=%zu",asset->id.c_str(),error.c_str(),geometry.vertices.size());return false;
    }
    const double preparedAt=modelClockMs();
    if(*(uint16_t*)(gameBase+0x661fa8)==1&&*(uint16_t*)(gameBase+0x661faa)==0x1a&&GetPrivateProfileIntA("pilot","debug_warp",0,(root+"\\pilot.ini").c_str())&&modelObserved.insert("close-depth:"+asset->id).second){
        unsigned low[8]{},visible=0;for(const auto& slice:geometry.slices){unsigned triangles=0;for(unsigned n=0;n<slice.runCount;n++)triangles+=geometry.runs[slice.firstRun+n].vertexCount/3;if(slice.bucket<8)low[slice.bucket]+=triangles;else visible+=triangles;}
        log("MODEL_CLOSE_DEPTH %s cut=%u bins0to7=%u,%u,%u,%u,%u,%u,%u,%u visibleTriangles=%u",asset->id.c_str(),!(*(uint32_t*)(gameBase+0x65cbd4)&0x80000000u),low[0],low[1],low[2],low[3],low[4],low[5],low[6],low[7],visible);
    }
    if((asset->characterBody||asset->id=="jill-standard"||asset->id=="dario"||asset->id=="parity-jill"||asset->id=="parity-dario")&&!(*(uint32_t*)(gameBase+0x65cbd4)&0x80000000u)){
        const bool bodyInNativeRange=std::any_of(geometry.slices.begin(),geometry.slices.end(),[](const re3model::DepthSlice& slice){return slice.bucket>=8;});
        if(!bodyInNativeRange){if(modelObserved.insert("near-native-fallback:"+asset->id).second)log("MODEL_BODY_NATIVE_NEAR_FALLBACK %s all body slices lie below native OT cut8",asset->id.c_str());return false;}
    }
    auto sources=std::move(geometry.sources);
    HRESULT hr;auto gpu=modelRenderer.upload(asset->mesh,std::move(geometry),actorTextures?*actorTextures:asset->textures,false,&hr);
    if(!gpu){log("MODEL_UPLOAD_FAILED %s hr=%08lx",asset->id.c_str(),hr);return false;}
    if(interp&&sources.size()==gpu->vertexCount){interp->sources=std::move(sources);gpu->interp=interp;}
    for(size_t index=0;index<gpu->slices.size();++index){auto job=std::make_shared<ModelJob>();job->geometry=gpu;job->slice=index;job->name=asset->id;plan.jobs.push_back({wallSliceBucket(gpu->slices[index].bucket),reinterpret_cast<uintptr_t>(job.get()),job});}   // fix 2026-11-07/08: kWallSplit
    const double uploadedAt=modelClockMs();auto& perf=modelPerf[asset->id];perf.count++;perf.skin+=skinnedAt-started;perf.prepare+=preparedAt-skinnedAt;perf.upload+=uploadedAt-preparedAt;perf.maximum=(std::max)(perf.maximum,uploadedAt-started);
    if(perf.count==300){log("MODEL_PERF %s samples=%u skin_avg_ms=%.3f prepare_avg_ms=%.3f upload_avg_ms=%.3f total_max_ms=%.3f",asset->id.c_str(),perf.count,perf.skin/perf.count,perf.prepare/perf.count,perf.upload/perf.count,perf.maximum);perf=ModelPerf{};}
    if(modelObserved.insert("prepared:"+asset->id).second)log("MODEL_PREPARED %s triangles=%zu slices=%zu H=%.1f offset=%.1f,%.1f scale=%.3f,%.3f zsf3=%d",asset->id.c_str(),size_t(gpu->vertexCount/3),gpu->slices.size(),projection.h,projection.offsetX,projection.offsetY,projection.scaleX,projection.scaleY,projection.zsf3);
    if(skinnedOut)*skinnedOut=std::move(skinned);
    return true;
}
// An overlay (actors.txt overlay=, Jill's harness) placed on the skinned body: each vertex follows its body triangle
// with the body's own skinning, shoulder corrective included, so it never slides off or lags behind.
static void appendOverlay(const std::string& bodyName,const std::string& id,const std::vector<re3model::SkinnedVertex>& body,const re3model::Projection& bodyProjection,re3bridge::ActorPlan& plan){
    auto overlay=getModel(id);
    if(!overlay||overlay->wrap.empty()||!jillOverlayFits(bodyName,id,body.size(),overlay->wrapBodyVertices)){
        if(modelObserved.insert("overlay-unavailable:"+id).second)log("MODEL_OVERLAY_UNAVAILABLE %s on %s wrap=%zu wrapBody=%u body=%zu",id.c_str(),bodyName.c_str(),overlay?overlay->wrap.size():0,overlay?overlay->wrapBodyVertices:0,body.size());
        return;
    }
    std::vector<re3model::SkinnedVertex> placed(overlay->wrap.size());
    for(size_t i=0;i<placed.size();++i){
        const auto& w=overlay->wrap[i];const auto& a=body[w.v[0]];const auto& b=body[w.v[1]];const auto& c=body[w.v[2]];
        const float b0=1-w.b1-w.b2;
        const re3model::Vec3 base=a.position*b0+b.position*w.b1+c.position*w.b2;
        const re3model::Vec3 n=re3model::Normalize(a.normal*b0+b.normal*w.b1+c.normal*w.b2);
        const re3model::Vec3 e1=b.position-a.position;
        const re3model::Vec3 t=re3model::Normalize(e1-n*re3model::Dot(e1,n));
        const re3model::Vec3 bt=re3model::Cross(n,t);
        placed[i].position=base+n*w.offset[0]+t*w.offset[1]+bt*w.offset[2];
        placed[i].normal=re3model::Normalize(n*w.normal[0]+t*w.normal[1]+bt*w.normal[2]);
        placed[i].uv=overlay->mesh.vertices[i].uv;
    }
    auto projection=bodyProjection;projection.hiddenMaterials=nullptr;projection.sortWithinBucketByMaterial=false;
    if(appendModelJobs(overlay,{},projection,plan,nullptr,nullptr,&placed)&&modelObserved.insert("overlay:"+bodyName+":"+id).second)
        log("MODEL_OVERLAY %s on %s vertices=%zu",id.c_str(),bodyName.c_str(),placed.size());
}
// v12 wounds (model_wounds.h): every shot the player hit this actor with since its last preparation becomes a wound
// on the body as it is skinned now. Blood round 2026-11-07: entry + exit wound (re3wound::shotWounds) and one
// re3wound::ShotBlood per shot for the HD blood effects (blood_fx.h).
// Fix 2026-11-11 (user: "small blood drops of the character himself lie on the floor over him when he walks there" - at the
// final Nemesis and, as Carlos, at the second form in the clock tower hall). The drops fell to the y of an actor (+0x38):
// the user's log shows the stains of a tentacle blow made at floor=-426..-686 while the floor is 0 - the actor nearest to
// the hit was Nemesis' tentacle (EM39, an actor of its own that hangs in the air), so the stains hung 0.4-0.7 m above the
// floor and covered the legs of whoever walked behind them. The floor under an actor is the world y of its native shadow
// (actor+0x160, +0xA: the game finds the floor for it, the HD pools lie on it); without a usable shadow the lower of the
// actor and the floor under the player (Y is down).
static float actorFloorY(const void* actorPointer,bool playerToo=true){
    const auto* actor=static_cast<const uint8_t*>(actorPointer);
    const float y=float(re3bridge::detail::Read<int32_t>(actor,0x38));
    if(re3bridge::detail::Accessible(actor,0x164)){const auto* shadow=re3bridge::detail::Read<const uint8_t*>(actor,0x160);
        if(shadow&&re3bridge::detail::Accessible(shadow,0x20)){const float floor=float(re3bridge::detail::Read<int16_t>(shadow,0xa));
            if(floor>y-200.f&&floor<y+6000.f)return floor;}}
    const auto* player=reinterpret_cast<const uint8_t*>(gameBase+0x65cbf4);
    if(!playerToo||actor==player||!re3bridge::detail::Accessible(player,0x164))return y;
    return (std::max)(y,actorFloorY(player,false));
}
struct KitShotTarget{const ModelAsset* asset=nullptr;const std::vector<re3model::SkinnedVertex>* skinned=nullptr;const std::vector<uint8_t>* hidden=nullptr;std::string mesh;};
static void takeShotsInto(const re3bridge::ActorContext& context,ActorRuntime& actor,const std::vector<KitShotTarget>& targets,const std::string& name){
    static unsigned logged=0;
    std::vector<re3wound::ShotTarget> shot;for(const auto& t:targets)shot.push_back({&t.asset->mesh,t.skinned,t.hidden});
    auto& hits=re3wound::pendingHits;
    for(auto it=hits.begin();it!=hits.end();){
        if(it->actor!=context.actor){++it;continue;}
        const uint32_t seed=uint32_t(context.serial*2654435761u)^uint32_t(reinterpret_cast<uintptr_t>(context.actor))^uint32_t(actor.wounds.size()*40503u)^(it->serial*97u);
        re3wound::ShotWound made[2];re3model::Vec3 direction;
        const size_t count=shot.empty()?0:re3wound::shotWounds(shot.data(),shot.size(),it->hand,it->weapon,seed,made,&direction);
        for(size_t k=0;k<count;++k){auto& w=made[k];w.wound.mesh=targets[size_t(w.target)].mesh;
            const auto size=w.wound.material.size();const auto texture=w.wound.texture;
            const auto& mesh=targets[size_t(w.target)].mesh;
            if(!w.exit||woundRoomLimit>1)storeRoomWound(actor,std::move(w.wound));
            if(logged<400){++logged;log("MODEL_WOUND %s model=%02x actor=%p weapon=%02x at=%.0f,%.0f,%.0f line=%u triangles=%zu texture=%u wounds=%zu delay=%u mesh=%s targets=%zu room_limit=%d%s",name.c_str(),context.modelId,context.actor,it->weapon,
                w.where.x,w.where.y,w.where.z,unsigned(w.onLine),size,unsigned(texture),actor.wounds.size(),context.serial-it->serial,mesh.empty()?"body":mesh.c_str(),targets.size(),woundRoomLimit,w.exit?" exit":"");}
        }
        if(count){re3wound::ShotBlood blood;blood.actor=context.actor;blood.entry=made[0].where;blood.normal=made[0].normal;blood.direction=direction;
            blood.weapon=it->weapon;blood.serial=context.serial;blood.colour=actor.bloodLightView;
            blood.hue=context.isPlayer?re3wound::HueRed:re3wound::bloodHueOf(context.modelId);   // release 1.50: green blood of the creatures
            blood.floorY=actorFloorY(context.actor);   // fix 2026-11-11: was the actor's own y (in the air while it jumps)
            if(count>1&&made[1].exit){blood.hasExit=true;blood.exit=made[1].where;}
            if(re3wound::shotBlood.size()<64)re3wound::shotBlood.push_back(blood);}
        else if(logged<400){++logged;log("MODEL_WOUND_MISS %s model=%02x weapon=%02x targets=%zu (no surface at all)",name.c_str(),context.modelId,it->weapon,targets.size());}
        it=hits.erase(it);
    }
}
static void takeShots(const re3bridge::ActorContext& context,ActorRuntime& actor,const ModelAsset& body,const std::vector<re3model::SkinnedVertex>& skinned,
    const std::vector<uint8_t>* hidden,const std::string& name){
    takeShotsInto(context,actor,{KitShotTarget{&body,&skinned,hidden,std::string()}},name);
}
// 03.11b: a kit zombie (model-pack/kit.txt) takes the shot into every mesh drawn this frame: the body's shown regions and each
// part pack, posed now; the wound belongs to the mesh it hit (Wound::mesh = the part's id, empty = the body) and is a patch of
// that mesh's own triangles and UVs. Same limit per actor (kMaxWounds, oldest first) and lifetime (the room visit) as on bodies.
struct WoundTestCandidate{void* actor=nullptr;float distance=0;re3model::Vec3 eye{},target{};uint32_t serial=0;unsigned region=0;};
static WoundTestCandidate woundTestBest;   // QA wound-test (proxy.cpp modelWoundTestRegion): nearest candidate of the last build
static void takeShotsKit(const re3bridge::ActorContext& context,ActorRuntime& actor,const std::vector<KitShotTarget>& targets,const std::string& name){
    takeShotsInto(context,actor,targets,name);
}
// The wounds as extra triangles over the skinned body (wound-decals: one alpha-cutout material per texture). Each
// vertex sits 1.5 units out along the normal and is then pulled 10 units toward the camera eye along its own view
// ray: the screen position stays exactly the same, the depth is always in front of the body (v12 used the normal
// offset alone, 2 units: at grazing angles that is less than the depth step and the body won the depth test).
static void appendWounds(re3wound::Window wounds,const std::vector<re3model::SkinnedVertex>& body,const std::vector<uint8_t>* hidden,
    const re3model::Projection& bodyProjection,re3bridge::ActorPlan& plan,const std::string& bodyId,const std::vector<uint8_t>* vertexBone=nullptr,uint32_t goneBones=0,const std::string* meshFilter=nullptr){
    if(wounds.empty())return;
    if(meshFilter&&std::none_of(wounds.begin(),wounds.end(),[&](const re3wound::Wound& w){return w.mesh==*meshFilter;}))return;
    re3model::Matrix3x4 view;if(!re3model::InverseAffine(bodyProjection.camera,view))return;
    const re3model::Vec3 eye{view.m[3],view.m[7],view.m[11]};
    auto decals=getModel("wound-decals");
    if(!decals||decals->mesh.materials.size()!=re3wound::kTextures){if(modelObserved.insert("wound-decals-unavailable").second)log("MODEL_WOUND_DECALS_UNAVAILABLE materials=%zu",decals?decals->mesh.materials.size():0);return;}
    re3model::Mesh mesh;std::vector<re3model::SkinnedVertex> placed;
    // v20: a body with lighting.txt is drawn by ShadeSculpted (appendModelJobs); its wounds are lit the same way, with the
    // occlusion of the body vertex each corner sits on, not by the plain native formula (lit patches on shaded skin)
    const auto found=re3model::AssetLightingStore().find(bodyId);std::vector<uint8_t> placedOcclusion;
    const re3model::AssetLighting* bodyLight=found!=re3model::AssetLightingStore().end()&&found->second.sculpted&&bodyProjection.shade==&re3model::ShadeNativeNccs&&bodyProjection.shadeContext?&found->second:nullptr;
    for(unsigned texture=0;texture<re3wound::kTextures;++texture){
        auto material=decals->mesh.materials[texture];material.firstIndex=uint32_t(mesh.indices.size());
        material.flags|=re3model::BloodHueFlags(woundHue);   // release 1.50: green blood of the creatures
        for(const auto& wound:wounds){
            if(meshFilter&&wound.mesh!=*meshFilter)continue;
            if(wound.texture!=texture||std::any_of(wound.corners.begin(),wound.corners.end(),[&](uint32_t v){return v>=body.size();}))continue;
            for(size_t t=0;t<wound.material.size();++t){
                if(hidden&&wound.material[t]<hidden->size()&&(*hidden)[wound.material[t]])continue;
                if(vertexBone&&goneBones){const uint32_t v=wound.corners[wound.triangles[t*3]];if(v<vertexBone->size()&&((goneBones>>(*vertexBone)[v])&1u))continue;}
                for(unsigned k=0;k<3;++k){const uint32_t corner=wound.triangles[t*3+k];const auto& source=body[wound.corners[corner]];const auto normal=re3model::Normalize(source.normal);
                    const auto out=source.position+normal*1.5f,toEye=eye-out;const float distance=std::sqrt(re3model::Dot(toEye,toEye));
                    const auto position=distance>40.f?out+toEye*(10.f/distance):out;
                    placed.push_back({position,normal,{wound.uv[corner*2],wound.uv[corner*2+1]}});mesh.indices.push_back(uint32_t(placed.size()-1));
                    if(bodyLight)placedOcclusion.push_back(wound.corners[corner]<bodyLight->occlusion.size()?bodyLight->occlusion[wound.corners[corner]]:uint8_t(255));}
            }
        }
        material.indexCount=uint32_t(mesh.indices.size())-material.firstIndex;mesh.materials.push_back(material);
    }
    if(placed.empty())return;
    mesh.vertices.resize(placed.size());
    auto projection=bodyProjection;projection.hiddenMaterials=nullptr;projection.sortWithinBucketByMaterial=false;projection.vertexTint=nullptr;
    if(re3wound::bloodBrightness!=1.f){uint32_t t=projection.tintARGB&0xff000000u;   // fx 2026-11-11e: the blood brightness (this path cannot go over white)
        for(unsigned s=0;s<24;s+=8)t|=uint32_t((std::min)(255.f,float((projection.tintARGB>>s)&255u)*re3wound::bloodBrightness+.5f))<<s;projection.tintARGB=t;}
    re3model::SculptedLighting sculpted;
    if(bodyLight){sculpted=re3model::MakeSculptedLighting(*static_cast<const re3model::NativeLighting*>(bodyProjection.shadeContext),*bodyLight,{0,-1,0});
        sculpted.occlusion=bodyLight->occlusion.empty()?nullptr:&placedOcclusion;projection.shade=nullptr;projection.shadeVertex=&re3model::ShadeSculpted;projection.shadeContext=&sculpted;}
    re3model::FrameGeometry geometry;std::string error;
    auto interp=fps60Record(decals.get(),placed,projection);projection.recordSources=interp!=nullptr;
    if(!re3model::PrepareFrame(mesh,placed,projection,geometry,&error)||geometry.vertices.empty())return;
    auto sources=std::move(geometry.sources);
    HRESULT hr;auto gpu=modelRenderer.upload(mesh,geometry,decals->textures,false,&hr);if(!gpu)return;
    if(interp&&sources.size()==gpu->vertexCount){interp->sources=std::move(sources);gpu->interp=interp;}
    for(size_t index=0;index<gpu->slices.size();++index){auto job=std::make_shared<ModelJob>();job->geometry=gpu;job->slice=index;job->name="wound-decals";plan.jobs.push_back({wallSliceBucket(gpu->slices[index].bucket),reinterpret_cast<uintptr_t>(job.get()),job});}
}
// Bones of a follow.txt extra mesh: the part's world matrix with its own scale (4358F0 scales the part matrix when
// flags&4 and render attributes lack 0x10), times station frames from the part's current vertices: origin = centroid,
// rotation = shortest arc from the rest chain direction. Rest stations are the translations of the inverse binds.
// Unreadable vertices keep the rest stations (rigid worm on the scaled part matrix).
static std::vector<re3model::Matrix3x4> followNativePart(ModelAsset& asset,const re3bridge::PartSnapshot& part,unsigned index){
    re3model::Matrix3x4 world=re3model::FromNativeMatrix(part.world);
    if((part.flags&4)&&!(part.renderAttributes&0x10)&&part.renderAttributes)
        for(unsigned r=0;r<3;++r)for(unsigned c=0;c<3;++c)world.m[r*4+c]*=part.scale[c]*(1.f/4096.f);
    const size_t n=asset.followStations.size();std::vector<re3model::Vec3> rest(n),now(n);
    for(size_t k=0;k<n;++k){const float* ib=asset.mesh.inverseBind[k].m;rest[k]={-ib[3],-ib[7],-ib[11]};now[k]=rest[k];}
    const void* verts=part.runtimeMesh&&re3bridge::detail::Accessible(part.runtimeMesh,24)?re3bridge::detail::Read<const void*>(part.runtimeMesh,0):nullptr;
    const bool native=verts&&re3bridge::detail::Read<uint16_t>(part.runtimeMesh,8)==asset.followVertices&&re3bridge::detail::Accessible(verts,asset.followVertices*8);
    float moved=0;
    if(native)for(size_t k=0;k<n;++k){
        re3model::Vec3 c{};for(auto i:asset.followStations[k]){const auto* p=static_cast<const int16_t*>(verts)+size_t(i)*4;c=c+re3model::Vec3{float(p[0]),float(p[1]),float(p[2])};}
        now[k]=c*(1.f/float(asset.followStations[k].size()));const auto d=now[k]-rest[k];moved=(std::max)(moved,std::sqrt(re3model::Dot(d,d)));
    }
    char note[96];sprintf_s(note,"follow:%s:%u",asset.id.c_str(),index);
    if(modelObserved.insert(note).second)log("MODEL_FOLLOW %s part=%u native=%u moved=%.0f scale=%d,%d,%d",asset.id.c_str(),index,unsigned(native),moved,part.scale[0],part.scale[1],part.scale[2]);
    if(moved>1&&!asset.followMoved){asset.followMoved=true;log("MODEL_FOLLOW_MOVED %s part=%u moved=%.0f (native morph followed)",asset.id.c_str(),index,moved);}
    std::vector<re3model::Matrix3x4> bones(n);
    for(size_t k=0;k<n;++k){
        const size_t a=k?k-1:0,b=k+1<n?k+1:n-1;
        const re3model::Vec3 d0=re3model::Normalize(rest[b]-rest[a]),d1=re3model::Normalize(now[b]-now[a]),v=re3model::Cross(d0,d1);
        const float c=re3model::Dot(d0,d1);re3model::Matrix3x4 station;
        if(c>-0.999f){const float h=1.f/(1.f+c);
            station.m[0]=c+h*v.x*v.x;station.m[1]=h*v.x*v.y-v.z;station.m[2]=h*v.x*v.z+v.y;
            station.m[4]=h*v.x*v.y+v.z;station.m[5]=c+h*v.y*v.y;station.m[6]=h*v.y*v.z-v.x;
            station.m[8]=h*v.x*v.z-v.y;station.m[9]=h*v.y*v.z+v.x;station.m[10]=c+h*v.z*v.z;}
        station.m[3]=now[k].x;station.m[7]=now[k].y;station.m[11]=now[k].z;
        bones[k]=re3model::Multiply(world,station);
    }
    return bones;
}
// fix 2026-10-25: caps over the holes that hidden limb triangles leave: one fan per border loop, each vertex skinned with its
// border vertex's weights (the centre with the loop's summed weights), so one cap closes both the body and the falling piece.
// Packs with a Stump material (zombies) get stump.png projected on the loop plane, others (creatures) one texel of the
// surface around the hole. Built once per mask (nullptr: none).
// fix 2026-10-25: the bone with the largest summed weight of every vertex and triangle (enemy parts gone or split off), on first use
static void ensureTriangleBones(ModelAsset& asset){
    if(!asset.triangleBone.empty())return;
    const auto& mesh=asset.mesh;asset.vertexBone.resize(mesh.vertices.size());asset.triangleBone.resize(mesh.indices.size()/3);
    for(size_t v=0;v<mesh.vertices.size();++v){const auto& x=mesh.vertices[v];unsigned best=0;for(unsigned k=1;k<4;++k)if(x.weight[k]>x.weight[best])best=k;asset.vertexBone[v]=uint8_t(x.bone[best]);}
    for(size_t t=0;t<asset.triangleBone.size();++t){uint16_t bone[12];uint32_t sum[12]{};unsigned n=0,best=0;
        for(unsigned c=0;c<3;++c){const auto& x=mesh.vertices[mesh.indices[t*3+c]];
            for(unsigned k=0;k<4;++k){if(!x.weight[k])continue;unsigned j=0;while(j<n&&bone[j]!=x.bone[k])++j;if(j==n){bone[n++]=x.bone[k];}sum[j]+=x.weight[k];}}
        for(unsigned j=1;j<n;++j)if(sum[j]>sum[best])best=j;
        asset.triangleBone[t]=uint8_t(n?bone[best]:0);}
}
// Kit (round models-2026-11-02): skip = materials left out (the body's regions a kit part replaces: no cap where the body's
// own trousers would have been); stumpFrom = the pack whose Stump material caps a part without one (the body: kit parts).
static std::shared_ptr<ModelAsset> limbCaps(ModelAsset& body,uint32_t mask,uint64_t skip=0,const ModelAsset* stumpFrom=nullptr){
    const auto cacheKey=std::make_tuple(mask,skip,stumpFrom?stumpFrom->id:std::string());
    const auto found=body.caps.find(cacheKey);if(found!=body.caps.end())return found->second;
    auto& slot=body.caps[cacheKey];const auto& mesh=body.mesh;size_t stump=SIZE_MAX;
    for(size_t m=0;m<body.materialRegion.size();++m)if(body.materialRegion[m]==ModelAsset::Stump){stump=m;break;}
    if(body.triangleBone.size()*3!=mesh.indices.size()||body.textures.size()!=mesh.materials.size())return slot;
    // a borrowed stump: material index mesh.materials.size() stands for stumpFrom's Stump material and texture
    size_t borrowed=SIZE_MAX;
    if(!(stump<body.textures.size()&&body.textures[stump].albedo)&&stumpFrom&&stumpFrom->textures.size()==stumpFrom->mesh.materials.size())
        for(size_t m=0;m<stumpFrom->materialRegion.size()&&m<stumpFrom->textures.size();++m)if(stumpFrom->materialRegion[m]==ModelAsset::Stump&&stumpFrom->textures[m].albedo){borrowed=m;break;}
    const bool stumpTexture=(stump<body.textures.size()&&body.textures[stump].albedo)||borrowed!=SIZE_MAX;
    if(borrowed!=SIZE_MAX)stump=mesh.materials.size();
    std::map<std::array<uint32_t,3>,uint32_t> keys;std::vector<uint32_t> key(mesh.vertices.size());
    for(size_t v=0;v<key.size();++v){std::array<uint32_t,3> k;std::memcpy(k.data(),&mesh.vertices[v].position,12);key[v]=keys.emplace(k,uint32_t(keys.size())).first->second;}
    struct Edge{unsigned visible=0,hidden=0;uint32_t a=0,b=0,material=0;re3model::Vec3 away{};};std::map<std::pair<uint32_t,uint32_t>,Edge> edges;
    for(size_t m=0;m<mesh.materials.size();++m){if(m==stump||(m<64&&((skip>>m)&1u)))continue;
        for(uint32_t t=mesh.materials[m].firstIndex/3;t<(mesh.materials[m].firstIndex+mesh.materials[m].indexCount)/3;++t){const bool hidden=((mask>>body.triangleBone[t])&1u)!=0;
            for(unsigned k=0;k<3;++k){const uint32_t a=mesh.indices[t*3+k],b=mesh.indices[t*3+(k+1)%3],c=mesh.indices[t*3+(k+2)%3];
                auto& e=edges[{(std::min)(key[a],key[b]),(std::max)(key[a],key[b])}];
                if(hidden){++e.hidden;e.away=e.away+mesh.vertices[c].position;}else{++e.visible;e.a=a;e.b=b;e.material=uint32_t(m);}}}}
    std::map<uint32_t,const Edge*> next;for(const auto& [k,e]:edges)if(e.visible==1&&e.hidden)next[key[e.a]]=&e;
    auto cap=std::make_shared<ModelAsset>();cap->id=body.id+"-caps";cap->mesh.inverseBind=mesh.inverseBind;unsigned loops=0;
    cap->limbCap=true;   // fx3 2026-11-08 wall
    std::unordered_set<uint32_t> used;std::map<uint32_t,std::vector<uint32_t>> byMaterial;
    for(const auto& [start,first]:next){
        if(used.count(start))continue;std::vector<const Edge*> loop;uint32_t at=start;
        while(loop.size()<1024){const auto hit=next.find(at);if(hit==next.end()||used.count(at))break;used.insert(at);loop.push_back(hit->second);at=key[hit->second->b];if(at==start)break;}
        if(at!=start||loop.size()<3)continue;
        re3model::Vec3 c{},n{},away{};float awayCount=0;std::map<uint16_t,float> weights;
        for(size_t i=0;i<loop.size();++i){const auto& p=mesh.vertices[loop[i]->a].position,&q=mesh.vertices[loop[(i+1)%loop.size()]->a].position;c=c+p;n=n+re3model::Cross(p,q);
            away=away+loop[i]->away;awayCount+=float(loop[i]->hidden);for(unsigned k=0;k<4;++k)weights[mesh.vertices[loop[i]->a].bone[k]]+=mesh.vertices[loop[i]->a].weight[k];}
        c=c*(1.f/float(loop.size()));if(re3model::Dot(n,away*(1.f/awayCount)-c)<0)n=n*-1.f;n=re3model::Normalize(n);
        const auto e1=re3model::Normalize(re3model::Cross(n,std::abs(n.x)<0.9f?re3model::Vec3{1,0,0}:re3model::Vec3{0,1,0})),e2=re3model::Cross(n,e1);
        float radius=1;for(const auto* e:loop){const auto d=mesh.vertices[e->a].position-c;radius=(std::max)(radius,(std::max)(std::abs(re3model::Dot(d,e1)),std::abs(re3model::Dot(d,e2))));}
        const uint32_t material=stumpTexture?uint32_t(stump):loop[0]->material;const auto texel=mesh.vertices[loop[0]->a].uv;
        re3model::Vertex centre{};centre.position=c;centre.normal=n;centre.uv=stumpTexture?re3model::Vec2{0.5f,0.5f}:texel;
        std::vector<std::pair<float,uint16_t>> order;for(const auto& [b,w]:weights)order.push_back({w,b});std::sort(order.rbegin(),order.rend());
        float total=0;for(size_t k=0;k<4&&k<order.size();++k)total+=order[k].first;int sum=0;
        for(unsigned k=0;k<4;++k){centre.bone[k]=k<order.size()?order[k].second:0;centre.weight[k]=uint16_t(k<order.size()?std::lround(order[k].first/total*65535.f):0);sum+=centre.weight[k];}
        // fix 2026-10-25b: the rounding remainder (|r|<=2) goes to the largest weight. The old remainder slot wrapped to 65535
        // when the rounded weights summed to 65536 (EM18 left shoulder loop: two exact halves rounded up), so the linearly
        // skinned centre sat at twice its world position and its fan drew a thin stripe to the screen edge
        centre.weight[0]=uint16_t(int(centre.weight[0])+65535-sum);
        const uint32_t base=uint32_t(cap->mesh.vertices.size());cap->mesh.vertices.push_back(centre);
        for(const auto* e:loop){auto v=mesh.vertices[e->a];const auto d=v.position-c;v.normal=n;v.uv=stumpTexture?re3model::Vec2{0.5f+0.42f*re3model::Dot(d,e1)/radius,0.5f+0.42f*re3model::Dot(d,e2)/radius}:texel;cap->mesh.vertices.push_back(v);}
        auto& list=byMaterial[material];for(uint32_t i=0;i<loop.size();++i){list.push_back(base);list.push_back(base+1+i);list.push_back(base+1+(i+1)%uint32_t(loop.size()));}
        ++loops;
    }
    if(!loops)return slot;
    for(const auto& [m,list]:byMaterial){const bool lent=m==mesh.materials.size();auto material=lent?stumpFrom->mesh.materials[borrowed]:mesh.materials[m];
        material.firstIndex=uint32_t(cap->mesh.indices.size());material.indexCount=uint32_t(list.size());
        cap->mesh.indices.insert(cap->mesh.indices.end(),list.begin(),list.end());cap->mesh.materials.push_back(material);
        auto capTextures=lent?stumpFrom->textures[borrowed]:body.textures[m];if(capTextures.albedo)capTextures.albedo->AddRef();if(capTextures.stp)capTextures.stp->AddRef();cap->textures.push_back(capTextures);}
    if(skip||stumpFrom)log("MODEL_PART_CAPS %s mask=%x loops=%u triangles=%zu skip=%llx stump=%s",body.id.c_str(),mask,loops,cap->mesh.indices.size()/3,(unsigned long long)skip,borrowed!=SIZE_MAX?stumpFrom->id.c_str():"own");
    else log("MODEL_PART_CAPS %s mask=%x loops=%u triangles=%zu",body.id.c_str(),mask,loops,cap->mesh.indices.size()/3);
    return slot=cap;
}
// Round models-2026-11-02 (user item 12, the crawler): how far the engine left a part from where its skeleton parent puts
// it. 435750 composes every part with flags&1 as world(+40) = *(+6C) * local(+14) (425270 -> 507440, fixed point 4.12),
// +6C normally = parent part (+A4) + 0x40. A part on its own matrix (flags 2: skipped there) or re-parented to another
// matrix keeps where it was while its parent moves on: the distance of its origin from parent world * local translation.
static float nativeComposeDrift(const re3bridge::PartSnapshot& part,const re3bridge::PartSnapshot& parent){
    const auto local=re3bridge::detail::Read<re3bridge::Matrix32>(part.nativePart,0x14);const auto& p=parent.world;float d2=0;
    for(unsigned r=0;r<3;++r){
        const float expected=float(p.translation[r])+float(int64_t(p.rotation[r*3])*local.translation[0]+int64_t(p.rotation[r*3+1])*local.translation[1]+int64_t(p.rotation[r*3+2])*local.translation[2])/4096.f;
        const float d=expected-float(part.world.translation[r]);d2+=d*d;}
    return std::sqrt(d2);
}
// ---------------------------------------------------------------- zombie kit: choice and checks (round models-2026-11-02)
// part[r] = the pack drawn instead of the body's region r (Upper, Lower, Head); ownStump: the upper part has a Stump material
// (its neck stump replaces the body's when the head is blown off). bones: the bones that carry triangles in each part.
struct KitChoice{std::shared_ptr<ModelAsset> part[3];uint32_t bones[3]{};bool any=false,ownStump=false;uint32_t seed=0;};
static std::unordered_map<std::string,std::string> modelKitChecked;   // "<body>|<part>" -> "" usable, else the reason
static uint32_t kitMix(uint32_t h){h^=h>>16;h*=0x85ebca6bu;h^=h>>13;h*=0xc2b2ae35u;h^=h>>16;return h;}
// A part is drawn with the body's palette: same bone count and inverse binds (1e-3 relative), the body's linear skin, nothing
// the body path adds per asset (face rig, overlay wrap, worm stations, pose weights), at most 64 materials (GPU draw mask);
// textures above 2048 are refused (2 GB address space, FIX-2026-10-31-BIGTEX), heads above 1024 only logged
static std::string kitPartProblem(const ModelAsset& body,ModelAsset& part,unsigned region){
    char why[160];
    if(part.mesh.inverseBind.size()!=body.mesh.inverseBind.size()){sprintf_s(why,"bones=%zu body=%zu",part.mesh.inverseBind.size(),body.mesh.inverseBind.size());return why;}
    for(size_t b=0;b<body.mesh.inverseBind.size();++b)for(unsigned k=0;k<12;++k){const float x=part.mesh.inverseBind[b].m[k],y=body.mesh.inverseBind[b].m[k];
        if(!(std::abs(x-y)<=1e-3f*(std::max)(1.f,std::abs(y)))){sprintf_s(why,"inverse-bind bone=%zu element=%u part=%.4f body=%.4f",b,k,x,y);return why;}}
    if(part.dualQuaternion!=body.dualQuaternion||part.affineDualQuaternion!=body.affineDualQuaternion)return "skinning differs from the body";
    if(part.face.Valid()||part.poseWeights.valid||!part.wrap.empty()||!part.followStations.empty())return "face/pose-weights/wrap/follow not supported in a part";
    if(part.mesh.materials.empty()||part.mesh.materials.size()>64)return "materials 1..64";
    for(const auto& t:part.textures){D3DSURFACE_DESC desc{};if(!t.albedo||FAILED(t.albedo->GetLevelDesc(0,&desc)))continue;
        if(desc.Width>2048||desc.Height>2048){sprintf_s(why,"texture %ux%u > 2048",desc.Width,desc.Height);return why;}
        if(region==ModelAsset::Head&&(desc.Width>1024||desc.Height>1024)&&modelObserved.insert("kit-texture:"+part.id).second)log("MODEL_KIT_TEXTURE %s %ux%u above the head budget 1024 (drawn)",part.id.c_str(),desc.Width,desc.Height);}
    return {};
}
// ---------------------------------------------------------------- zombie kit: anti-repeat per room visit (round models-2026-11-03)
// User 3 Nov (D6): "in many rooms the same head shows up five times". The 2 Nov pick hashed every actor on its own, so a room
// of zombies of one look drew the same row again and again (single-row groups always, several rows by chance). Now, per room
// visit (stage and room; a change of either starts a new visit), the identities shown per region are counted over ALL
// bodies (KitRow::identity, the same look on two bodies counts once). A zombie's regions are resolved ONCE, at its first
// prepare in the visit (cached by actor object; again only when its body or a region's group changes, or kit.txt reloads):
// among the candidate rows of a region (after pair=, which wins over anti-repeat) only those whose identity the room shows
// least (none shown yet: all of them, so the first zombie gets exactly the 2 Nov pick); among those the weights and the same
// per-actor hash of 2 Nov (stage, room, actor slot, body) in the table order. Deterministic for the same order of first
// prepares. A zombie keeps its choice for its life in the visit; later (scripted) spawns join the same counts. A picked part
// that fails its checks (region drawn by the body) also counts the body's own identity of that region.
struct KitActorPick{std::string body,group[3];const std::vector<KitRow>* rows[3]{};int row[3]{-1,-1,-1};uint32_t seed=0;std::vector<std::pair<unsigned,std::string>> counted;};
struct KitRoomPicks{uint32_t room=~0u,entered=0,logged=0;bool changed=false;std::unordered_map<std::string,unsigned> shown[3];std::unordered_map<const void*,KitActorPick> actors;};
static KitRoomPicks kitPicks;
static unsigned modelKitLines=0,modelKitRoomLines=0;
static void kitPicksForget(){kitPicks.actors.clear();for(auto& s:kitPicks.shown)s.clear();kitPicks.changed=false;}
// once per room: MODEL_KIT_ROOM room= key= at=enter|update|leave actors= head=<identity:actors,...> upper= lower= (most shown first)
static void kitRoomSummary(const char* at){
    if(kitPicks.actors.empty()||modelKitRoomLines>=4000){kitPicks.changed=false;return;}
    std::string text[3];
    for(unsigned r=0;r<3;++r){std::vector<std::pair<std::string,unsigned>> list(kitPicks.shown[r].begin(),kitPicks.shown[r].end());
        std::sort(list.begin(),list.end(),[](const std::pair<std::string,unsigned>& a,const std::pair<std::string,unsigned>& b){return a.second!=b.second?a.second>b.second:a.first<b.first;});
        for(const auto& e:list){if(!text[r].empty())text[r]+=",";text[r]+=e.first+":"+std::to_string(e.second);}
        if(text[r].empty())text[r]="-";}
    ++modelKitRoomLines;
    log("MODEL_KIT_ROOM room=R%X%02X key=%04x at=%s actors=%zu head=%s upper=%s lower=%s",(kitPicks.room>>8)+1,kitPicks.room&255u,kitPicks.room,at,kitPicks.actors.size(),text[2].c_str(),text[0].c_str(),text[1].c_str());
    kitPicks.changed=false;kitPicks.logged=re3bridge::BuildSerial();
}
// beginModelBuild (every build) and resolveKit: a new visit when stage or room differ; the summary 90 builds (3 s) after the
// arrival and after later picks (at most every 90 builds), and at the leave if something changed since
static void kitRoomTick(uint32_t roomKey,uint32_t serial){
    if(roomKey!=kitPicks.room){if(kitPicks.changed)kitRoomSummary("leave");kitPicksForget();kitPicks.room=roomKey;kitPicks.entered=kitPicks.logged=serial;return;}
    if(kitPicks.changed&&serial-kitPicks.entered>=90&&serial-kitPicks.logged>=90)kitRoomSummary(kitPicks.logged==kitPicks.entered?"enter":"update");
}
static void kitCount(KitActorPick& pick,unsigned region,const std::string& identity){++kitPicks.shown[region][identity];pick.counted.push_back({region,identity});kitPicks.changed=true;}
static void kitRelease(KitActorPick& pick){
    for(const auto& c:pick.counted){auto it=kitPicks.shown[c.first].find(c.second);if(it!=kitPicks.shown[c.first].end()&&!--it->second)kitPicks.shown[c.first].erase(it);}
    pick.counted.clear();kitPicks.changed=true;
}
// Per actor and region: the row resolved for this visit (above); per frame the part pack of that row (lazy getModel, the
// checks once per (body, part)), as on 2 Nov.
static void resolveKit(const re3bridge::ActorContext& context,const std::string& bodyName,ModelAsset& body,const ResolvedLook& look,KitChoice& kit){
    kit=KitChoice{};
    const uint16_t stage=*(uint16_t*)(gameBase+0x661fa6),room=*(uint16_t*)(gameBase+0x661fa8);
    kitRoomTick(((uint32_t(stage)<<16)|(uint32_t(room)<<8))>>8,re3bridge::BuildSerial());
    std::string group[3];const std::vector<KitRow>* rows[3]{};bool matched=false;
    for(unsigned r=0;r<3;++r){group[r]=look.valid&&!look.regionGroup[r].empty()?look.regionGroup[r]:std::string("-");
        const auto hit=modelKit.find(bodyName+"|"+char('0'+r)+"|"+group[r]);if(hit!=modelKit.end()&&!hit->second.empty()){rows[r]=&hit->second;matched=true;}}
    if(!matched)return;   // no row for this actor: the 1.19 drawing, nothing counted
    uint32_t seed=2166136261u;auto mix=[&](uint32_t v){for(unsigned k=0;k<4;++k){seed^=(v>>(8*k))&255u;seed*=16777619u;}};
    mix(stage);mix(room);mix(uint32_t(reinterpret_cast<uintptr_t>(context.actor)));for(const char c:bodyName)mix(uint8_t(c));
    kit.seed=seed=kitMix(seed);
    auto cached=kitPicks.actors.find(context.actor);
    bool fresh=cached==kitPicks.actors.end()||cached->second.body!=bodyName||cached->second.seed!=seed;
    for(unsigned r=0;r<3&&!fresh;++r)fresh=cached->second.group[r]!=group[r]||cached->second.rows[r]!=rows[r];
    unsigned least[3]{},candidates[3]{};
    if(fresh){
        if(cached!=kitPicks.actors.end())kitRelease(cached->second);
        auto& pick=kitPicks.actors[context.actor];pick=KitActorPick{};pick.body=bodyName;pick.seed=seed;std::vector<std::string> tags;
        for(unsigned r=0;r<3;++r){pick.group[r]=group[r];pick.rows[r]=rows[r];if(!rows[r])continue;const auto& list=*rows[r];
            // pair=: the first tag picked by an earlier region that these rows carry keeps the choice among its rows
            const std::string* tag=nullptr;
            for(const auto& t:tags){for(const auto& row:list)if(row.pair==t){tag=&t;break;}if(tag)break;}
            // anti-repeat: the least shown identities of the room among the candidates
            unsigned low=~0u;std::vector<unsigned> shown(list.size(),0);
            for(size_t i=0;i<list.size();++i){if(tag&&list[i].pair!=*tag)continue;const auto it=kitPicks.shown[r].find(list[i].identity);shown[i]=it==kitPicks.shown[r].end()?0:it->second;low=(std::min)(low,shown[i]);++candidates[r];}
            unsigned total=0;for(size_t i=0;i<list.size();++i)if((!tag||list[i].pair==*tag)&&shown[i]==low)total+=list[i].weight;
            unsigned pickAt=kitMix(seed^(0x9e3779b9u*(r+1)))%total;int chosen=-1;
            for(size_t i=0;i<list.size();++i){if((tag&&list[i].pair!=*tag)||shown[i]!=low)continue;if(chosen<0)chosen=int(i);if(pickAt<list[i].weight){chosen=int(i);break;}pickAt-=list[i].weight;}
            pick.row[r]=chosen;least[r]=low;
            const auto& row=list[size_t(chosen)];if(!row.pair.empty()&&std::find(tags.begin(),tags.end(),row.pair)==tags.end())tags.push_back(row.pair);
            kitCount(pick,r,row.identity);
        }
        cached=kitPicks.actors.find(context.actor);
    }
    auto& pick=cached->second;
    const char* chosen[3]={"body","body","body"};
    for(unsigned r=0;r<3;++r){if(!pick.rows[r]||pick.row[r]<0)continue;const KitRow* row=&(*pick.rows[r])[size_t(pick.row[r])];
        if(row->asset=="body")continue;   // the body's own region won the pick
        auto part=getModel(row->asset);const std::string key=bodyName+"|"+row->asset;
        auto fallback=[&]{const auto own=kitIdentity(bodyName,r,group[r],"body");if(fresh&&own!=row->identity)kitCount(pick,r,own);};
        if(!part){if(modelObserved.size()<4000&&modelObserved.insert("kit-missing:"+key).second)log("MODEL_KIT_INVALID %s part=%s region=%u group=%s reason=unavailable (body region drawn)",bodyName.c_str(),row->asset.c_str(),r,group[r].c_str());fallback();continue;}
        auto checked=modelKitChecked.find(key);
        if(checked==modelKitChecked.end()){checked=modelKitChecked.emplace(key,kitPartProblem(body,*part,r)).first;
            if(!checked->second.empty())log("MODEL_KIT_INVALID %s part=%s region=%u group=%s reason=%s (body region drawn)",bodyName.c_str(),row->asset.c_str(),r,group[r].c_str(),checked->second.c_str());}
        if(!checked->second.empty()){fallback();continue;}
        part->characterBody=true;
        if(!part->triangleBoneMaskReady){ensureTriangleBones(*part);uint32_t mask=0;for(const auto b:part->triangleBone)if(b<32)mask|=1u<<b;part->triangleBoneMask=mask;part->triangleBoneMaskReady=true;}
        kit.bones[r]=part->triangleBoneMask;
        kit.part[r]=part;kit.any=true;chosen[r]=part->id.c_str();
    }
    if(kit.part[ModelAsset::Upper])for(const auto region:kit.part[ModelAsset::Upper]->materialRegion)kit.ownStump|=region==ModelAsset::Stump;
    // once per resolution (an actor's first prepare in the visit): the 2 Nov fields, then the identities, groups, how many
    // candidates each region had and how often the room already showed the picked identity (0 = not shown before)
    if(fresh&&modelKitLines<20000){++modelKitLines;std::string ids,groups,tail,pairText;
        for(unsigned r=0;r<3;++r){const char* tag=r==0?"u:":r==1?",l:":",h:";ids+=tag;groups+=tag;groups+=group[r];
            if(pick.rows[r]&&pick.row[r]>=0){const auto& row=(*pick.rows[r])[size_t(pick.row[r])];ids+=row.identity;char n[32];sprintf_s(n,"%s%u/%u",tag,least[r],candidates[r]);tail+=n;
                if(!row.pair.empty())pairText+=(pairText.empty()?"":",")+std::string(1,"ulh"[r])+":"+row.pair;}
            else{ids+="-";tail+=tag;tail+="-";}}
        log("MODEL_KIT %s model=%02x actor=%p upper=%s lower=%s head=%s seed=%08x stump=%s pair=%s ids=%s groups=%s shown/candidates=%s",bodyName.c_str(),context.modelId,context.actor,chosen[0],chosen[1],chosen[2],seed,kit.ownStump?"upper":"body",pairText.empty()?"-":pairText.c_str(),ids.c_str(),groups.c_str(),tail.c_str());}
}
// The visibility of a part's materials: its regions.txt tags, untagged = the region it replaces. Stump only in the upper part,
// while the head is blown off; Head while it is on.
static void kitPartMaterials(const ModelAsset& part,unsigned region,bool headGone,std::vector<uint8_t>& hidden){
    hidden.assign(part.mesh.materials.size(),0);
    for(size_t m=0;m<hidden.size();++m){const uint8_t tag=m<part.materialRegion.size()?part.materialRegion[m]:uint8_t(region);
        hidden[m]=uint8_t(tag==ModelAsset::Stump?!(headGone&&region==ModelAsset::Upper):tag==ModelAsset::Head?headGone:false);}
}
static re3story::Mesh storyPart(const re3bridge::PartSnapshot& p){
    uint32_t v=0;uint16_t t=0,q=0;
    if(!partMeshCounts(p,v,t,q))return {};
    return {v,t,q};
}
// In R20C, Jill in the tram conversation is an NPC. Unlike Carlos she
// inherits the player's part 4 and *its attachment* is at 15, not 22.
// Treating 15 as a replacement hand made the entire story double go native.
static const WeaponEntry* tramDisplay(const re3bridge::ActorContext& c,int storyOutfit){
    if(storyOutfit<0||c.isPlayer||!c.weaponId||c.bones.size()<16||c.bones.size()>17||
       (lightCameraKey()>>8)!=0x010cu||!c.bones[4].visible)return nullptr;
    const auto& a=c.bones[15];
    if(!re3story::tramLayout(c.weaponId,storyPart(c.bones[4]),a.visible,a.visible?storyPart(a):re3story::Mesh{}))return nullptr;
    const auto it=modelWeapons.find(c.weaponId);
    if(it==modelWeapons.end()||(a.visible&&!it->second.hide22&&it->second.aux22.empty()))return nullptr;
    return &it->second;
}
static bool prepareModelActor(void*,const re3bridge::ActorContext& context,re3bridge::ActorPlan& plan){
    ModelCostTimer cost(modelFramePrepareMs);
    struct Fps60Scope{Fps60Scope(const void* actor){fps60Actor=actor;fps60Occurrences.clear();}~Fps60Scope(){fps60Actor=nullptr;}} fps60Scope(context.actor);
    struct PlayerScope{PlayerScope(bool player){modelActorIsPlayer=player;}~PlayerScope(){modelActorIsPlayer=false;}} playerScope(context.isPlayer);
    static bool capturedCloseCamera=false;
    const bool autoCloseCamera=!capturedCloseCamera&&context.isPlayer&&*(uint16_t*)(gameBase+0x661fa6)==0&&*(uint16_t*)(gameBase+0x661fa8)==1&&*(uint16_t*)(gameBase+0x661faa)==0x1a&&GetPrivateProfileIntA("pilot","debug_warp",0,(root+"\\pilot.ini").c_str());
    if((modelPoseRequested||autoCloseCamera)&&context.isPlayer&&context.bones.size()>=15){
        modelPoseRequested=false;if(autoCloseCamera)capturedCloseCamera=true;std::ofstream out(root+(autoCloseCamera?"/native-pose-R1011A.json":"/native-pose.json"));
        auto matrix=[&](const re3bridge::Matrix32& m){out<<"[";for(int i=0;i<12;i++){if(i)out<<",";if(i%4==3)out<<m.translation[i/4];else out<<m.rotation[(i/4)*3+i%4]/4096.f;}out<<"]";};
        out<<"{\"schema\":\"re3-native-world-pose-v1\",\"serial\":"<<context.serial<<",\"model_id\":"<<unsigned(context.modelId)<<",\"weapon_id\":"<<unsigned(context.weaponId)<<",\"coordinate_space\":\"native world Y-down, matrices row-major 3x4 column-vector\",\"camera\":";matrix(context.camera);
        out<<",\"world_bones\":[";for(unsigned i=0;i<15;i++){if(i)out<<",";matrix(context.bones[i].world);}out<<"],\"weapon_hand_world\":";matrix(context.bones[4].world);out<<",\"projection_h\":"<<re3bridge::detail::Read<uint16_t>(context.gte.data(),0x78)<<",\"zsf3\":"<<re3bridge::detail::Read<int16_t>(context.gte.data(),0x80)<<"}";
        log("MODEL_POSE_SAVED serial=%u weapon=%02x",context.serial,context.weaponId);
    }
    // characters need their full skeleton (checked below against the rule); Nemesis tentacles have 6 bones, the EM26
    // baby spider a single part
    if(!modelActive||modelFatal||!gameDevice||!gogWrapper||context.bones.empty())return false;
    const bool jill=context.isPlayer&&context.modelId==0&&hdJillCostume(context)==0;
    if((jill||(!context.isPlayer&&context.modelId==0x54))&&context.bones.size()<15)return false;
    const bool dario=!context.isPlayer&&context.modelId==0x54;
    const ActorRule* rule=(jill||dario||modelParity)?nullptr:findActorRule(context);
    if(!jill&&!dario&&!rule)return false;
    const unsigned boneCount=rule?rule->bones:15u;
    if(context.bones.size()<boneCount)return false;
    // The standard player and her attached weapon, and the characters of actors.txt, opt into other rooms.
    // Dario, props and diagnostic parity keep their original pilot scope.
    if(!pilotRoom()&&!(context.isPlayer&&context.modelId<=1&&!modelParity&&modelJillAllRooms)&&!(rule&&modelCharactersAllRooms))return false;
    // NPC hand+weapon: part 15 shown over the hidden hand part 4, or (Brad/Carlos cutscenes, October 2026 log) the
    // engine swapped the mesh objects of parts 4 and 15 and part 4 itself draws hand+weapon.
    // Enemy spare torso in part 15 (EM17, R118 corridor, October 2026): drawn by the HD body with the upper texture
    // var-<torso15>.png. Before this it was taken for an NPC weapon and kept the whole zombie native without a log line.
    const bool torso15Shown=rule&&!rule->player&&!rule->torso15.empty()&&context.bones.size()>15&&context.bones[15].visible;
    // fix 2026-10-25b: not for player rules (Jill PL01, Carlos): their parts 15-20 are the weapon's effect parts (mine thrower:
    // one mine per round in parts 15..20, part 15 visible while the first mine flies) and stay native as for Jill PL00
    const int storyOutfit=jillStorySlot(context);
    const WeaponEntry* tram=rule&&rule->speaker==0&&boneCount==15?tramDisplay(context,storyOutfit):nullptr;
    const bool weapon15Shown=rule&&!rule->player&&!torso15Shown&&!tram&&boneCount==15&&context.bones.size()>15&&context.bones[15].visible;
    uint32_t handVertices=0;uint16_t handTriangles=0,handQuads=0;
    const bool weaponInHand4=rule&&rule->hasWeaponMesh&&boneCount==15&&partMeshCounts(context.bones[4],handVertices,handTriangles,handQuads)&&
        handVertices==rule->weaponMesh.vertices&&handTriangles==rule->weaponMesh.triangles&&handQuads==rule->weaponMesh.quads;
    if((weapon15Shown||weaponInHand4)&&rule->weapon15.empty())return false;
    // Enemy head part hidden or in the native special state (render 0x20 with a collapsed scale: blown off by a
    // magnum/shotgun hit): the HD body drops its head region and shows the neck stump instead of going native.
    bool headGone=false;
    // fix 2026-10-25: enemy part states no longer send the whole actor native. Native per-part update 435750: flags 2 = own
    // matrix (not rebuilt from the parent), flags 8 = fall physics 436D40 (parts_down / explosion drops set 0xA, the part is
    // hidden after the last bounce and its children get flags&~1|8); render 0x20 = shatter 436F70 (polygons fly, flags
    // cleared after 28 frames); flags 4 = scale applied at draw (4358F0). HD: a gone or shattering part loses the triangles
    // of its bone (the shatter itself stays native), a falling part with its children is a rigid HD piece on its own matrix,
    // a scale goes into the bone matrix. The head of a pack with regions keeps the Head/Stump switch.
    // (zombies, creatures, Nemesis; NPCs with a held weapon keep the whole-actor fallback)
    const bool enemyParts=rule&&!rule->player&&rule->weapon15.empty();uint32_t partGone=0,partShatter=0,partFalling=0,partScaled=0;
    // v20: a player decapitated by a Hunter (EM22 grab routine 4C9780 reddens parts 0,1,2,5, then the head is hidden;
    // user log 2026-10-24, R40F: head flags=1 render=4) is drawn with the headless pack instead of going native
    const std::string headlessAsset=!context.isPlayer||modelParity?std::string():jill?std::string("jill-standard-headless"):rule?rule->headless:std::string();
    for(unsigned i=0;i<boneCount;i++){const auto& part=context.bones[i];
        if(rule&&i<32&&((rule->cutParts>>i)&1u))continue; // fix 2026-10-25: a cut= part is the body pack's business (parts.txt)
        // Native MDF keeps transform-only bones with <4 mesh vertices and
        // renderAttributes=0; their surfaces are drawn by other weighted parts.
        const bool expectedGeometry=rule?((rule->geometry>>i)&1u)!=0&&!(weapon15Shown&&i==4)&&!(torso15Shown&&i==0):jill?(i==0||i==1||i==2||i==4||i==5||i==7||i==8||i==10||i==13):(i==0||i==1||i==2||i==4||i==5||i==7||i==8||i==11||i==14);
        const bool semanticHidden=expectedGeometry&&(!(part.flags&1)||!(part.renderAttributes&1));
        const bool scaleAlreadyInWorld=(part.renderAttributes&0x10)||part.renderAttributes==0;
        const bool scaled=(part.flags&4)&&!scaleAlreadyInWorld&&(part.scale[0]!=4096||part.scale[1]!=4096||part.scale[2]!=4096);
        if(enemyParts&&i<32){const uint32_t bit=1u<<i;const bool shatter=(part.renderAttributes&0x20)!=0;
            const bool hidden=expectedGeometry?semanticHidden:rule->partScale?!(part.flags&1)||!(part.renderAttributes&1):(part.flags&9)==8;
            // a zero scale axis (EM3E/EM27 growing in from 0) is gone rather than a singular bone the skin would refuse
            const bool flat=scaled&&(!part.scale[0]||!part.scale[1]||!part.scale[2]);
            if(hidden||shatter||flat)partGone|=bit;else if((part.flags&0xb)==0xb)partFalling|=bit;else if(scaled)partScaled|=bit;
            if(shatter&&part.visible)partShatter|=bit;
            continue;}
        if(i==1&&!headlessAsset.empty()&&!(part.renderAttributes&1)&&(part.renderAttributes&4)){headGone=true;continue;}
        if(semanticHidden||scaled||(part.renderAttributes&0x20)){if(modelObserved.insert("native-special-part:"+std::to_string(i)).second)log("MODEL_NATIVE_PART_FALLBACK part=%u flags=%x render=%x scale=%d,%d,%d",i,part.flags,part.renderAttributes,part.scale[0],part.scale[1],part.scale[2]);return false;}
    }
    const bool cemetery=enemyParts&&boneCount==17&&context.modelId==0x30&&rule->asset=="creature-em30"&&
        re3exe::gRunning==re3exe::Exe::Main&&
        re3story::cemeteryLayout(lightCameraKey()>>8,context.modelId,unsigned(context.bones.size()),
            storyPart(context.bones[0]),storyPart(context.bones[1]),storyPart(context.bones[8]));
    // Enemies: a visible part past the skeleton that is not the handled weapon (torn-open torso of EM17 and
    // similar) keeps the whole actor native. Player parts 15-20 are effect quads and stay native as for Jill.
    if(rule&&!rule->player)for(size_t i=boneCount;i<context.bones.size();++i)if(context.bones[i].visible&&!(i==15&&(weapon15Shown||torso15Shown||tram))&&
        !(i<64&&((rule->keepNative>>i)&1))&&!rule->extraParts.count(unsigned(i))){
        if(modelObserved.insert("extra-part:"+rule->asset+":"+std::to_string(i)).second)log("MODEL_EXTRA_PART_FALLBACK %s part=%zu",rule->asset.c_str(),i);return false;}
    if(!modelRenderer.resetDevice(gameDevice))return false;
    std::string name=rule?(modelLastLook.valid&&!modelLastLook.body.empty()?modelLastLook.body:rule->asset):modelParity?(jill?"parity-jill":"parity-dario"):(jill?"jill-standard":"dario");
    // Jill also appears as an NPC during story scenes when another player is active.
    if(storyOutfit>=0&&rule&&rule->speaker==0)name=jillOutfits[storyOutfit].asset;
    if(headGone&&context.isPlayer)name=headlessAsset;
    auto body=jillLoadBody(context,storyOutfit,headGone,name,getModel);if(!body)return false;
    // fix 2026-11-07/08: at a masked wall (kWallSplit): every job of this actor (body, kit, pieces, caps, weapons, wounds)
    struct WallSplitScope{WallSplitScope(const re3bridge::ActorContext& c,const std::string& n){gpuForcedBucket=modelParity?-1:wallSplitBegin(c,n);if(modelParity)gpuWallSplit=GpuWallSplit{};}~WallSplitScope(){wallSplitEnd();}} wallSplitScope(context,name);
    if(rule||headGone){body->characterBody=true;if(body->mesh.inverseBind.size()!=boneCount){if(modelObserved.insert("bone-mismatch:"+name).second)log("MODEL_UNAVAILABLE %s has %zu bones, native skeleton %u",name.c_str(),body->mesh.inverseBind.size(),boneCount);return false;}}
    // fix 2026-10-25: native 4A32D0/4A3460/4A4BB0 (EM36 acid, R509) drop the left arm (6,8 fall), head (2 hidden, spare 22
    // falls) and right forearm (4 hidden, spare 23 and hand 5 fall); the EM38 death 476840 shatters limbs (render 0x20).
    // A cut= part hidden, falling (flags 2|8) or shattering is absent; a shattering one keeps its native draw (the effect).
    uint32_t cutAbsent=0,cutShatter=0,cutTree=0;int cutParent[32];
    if(rule&&rule->cutParts){const uintptr_t first=reinterpret_cast<uintptr_t>(context.parts);const unsigned cutBones=boneCount<32u?boneCount:32u;
        for(unsigned i=0;i<cutBones;++i){const uintptr_t p=re3bridge::detail::Read<uintptr_t>(context.bones[i].nativePart,0xa4);
            cutParent[i]=p>=first&&(p-first)%re3bridge::kPartStride==0&&(p-first)/re3bridge::kPartStride<cutBones?int((p-first)/re3bridge::kPartStride):-1;}
        for(unsigned i=0;i<cutBones;++i){const auto& b=context.bones[i];if(!((rule->cutParts>>i)&1u))continue;
            if(!(b.flags&1)||!(b.renderAttributes&1)||(b.flags&0xa)==0xa||(b.renderAttributes&0x20))cutAbsent|=1u<<i;
            if((b.renderAttributes&0x20)&&b.visible)cutShatter|=1u<<i;}
        // the native children of an absent cut part (EM36 part 7 gets flags 8 under the falling arm 6) are the cut's business
        // too (their triangles sit in its parts.txt materials): no enemyParts split, reattach or limb caps for them
        for(unsigned i=0;i<cutBones;++i)for(int a=cutParent[i],n=0;a>=0&&n<32;a=cutParent[a],++n)if((cutAbsent>>a)&1u){cutTree|=1u<<i;break;}
        partGone&=~cutTree;partFalling&=~cutTree;partScaled&=~cutTree;}
    if(cutAbsent&&body->materialParts.empty()){if(modelObserved.insert("cut-native:"+name).second)log("MODEL_NATIVE_PART_FALLBACK %s absent=%x (no parts.txt)",name.c_str(),cutAbsent);return false;}
    // Body regions (zombies): per-actor clothing textures of the resolved look, head/stump switch.
    const bool zones=rule&&!body->materialRegion.empty();
    const bool hasHeadRegion=zones&&std::find(body->materialRegion.begin(),body->materialRegion.end(),uint8_t(ModelAsset::Head))!=body->materialRegion.end();
    if(headGone&&context.isPlayer&&modelObserved.insert("headless:"+name).second)log("MODEL_HEADLESS %s model=%02x head flags=%x render=%x torso render=%x",name.c_str(),context.modelId,context.bones[1].flags,context.bones[1].renderAttributes,context.bones[0].renderAttributes);
    const int head=enemyParts?rule->headPart:-1;
    unsigned pieces=0,pieceRoot[32]{},depth[32]{};int pieceParent[32]{},parent[32]{};uint32_t pieceBones[32]{},split=0,reattach=0,partDetached=0;
    // parent part pointer at +0xA4 (enemies: always, the torn-off test below needs it)
    if(enemyParts){const uintptr_t first=reinterpret_cast<uintptr_t>(context.parts);
        for(unsigned i=0;i<boneCount;++i){const uintptr_t p=re3bridge::detail::Read<uintptr_t>(context.bones[i].nativePart,0xa4);
            parent[i]=p>=first&&(p-first)%re3bridge::kPartStride==0&&(p-first)/re3bridge::kPartStride<boneCount?int((p-first)/re3bridge::kPartStride):-1;}
        for(unsigned i=0;i<boneCount;++i)for(int a=parent[i];a>=0&&depth[i]<32;a=parent[a])++depth[i];}
    // Round models-2026-11-02 (user item 12): the zombie torn at the waist. Its damage routine for the strong hits (table
    // 52E960 / 52F190 by the hit kind +12C: 4-8, 10, 24, 27 = shotgun, magnum, grenade rounds...) is 4C1090 (EM10 family:
    // EM10-15, 17, 2C...; 4C119B) and 4D1480 (EM16 family: EM16, 18-1F; 4D15AD). With chance 1/4 (always when +133 bit 4,
    // never in the censored build: 425540) it gives the hips (EM10 family part 8, EM16 family part 6) and both thighs
    // (9, 12 / 7, 9) flags |= 0x22 (2: own matrix, 435750 stops composing them; 0x20: own visibility test) and render |=
    // 0x1000 (4358F0: lit at the part's own position, hips also 4 = red), shins and feet flags |= 0x20. The torso, root
    // part 0, then crawls away with the actor while the legs keep their frozen matrices and kick (shins and feet still
    // animate on the frozen thighs). The HD body skinned the waist with bones 0 and the hips on these two matrices: the
    // strip from the legs to the crawling torso. Same test catches EM10's flying head (4BC780: part 1 flags |= 0x22, own
    // physics) and a part re-parented to another matrix (4C043D: hips +6C -> actor+4C).
    // A part on its own matrix (flags 2 or +6C not its parent's +40) that lies more than 12 units from where its parent
    // would put it (nativeComposeDrift; an attached part is exact to rounding) is torn off: it and its native children are
    // one HD piece on the game's matrices, as a falling part, the body caps the cut. Latched per actor while it stays on
    // its own matrix (no flicker as the drift passes the threshold).
    // A torn-off part whose frozen matrix was never composed (the zombie torn while it was not drawn yet: 435750 runs from the
    // draw path, the parts' world matrices are still zero, QA 2026-11-02 R10D) collapses to a point natively: it and its
    // children are gone for the HD body too (the old drawing stretched the waist to the world origin).
    uint32_t partCollapsed=0;
    if(enemyParts){auto& latched=actorState(context.actor,context.modelId,name,context.serial).detachedParts;uint32_t own=0;
        for(unsigned i=0;i<boneCount&&i<32;++i){const uint32_t bit=1u<<i;const auto& b=context.bones[i];
            if(parent[i]<0||((partGone|partFalling|cutTree|cutAbsent|rule->cutParts)&bit)||(b.renderAttributes&0x20)||!(b.flags&1))continue;
            const auto& up=context.bones[parent[i]];
            const bool redirected=re3bridge::detail::Read<uintptr_t>(b.nativePart,0x6c)!=reinterpret_cast<uintptr_t>(up.nativePart)+0x40;
            if(!(b.flags&2)&&!redirected)continue;
            own|=bit;
            {const auto* m=b.world.rotation;const double det=(double(m[0])*(double(m[4])*m[8]-double(m[5])*m[7])-double(m[1])*(double(m[3])*m[8]-double(m[5])*m[6])+double(m[2])*(double(m[3])*m[7]-double(m[4])*m[6]))/(4096.0*4096.0*4096.0);
                if(std::abs(det)<0.25){partCollapsed|=bit;continue;}}
            if((latched&bit)||((partGone|partFalling|latched)>>parent[i])&1u)continue;
            const float drift=nativeComposeDrift(b,up);if(!(drift>12.f))continue;
            latched|=bit;char note[96];sprintf_s(note,"detached:%s:%u:%x:%u",name.c_str(),i,b.flags,unsigned(redirected));
            if(modelObserved.size()<4000&&modelObserved.insert(note).second)log("MODEL_PART_DETACHED %s model=%02x actor=%p part=%u parent=%d flags=%x render=%x redirected=%u drift=%.0f",
                name.c_str(),context.modelId,context.actor,i,parent[i],b.flags,b.renderAttributes,unsigned(redirected),drift);}
        latched&=own&~partCollapsed;partDetached=modelDetachFix?latched:0u;
        if(partCollapsed&&modelDetachFix){uint32_t tree=0;
            for(unsigned b=0;b<boneCount&&b<32;++b)for(int a=int(b),n=0;a>=0&&n<32;a=parent[a],++n)if((partCollapsed>>a)&1u){tree|=1u<<b;break;}
            partGone|=tree;partDetached&=~tree;char note[96];sprintf_s(note,"collapsed:%s:%x",name.c_str(),tree);
            if(modelObserved.size()<4000&&modelObserved.insert(note).second)log("MODEL_PART_COLLAPSED %s model=%02x actor=%p parts=%x (own matrix never composed: drawn as gone, as natively)",name.c_str(),context.modelId,context.actor,tree);}}
    if(head>=0&&head<32&&hasHeadRegion&&(((partGone|partFalling|partScaled|partDetached)>>head)&1u)){headGone=true;partGone&=~(1u<<head);partScaled&=~(1u<<head);}
    // falling (and torn-off) pieces: the part and its native children (parent part pointer at +0xA4); nested falling parts
    // ride the outer one.
    // reattach: bones whose native matrix left the skeleton (falling, shattering, own matrix, or stale: 435750 only updates
    // parts with flags&1) follow their parent in the bind relation on the body, so no border vertex is pulled after them
    const uint32_t partLoose=partFalling|partDetached;
    if(partGone|partLoose){
        for(unsigned r=0;r<boneCount;++r)if((partLoose>>r)&1u){
            bool inner=false;for(int a=parent[r],n=0;a>=0&&n<32;a=parent[a],++n)inner|=((partLoose>>a)&1u)!=0;
            if(inner)continue;
            if(parent[r]<0){if(modelObserved.insert("native-falling-root:"+name).second)log("MODEL_NATIVE_PART_FALLBACK %s part=%u flags=%x falling without a parent",name.c_str(),r,context.bones[r].flags);return false;}
            uint32_t members=0;for(unsigned b=0;b<boneCount;++b)for(int a=int(b),n=0;a>=0&&n<32;a=parent[a],++n)if(a==int(r)){members|=1u<<b;break;}
            pieceRoot[pieces]=r;pieceParent[pieces]=parent[r];pieceBones[pieces++]=members;if(!(headGone&&int(r)==head))split|=members;
        }
        reattach=split;
        for(unsigned i=0;i<boneCount;++i){const auto& b=context.bones[i];if(((partGone>>i)&1u)&&(!(b.flags&1)||(b.flags&2)||(b.renderAttributes&0x20))&&parent[i]>=0)reattach|=1u<<i;}
    }
    // The independent tail in the cemetery can be the only surface still in
    // front of the camera. Keep its own skin and transform rather than using
    // the head/trunk as the visibility test for the whole actor.
    uint32_t visibleTail=0;
    if(cemetery&&split)for(unsigned i=1;i<=4;++i)if(context.bones[i].visible)visibleTail|=1u<<i;
    const bool canShowTail=cemetery&&re3story::tailPresent(rule->geometry,split,partGone,visibleTail);
    const bool noBody=enemyParts&&((partGone|split)&rule->geometry)==rule->geometry;
    if(noBody&&!canShowTail)return false;
    if(partGone|split)ensureTriangleBones(*body);
    std::vector<re3model::MaterialTextures> actorTextures;std::vector<uint8_t> hiddenMaterials;
    const bool partMaterials=rule&&!body->materialParts.empty();
    if(partMaterials){hiddenMaterials.assign(body->materialParts.size(),0);
        for(size_t m=0;m<hiddenMaterials.size();++m)hiddenMaterials[m]=uint8_t((body->materialParts[m].first&cutAbsent)||(body->materialParts[m].second&~cutAbsent));
        char note[128];sprintf_s(note,"cut:%s:%x",name.c_str(),cutAbsent);
        if(cutAbsent&&modelObserved.size()<4000&&modelObserved.insert(note).second)log("MODEL_PART_CUT %s model=%02x absent=%x",name.c_str(),context.modelId,cutAbsent);}
    // kit (round models-2026-11-02): the parts of this actor; the body's materials of replaced regions are hidden (and skipped by
    // its caps), the body's stump too when the upper part brings its own
    KitChoice kit;uint64_t kitBodySkip=0;
    if(zones){
        actorTextures=body->textures;if(!partMaterials)hiddenMaterials.assign(body->materialRegion.size(),0);
        auto look=modelLastLook;
        // the spare torso replaces the base torso only; an upper swap set already wears its own (EM17 set0 = same torso)
        if(torso15Shown&&look.regionGroup[ModelAsset::Upper].empty()){look.valid=true;look.regionGroup[ModelAsset::Upper]=rule->torso15;}
        if(!modelKit.empty()&&modelKitEnabled&&enemyParts&&!modelParity)resolveKit(context,name,*body,look,kit);
        for(size_t m=0;m<body->materialRegion.size();++m){const auto region=body->materialRegion[m];
            if(region==ModelAsset::Stump)hiddenMaterials[m]|=uint8_t(!headGone);
            if(region==ModelAsset::Head)hiddenMaterials[m]|=uint8_t(headGone);
            if(kit.any&&((region<=ModelAsset::Head&&kit.part[region])||(region==ModelAsset::Stump&&kit.ownStump))){hiddenMaterials[m]=1;if(m<64)kitBodySkip|=1ull<<m;continue;}
            if(region<=ModelAsset::Head&&look.valid&&!look.regionGroup[region].empty()){
                auto variant=[&](const std::string& group)->IDirect3DTexture9*{auto hit=body->variantTextures.find(group);
                    if(hit==body->variantTextures.end()){
                        auto tex=loadReplacement(gameDevice,0,"model-pack/"+name+"/var-"+group+".png",8);
                        if(tex){D3DSURFACE_DESC desc{};if(SUCCEEDED(tex->GetLevelDesc(0,&desc)))(desc.Pool==D3DPOOL_DEFAULT?body->textureBytes:body->bytes)+=size_t(desc.Width)*desc.Height*4;}
                        else log("MODEL_VARIANT_MISSING %s var-%s.png",name.c_str(),group.c_str());
                        hit=body->variantTextures.emplace(group,tex).first;
                    }
                    return hit->second;};
                const auto& group=look.regionGroup[region];auto* tex=variant(group);const size_t plus=group.find('+');
                if(!tex&&plus!=std::string::npos){
                    if(modelObserved.size()<4000&&modelObserved.insert("look-mix:"+name+":"+group).second)log("MODEL_LOOK_MIXED %s model=%02x sets=%s kept=%s",name.c_str(),context.modelId,group.c_str(),group.substr(0,plus).c_str());
                    tex=variant(group.substr(0,plus));
                }
                if(!tex)return false;
                actorTextures[m].albedo=tex;
            }
        }
        char note[512];sprintf_s(note,"look:%s:%s:%u",name.c_str(),look.text.c_str(),unsigned(headGone));
        if(modelObserved.size()<4000&&modelObserved.insert(note).second)log("MODEL_LOOK %s model=%02x look=%s upper=%s lower=%s head=%s headless=%u",name.c_str(),context.modelId,look.text.c_str(),
            look.regionGroup[0].empty()?"base":look.regionGroup[0].c_str(),look.regionGroup[1].empty()?"base":look.regionGroup[1].c_str(),look.regionGroup[2].empty()?"base":look.regionGroup[2].c_str(),unsigned(headGone));
    }
    // v20 EM35 (R30D): the rocket launcher Carlos blows up in the cutscene stays in render 0x20 (also while hidden) until a
    // retry shows it intact; meanwhile the native coat is torn (damage TIM pages) -> var-<group>.png replaces albedo.png
    if(!zones&&rule&&rule->blownPart>=0&&size_t(rule->blownPart)<context.bones.size()&&(context.bones[rule->blownPart].renderAttributes&0x20)){
        auto hit=body->variantTextures.find(rule->blownGroup);
        if(hit==body->variantTextures.end()){
            auto tex=loadReplacement(gameDevice,0,"model-pack/"+name+"/var-"+rule->blownGroup+".png",8);
            if(tex){D3DSURFACE_DESC desc{};if(SUCCEEDED(tex->GetLevelDesc(0,&desc)))(desc.Pool==D3DPOOL_DEFAULT?body->textureBytes:body->bytes)+=size_t(desc.Width)*desc.Height*4;}
            else log("MODEL_VARIANT_MISSING %s var-%s.png",name.c_str(),rule->blownGroup.c_str());
            hit=body->variantTextures.emplace(rule->blownGroup,tex).first;
        }
        if(hit->second){actorTextures=body->textures;
            for(size_t m=0;m<actorTextures.size()&&m<body->mesh.materials.size();++m)if(body->mesh.materials[m].albedoPath=="albedo.png")actorTextures[m].albedo=hit->second;
            if(modelObserved.insert("blown:"+name).second)log("MODEL_BLOWN %s model=%02x part=%d var-%s",name.c_str(),context.modelId,rule->blownPart,rule->blownGroup.c_str());}
    }
    std::vector<re3model::Matrix3x4> bones;for(unsigned i=0;i<boneCount;i++)bones.push_back(re3model::FromNativeMatrix(context.bones[i].world));
    auto& actor=actorState(context.actor,context.modelId,name,context.serial);
    if(modelMotionSmoothing&&!modelParity&&boneCount==15){
        auto& smoother=actor.motion;re3motion::Pose raw;std::copy(bones.begin(),bones.end(),raw.begin());
        auto& joints=actor.joints;
        const auto& shown=joints.Process(smoother.Process(raw,context.serial),context.serial);std::copy(shown.begin(),shown.end(),bones.begin());
        if(smoother.stats.frames>=300){const auto& s=smoother.stats;log("MODEL_MOTION %s frames=%u keys=%u held=%u smoothed=%u resets=%u max_hold=%u root_smoothed=%u offset_resets=%u",name.c_str(),s.frames,s.keys,s.heldFrames,s.smoothed,s.resets,s.maxHold,joints.rootSmoothed,joints.offsetResets);smoother.stats={};joints.rootSmoothed=joints.offsetResets=0;}
    }
    if(headGone){
        // the stump and the neck follow the torso: the native head matrix is collapsed after a blow-off
        re3model::Matrix3x4 headBind;
        const unsigned h=rule?unsigned(rule->headPart):1u;
        if(re3model::InverseAffine(body->mesh.inverseBind[h],headBind))bones[h]=re3model::Multiply(bones[0],re3model::Multiply(body->mesh.inverseBind[0],headBind));
    }
    // fix 2026-10-25: native part scale (EM27 growing in); reattached bones (see above), parents first
    for(unsigned i=0;i<boneCount&&i<32;++i)if((partScaled>>i)&1u)for(unsigned r=0;r<3;++r)for(unsigned c=0;c<3;++c)bones[i].m[r*4+c]*=context.bones[i].scale[c]*(1.f/4096.f);
    for(unsigned d=1;d<32&&reattach;++d)for(unsigned b=0;b<boneCount;++b){re3model::Matrix3x4 bind;
        if(((reattach>>b)&1u)&&depth[b]==d&&re3model::InverseAffine(body->mesh.inverseBind[b],bind))bones[b]=re3model::Multiply(re3model::Multiply(bones[parent[b]],body->mesh.inverseBind[parent[b]]),bind);}
    // the bones of an absent cut part and of its native children keep their bind relation to the nearest present ancestor
    // (parent part pointer +0xA4): the stump does not stretch after a falling part; the pieces use the part matrices
    if(cutAbsent){ // cutParent: see cutAbsent above
        for(unsigned b=0;b<boneCount&&b<32;++b){int gone=-1;for(int a=int(b),n=0;a>=0&&n<32;a=cutParent[a],++n)if((cutAbsent>>a)&1u)gone=a;
            if(gone<0)continue;int keep=cutParent[gone];while(keep>=0&&((cutAbsent>>keep)&1u))keep=cutParent[keep];
            re3model::Matrix3x4 bind;if(keep>=0&&re3model::InverseAffine(body->mesh.inverseBind[b],bind))bones[b]=re3model::Multiply(bones[keep],re3model::Multiply(body->mesh.inverseBind[keep],bind));}}
    // fix 2026-10-25c: Jill aiming the Western Custom straight ahead: the HD gun sits 6.4 deg nose-up in the hand (its grip
    // fix), so both arms are lowered from the shoulders by that much; gun and left hand follow (6-frame blend). Aiming up or
    // down stays native: the direction is the nearest native left wrist of the held aims (PL00W10 bank 2, weapon frame),
    // kept while the hand is off the gun (lever spin, reload, raise)
    float dropRot[9];re3model::Vec3 dropPivot{};bool dropped=false;
    if(context.isPlayer&&(context.modelId==0||context.modelId==1)&&!modelParity&&boneCount==15){
        const uint8_t sub=re3bridge::detail::Read<uint8_t>(context.actor,6);
        const bool aim=context.weaponId==0x10&&re3bridge::detail::Read<uint8_t>(context.actor,4)==1&&re3bridge::detail::Read<uint8_t>(context.actor,5)==5&&sub!=3;
        float want=aim?actor.drop:0.f;re3model::Matrix3x4 inv4;
        if(aim&&(sub==0||sub==1)&&re3model::InverseAffine(bones[4],inv4)){
            const re3model::Vec3 rel=re3grip::Origin(re3model::Multiply(inv4,bones[7]));
            const float ds=re3grip::Length(rel-re3model::Vec3{-46.6f,278.9f,-44.4f}),du=re3grip::Length(rel-re3model::Vec3{-55.7f,340.4f,61.5f}),dd=re3grip::Length(rel-re3model::Vec3{-85.9f,257.f,14.f});
            if((std::min)(ds,(std::min)(du,dd))<60)want=ds<du&&ds<dd?1.f:0.f;}
        if(context.serial!=actor.dropSerial){const bool fresh=actor.dropSerial==0||context.serial-actor.dropSerial>4;actor.dropSerial=context.serial;
            actor.drop=fresh?want:want>actor.drop?(std::min)(want,actor.drop+1.f/6):(std::max)(want,actor.drop-1.f/6);}
        if(actor.drop>0)dropped=re3handik::LowerArms(bones,6.4f*actor.drop,dropRot,dropPivot);
        if(dropped&&actor.drop>0.99f&&modelObserved.insert("arm-drop").second)log("MODEL_ARM_DROP weapon=%02x degrees=6.4",context.weaponId);
    }
    // v10: Jill (also with the harness, PL01) aiming a handgun up/down keeps the straight-aim left-hand grip
    if(context.isPlayer&&(context.modelId==0||context.modelId==1)&&!modelParity&&boneCount==15){
        const float grip=re3grip::LockLeftGrip(bones,context.weaponId);
        if(grip>0.99f&&modelObserved.insert("grip-lock").second)log("MODEL_GRIP_LOCK weapon=%02x",context.weaponId);
    }
    // fix 2026-10-25b: hand-ik.txt rows (Jill: left hand lower on the mine-thrower handle in aim, palm on the M4A1 handguard
    // outside aim); the factor per native state is logged once
    if(context.isPlayer&&!modelParity&&boneCount==15&&!modelHandIk.empty()){
        const uint8_t routine[3]={re3bridge::detail::Read<uint8_t>(context.actor,4),re3bridge::detail::Read<uint8_t>(context.actor,5),re3bridge::detail::Read<uint8_t>(context.actor,6)};int row=-1;
        const float f=re3handik::Apply(modelHandIk,actor.handIk,bones,context.modelId,context.weaponId,routine,context.serial,row);
        char note[96];sprintf_s(note,"hand-ik:%d:%02x:%02x:%u,%u,%u:%u",row,context.modelId,context.weaponId,routine[0],routine[1],routine[2],f>0.99f?2u:f>0?1u:0u);
        if(re3handik::Covers(modelHandIk,context.modelId,context.weaponId)&&modelObserved.size()<4000&&modelObserved.insert(note).second)
            log("MODEL_HAND_IK row=%d model=%02x weapon=%02x routine=%u,%u,%u factor=%.2f",row,context.modelId,context.weaponId,routine[0],routine[1],routine[2],f);
    }
    if(!body->skirt.points.empty()){
        const float swing=body->skirt.Apply(body->mesh,bones);
        if(std::abs(swing)>.6f && modelObserved.insert("skirt-stride:"+body->id).second)
            log("MODEL_SKIRT_STRIDE %s swing=%.3f",body->id.c_str(),swing);
    }
    if(!modelParity&&!headGone&&body->cervical.Apply(body->mesh,body->shoulderCorrective,bones)&&modelObserved.insert("neck:"+name).second)
        log("MODEL_CERVICAL_ACTIVE %s pivot=%.2f,%.2f,%.2f",name.c_str(),body->cervical.cfg.bind.x,body->cervical.cfg.bind.y,body->cervical.cfg.bind.z);
    if(!modelParity)driveFace(body,actor,jill?0:dario?1:rule->speaker,bones);
    auto projection=actorProjection(context);
    if(zones||partMaterials){projection.hiddenMaterials=&hiddenMaterials;projection.sortWithinBucketByMaterial=true;}
    std::vector<uint8_t> bodyHidden;
    if(partGone|split){bodyHidden.resize(body->triangleBone.size());for(size_t t=0;t<bodyHidden.size();++t)bodyHidden[t]=uint8_t(((partGone|split)>>body->triangleBone[t])&1u);projection.hiddenTriangles=&bodyHidden;projection.keepBones=~(partGone|split);}
    if(partGone|partShatter|partFalling|partScaled|partDetached){char note[160];sprintf_s(note,"parts:%s:%x:%x:%x:%x:%u:%x",name.c_str(),partGone,partShatter,partFalling,partScaled,unsigned(headGone),partDetached);
        if(modelObserved.size()<4000&&modelObserved.insert(note).second)log("MODEL_PART_SPLIT %s model=%02x gone=%x shatter=%x falling=%x scaled=%x headless=%u pieces=%u detached=%x",name.c_str(),context.modelId,partGone,partShatter,partFalling,partScaled,unsigned(headGone),pieces,partDetached);}
    re3model::NativeLighting lighting;
    const auto tint=re3bridge::detail::Read<uint32_t>(context.bones[0].nativePart,0x68)&0xffffffu;
    if(re3model::CaptureNativeLighting(lighting,context.worldLight,context.gte.data(),context.gte.size(),tint)){
        projection.shade=&re3model::ShadeNativeNccs;projection.shadeContext=&lighting;
        actor.nativeLight=lighting;actor.nativeLightKnown=true;   // fx 2026-11-11e
        // blood round 2026-11-07: the same native light on a white surface facing the camera / facing up (Y-down world)
        re3model::Material white;white.baseColorRGBA=0xffffffffu;
        re3model::Matrix3x4 view;re3model::Vec3 toEye{0,0,-1};
        if(re3model::InverseAffine(projection.camera,view))toEye=re3model::Normalize(re3model::Vec3{-view.m[2],-view.m[6],-view.m[10]});
        actor.bloodLightView=re3model::ShadeNativeNccs(&lighting,{},toEye,white);
        actor.bloodLightUp=re3model::ShadeNativeNccs(&lighting,{},re3model::Vec3{0,-1,0},white);
    }
    // lighting round 2026-11-10: every draw of this actor casts and receives its shadow; kept only when the actor is drawn HD
    struct LightScope{bool commit=false;~LightScope(){lightActorCentreKnown=false;if(gpuShadowGroup){if(commit)lightCommitActor(gpuShadowGroup);gpuShadowGroup.reset();}}} lightScope;
    if(projection.shade==&re3model::ShadeNativeNccs&&!modelParity)gpuShadowGroup=lightBeginActor(context,lighting,bones,name);
    // fx 2026-11-11f: the middle of the actor: body, weapon and kit parts are lit by the same fire
    if(lightFireOn&&!bones.empty()){re3model::Vec3 middle{};for(const auto& b:bones)middle=middle+re3model::Vec3{b.m[3],b.m[7],b.m[11]};lightActorCentre=middle*(1.f/float(bones.size()));lightActorCentreKnown=true;}
    std::shared_ptr<ModelAsset> weapon,weaponAux;
    const WeaponEntry* weaponRule=tram;
    const unsigned attachment=tram?15u:22u;
    uint8_t equippedItem=0;
    if((jill||(rule&&rule->player))&&!modelParity&&context.weaponId){
        // the main game's player with an aliased inventory item (Glock 18C 53/54 = M92F 03)
        if(context.actor==reinterpret_cast<void*>(gameBase+0x65cbf4)&&(equippedItem=glockEquippedItem())!=0){
            const auto item=modelItemWeapons.find(uint16_t((unsigned(context.modelId)<<8)|equippedItem));if(item!=modelItemWeapons.end())weaponRule=&item->second;else equippedItem=0;}
        if(!weaponRule){const auto hit=modelWeapons.find(uint16_t((unsigned(context.modelId)<<8)|context.weaponId));if(hit!=modelWeapons.end())weaponRule=&hit->second;}
    }
    if(weaponRule){
        if(!weaponRule->main.empty()){weapon=getModel(weaponRule->main);if(!weapon)return false;}
        if(!weaponRule->aux22.empty()&&context.bones.size()>attachment&&context.bones[attachment].visible){weaponAux=getModel(weaponRule->aux22);if(!weaponAux)return false;}
        char note[160];sprintf_s(note,"weapon:%02x:%02x:%02x",context.modelId,context.weaponId,equippedItem);
        if(modelObserved.insert(note).second)log("MODEL_WEAPON model=%02x weapon=%02x item=%02x main=%s aux22=%s hide22=%u parts=%u",context.modelId,context.weaponId,equippedItem,weaponRule->main.empty()?"-":weaponRule->main.c_str(),weaponRule->aux22.empty()?"-":weaponRule->aux22.c_str(),unsigned(weaponRule->hide22),context.partCount);
    }
    else if(jill&&!modelParity&&context.weaponId&&context.weaponId!=0x10){
        std::string weaponName=context.weaponId==1?"knife-native":(context.weaponId==2||context.weaponId==3)?"m92f":(context.weaponId==0x0e||context.weaponId==0x0f)?"m4a1":"";
        if(weaponName.empty()){const unsigned safeIds[]={4,5,6,7,8,9,0x0a,0x0b,0x0d,0x11,0x12,0x13};if(std::find(std::begin(safeIds),std::end(safeIds),context.weaponId)==std::end(safeIds))return false;char nativeName[32];sprintf_s(nativeName,"native-weapon-%02X",context.weaponId);weaponName=nativeName;}
        weapon=getModel(weaponName);if(!weapon)return false;
    }
    // Player characters of actors.txt (Carlos): weapon-only meshes of their own PLW files, hand-local.
    else if(rule&&rule->player&&!rule->weapons.empty()&&context.weaponId){
        char weaponName[64];sprintf_s(weaponName,"%s%02X",rule->weapons.c_str(),context.weaponId);
        weapon=getModel(weaponName);if(!weapon)return false;
    }
    std::shared_ptr<ModelAsset> heldWeapon;
    if(weapon15Shown||weaponInHand4){heldWeapon=getModel(rule->weapon15);if(!heldWeapon)return false;}
    // fix 2026-10-24: weapons.txt muzzle/support rows of the HD weapon in hand 4 (left hand to the foregrip before skinning)
    const WeaponFit* fit=nullptr;
    // fix 2026-10-25b: a part-22-only gun (M37, main '-') carries its muzzle row on the aux22 asset
    if(const ModelAsset* held=heldWeapon?heldWeapon.get():weapon&&context.bones[4].visible?weapon.get():!weapon&&weaponAux?weaponAux.get():nullptr){const auto hit=modelWeaponFits.find(held->id);if(hit!=modelWeaponFits.end())fit=&hit->second;}
    if(!tram&&fit&&fit->support){
        const float f=re3grip::ReachForegrip(bones,{fit->foregrip[0],fit->foregrip[1],fit->foregrip[2]},{fit->palm[0],fit->palm[1],fit->palm[2]});
        if(f>0.99f&&modelObserved.insert("support:"+name).second)log("MODEL_SUPPORT_HAND %s model=%02x weapon=%02x",name.c_str(),context.modelId,context.weaponId);
    }
    // Resolve once for the body and all its attachments. Use Jill's final
    // costume, never the saved slot or an NPC wearing a similar mesh.
    const int poseSlot=body->jillBody && (tram||(context.isPlayer && context.modelId<=1)) &&
        !modelParity && !headGone && re3exe::gRunning==re3exe::Exe::Main ? jillBodySlot(body->id) : -1;
    const auto* shownObject=weapon?weapon.get():weaponAux.get();
    jillpose::Display display{};
    if(shownObject && (poseSlot==0 || (poseSlot>0 && body->pl05Palm))){
        display=jillpose::Placement(poseSlot,shownObject->id);
        if(!tram && re3bridge::detail::Read<uint8_t>(context.actor,4)==1){
            const bool aiming=re3bridge::detail::Read<uint8_t>(context.actor,5)==5;
            jillpose::Apply(bones,poseSlot,shownObject->id,display,aiming,body->id=="jill-standard-alt");
        }
        if(modelObserved.size()<4000 && modelObserved.insert("jill-fit:"+body->id+":"+shownObject->id).second)
            log("MODEL_JILL_FIT %s %s local=%.2f,%.2f,%.2f size=%.3f",body->id.c_str(),shownObject->id.c_str(),
                display.shift.x,display.shift.y,display.shift.z,display.size);
    }
    std::vector<re3model::SkinnedVertex> bodySkinned;const bool wearsOverlay=rule&&!rule->overlay.empty()&&storyOutfit<=0;
    // v12 enemies: the native damage red of hit parts (render attribute 4, colour at part+0x78) and the wounds of the
    // player's shots
    bool woundsWanted=false;
    if(rule&&!rule->player&&!modelParity){
        uint32_t damaged=0,colour[32]{};
        for(unsigned i=0;i<boneCount&&i<32;++i)if(context.bones[i].renderAttributes&4){damaged|=1u<<i;colour[i]=re3bridge::detail::Read<uint32_t>(context.bones[i].nativePart,0x78)&0xffffffu;}
        // Wounds share one room budget (cleared in beginModelBuild) and track the model (actorState). A
        // part losing its native red only recolours it, and dead or downed enemies keep their wounds.
        if(damaged!=actor.damagedParts||(damaged&&actor.damageTint.size()!=body->mesh.vertices.size())){
            actor.damagedParts=damaged;re3wound::damageTint(body->mesh,colour,damaged,actor.damageTint);re3wound::damageBoneTint(colour,damaged,actor.damageBone);std::copy(colour,colour+32,actor.damageColour);
            char note[96];sprintf_s(note,"damage-red:%s:%x",name.c_str(),damaged);
            if(damaged&&modelObserved.size()<4000&&modelObserved.insert(note).second){unsigned first=0;while(!((damaged>>first)&1u))++first;
                log("MODEL_DAMAGE_RED %s model=%02x parts=%x colour=%06x",name.c_str(),context.modelId,damaged,colour[first]);}
        }
        if(!actor.damageTint.empty()){projection.vertexTint=&actor.damageTint;projection.boneTint=actor.damageBone;}
        woundsWanted=!actor.wounds.empty()||std::any_of(re3wound::pendingHits.begin(),re3wound::pendingHits.end(),[&](const re3wound::PendingHit& h){return h.actor==context.actor;});
    }
    // GPU path: the CPU skin of the body only for an overlay's anchors and in the frame of a hit (the wound's ray cast)
    const bool hitPending=woundsWanted&&std::any_of(re3wound::pendingHits.begin(),re3wound::pendingHits.end(),[&](const re3wound::PendingHit& h){return h.actor==context.actor;});
    // a wounded body that the GPU decals cannot follow (second skin of NPC Carlos, affine EM5F): decals placed on the CPU
    const bool cpuWounds=!actor.wounds.empty()&&(body->poseWeights.valid||body->affineDualQuaternion);
    gpuBodySkinWanted=wearsOverlay||hitPending||cpuWounds;gpuLastBody.reset();
    // Jill's harness rides 1013 of her 57811 vertices: the frame of no hit skins just those on the CPU
    std::shared_ptr<ModelAsset> worn=wearsOverlay&&!hitPending&&!cpuWounds?getModel(rule->overlay):nullptr;
    gpuBodySkinOnly=worn&&body->affineDualQuaternion&&gpuPathOn()&&!worn->wrapAnchors.empty()&&
        jillOverlayFits(name,rule->overlay,body->mesh.vertices.size(),worn->wrapBodyVertices)?&worn->wrapAnchors:nullptr;
    if(gpuBodySkinOnly)bodySkinned.swap(gpuOverlayBody);
    // kit: the body draws only while one of its materials is left (all three regions replaced: the parts alone make it HD)
    const bool bodyShown=!kit.any||std::find(hiddenMaterials.begin(),hiddenMaterials.end(),uint8_t(0))!=hiddenMaterials.end();
    // A separate skin pose keeps the attachment, its animation and effects
    // in their original shared frame. Never rotate the native hand matrix.
    std::vector<re3model::Matrix3x4> wristPose;
    if(poseSlot>=0 && (poseSlot==0 || body->pl05Palm) && shownObject &&
       shownObject->id=="m37" && bones.size()==15){
        wristPose=bones;
        westernpose::PoseWrist(wristPose[4],poseSlot);
    }
    const auto& skinPose=wristPose.empty()?bones:wristPose;
    bool bodyReady=!noBody&&(!bodyShown||appendModelJobs(body,skinPose,projection,plan,actorTextures.empty()?nullptr:&actorTextures,(wearsOverlay||woundsWanted)?&bodySkinned:nullptr));
    const bool tailOnly=!bodyReady&&canShowTail;
    const auto bodyDraw=bodyShown?gpuLastBody:std::shared_ptr<re3gpu::Draw>();gpuBodySkinWanted=false;
    const bool keptOverlayBody=gpuBodySkinOnly!=nullptr;gpuBodySkinOnly=nullptr;
    struct OverlayBodyBack{std::vector<re3model::SkinnedVertex>& a;bool on;~OverlayBodyBack(){if(on)a.swap(gpuOverlayBody);}} overlayBodyBack{bodySkinned,keptOverlayBody};
    // kit parts: the body's bones, light, tint and depth; their materials by tag (kitPartMaterials), the triangles of the bones
    // outside keep hidden as on the body (gone and split parts, or everything but a piece), the damage red per part vertex
    // for the CPU path (the GPU path tints the bones). A part with nothing to draw this frame (wholly behind the near plane, all
    // its kept triangles clipped: QA 2026-11-02 R10D, the actor went native for a frame) is left out; the actor stays HD.
    std::vector<uint8_t> kitMaterials[3],kitTriangles[3];
    auto kitProjection=[&](unsigned r,uint32_t keep,bool headOn)->re3model::Projection{
        auto& part=*kit.part[r];auto p=projection;
        kitPartMaterials(part,r,!headOn,kitMaterials[r]);p.hiddenMaterials=&kitMaterials[r];p.sortWithinBucketByMaterial=true;
        if(keep!=~0u){kitTriangles[r].resize(part.triangleBone.size());for(size_t t=0;t<kitTriangles[r].size();++t){const unsigned b=part.triangleBone[t];kitTriangles[r][t]=uint8_t(b>=32||!((keep>>b)&1u));}
            p.hiddenTriangles=&kitTriangles[r];p.keepBones=keep;}
        else{p.hiddenTriangles=nullptr;p.keepBones=~0u;}
        if(projection.vertexTint){auto& tint=actor.kitTint[r];
            if(actor.kitTintAsset[r]!=&part||actor.kitTintParts[r]!=actor.damagedParts||tint.size()!=part.mesh.vertices.size()){re3wound::damageTint(part.mesh,actor.damageColour,actor.damagedParts,tint);actor.kitTintAsset[r]=&part;actor.kitTintParts[r]=actor.damagedParts;}
            p.vertexTint=tint.empty()?nullptr:&tint;}
        return p;};
    const uint32_t kitKeep=(partGone|split)?~(partGone|split):~0u;
    // 03.11b wounds on kit parts: a wounded or just hit actor keeps each drawn part's skinned vertices (CPU path: every frame,
    // its decals ride them; GPU path: only in the frame of a hit, for the ray) and its GPU draw (the decals take its palette)
    std::vector<re3model::SkinnedVertex> kitSkinned[3];std::shared_ptr<re3gpu::Draw> kitDraw[3];bool kitDrawn[3]{};
    for(unsigned r=0;r<3&&bodyReady&&kit.any;++r){if(!kit.part[r]||(r==ModelAsset::Head&&headGone)||!(kit.bones[r]&kitKeep))continue;
        if(woundsWanted){gpuBodySkinWanted=hitPending;gpuLastBody.reset();}
        const bool drawnPart=appendModelJobs(kit.part[r],bones,kitProjection(r,kitKeep,!headGone),plan,nullptr,woundsWanted?&kitSkinned[r]:nullptr);
        if(woundsWanted){gpuBodySkinWanted=false;kitDraw[r]=gpuLastBody;gpuLastBody.reset();}
        kitDrawn[r]=drawnPart;
        if(!drawnPart&&modelObserved.insert("kit-empty:"+kit.part[r]->id).second)
            log("MODEL_KIT_PART_EMPTY %s part=%s (nothing to draw this frame, left out)",name.c_str(),kit.part[r]->id.c_str());}
    // QA wound-test (03.11b, debug_warp command): the kit actor of this build whose part of that region is nearest to the camera eye;
    // beginModelBuild queues one hit from the eye at the part's centre (its bind-pose centroid on its dominant bone)
    if(modelWoundTestRegion>=0&&modelWoundTestRegion<3&&kit.any&&kitDrawn[modelWoundTestRegion]&&kit.part[modelWoundTestRegion]){
        const unsigned r=unsigned(modelWoundTestRegion);const auto& part=*kit.part[r];re3model::Matrix3x4 view;
        if(re3model::InverseAffine(projection.camera,view)&&!part.mesh.vertices.empty()){
            unsigned count[32]{};for(const auto b:part.triangleBone)if(b<32)++count[b];unsigned bone=0;for(unsigned b=1;b<32;++b)if(count[b]>count[bone])bone=b;
            if(bone<bones.size()&&bone<part.mesh.inverseBind.size()){
                re3model::Vec3 centroid{};for(const auto& v:part.mesh.vertices)centroid=centroid+v.position;centroid=centroid*(1.f/float(part.mesh.vertices.size()));
                const re3model::Vec3 eye{view.m[3],view.m[7],view.m[11]},target=re3model::TransformPoint(re3model::Multiply(bones[bone],part.mesh.inverseBind[bone]),centroid);
                const re3model::Vec3 d=target-eye;const float distance=std::sqrt(re3model::Dot(d,d));
                if(distance>1&&(woundTestBest.serial!=context.serial||distance<woundTestBest.distance)){woundTestBest={context.actor,distance,eye,target,context.serial,r};}}}}
    // falling pieces (R402 head from parts_down, limbs blown off): the piece's own native matrices, the rest of the mesh rigid
    // with its root, only the piece's triangles (a head of a pack with regions: the Head material); a failing piece skips itself
    auto capProjection=projection;capProjection.hiddenMaterials=nullptr;capProjection.hiddenTriangles=nullptr;capProjection.keepBones=~0u;capProjection.vertexTint=nullptr;capProjection.boneTint=nullptr;capProjection.sortWithinBucketByMaterial=false;
    if(bodyReady&&rule&&reattach){if(bodyShown)if(auto caps=limbCaps(*body,reattach,kitBodySkip))appendModelJobs(caps,bones,capProjection,plan);
        // kit parts close their own cuts (stump.png of the part, else the body's)
        for(unsigned r=0;r<3;++r)if(kit.part[r]&&!(r==ModelAsset::Head&&headGone))if(auto caps=limbCaps(*kit.part[r],reattach,0,body.get()))appendModelJobs(caps,bones,capProjection,plan);}
    for(unsigned k=0;k<pieces&&(bodyReady||canShowTail);++k){
        if(!bodyReady&&!(pieceBones[k]&visibleTail))continue;
        const unsigned r=pieceRoot[k];const bool region=headGone&&int(r)==head;
        const auto raw=re3model::FromNativeMatrix(context.bones[r].world),rigid=re3model::Multiply(raw,body->mesh.inverseBind[r]);
        std::vector<re3model::Matrix3x4> pose(boneCount,raw);
        for(unsigned b=0;b<boneCount;++b){re3model::Matrix3x4 bind;
            if((pieceBones[k]>>b)&1u)pose[b]=re3model::FromNativeMatrix(context.bones[b].world);else if(re3model::InverseAffine(body->mesh.inverseBind[b],bind))pose[b]=re3model::Multiply(rigid,bind);}
        auto pieceProjection=projection;std::vector<uint8_t> pieceMaterials,pieceTriangles;
        if(region){pieceMaterials.resize(body->materialRegion.size());for(size_t m=0;m<pieceMaterials.size();++m)pieceMaterials[m]=body->materialRegion[m]!=ModelAsset::Head;pieceProjection.hiddenMaterials=&pieceMaterials;pieceProjection.hiddenTriangles=nullptr;pieceProjection.keepBones=~0u;}
        else{pieceTriangles.resize(body->triangleBone.size());for(size_t t=0;t<pieceTriangles.size();++t){const unsigned b=body->triangleBone[t];pieceTriangles[t]=uint8_t(!((pieceBones[k]>>b)&1u)||((partGone>>b)&1u));}pieceProjection.hiddenTriangles=&pieceTriangles;pieceProjection.keepBones=pieceBones[k]&~partGone;}
        // kit: a replaced head falls as the head part; the other parts' triangles of the piece ride it as the body's do
        const bool bodyPiece=region?!kit.part[ModelAsset::Head]:bodyShown;bool drawn=false;
        if(bodyPiece){const auto before=plan.jobs.size();
            drawn=appendModelJobs(body,pose,pieceProjection,plan,actorTextures.empty()?nullptr:&actorTextures);
            if(!bodyReady&&canShowTail&&drawn&&plan.jobs.size()>before){
                bodyReady=true;
                if(modelObserved.insert("cemetery-tail").second)log("MODEL_CEMETERY_TAIL model=%02x front=%s visible=%x",context.modelId,noBody?"hidden":"clipped",visibleTail);
            }
            if(drawn&&!region)if(auto caps=limbCaps(*body,pieceBones[k],kitBodySkip))appendModelJobs(caps,pose,capProjection,plan);}
        for(unsigned kr=0;kr<3&&kit.any;++kr){if(!kit.part[kr])continue;
            if(region){if(kr==ModelAsset::Head)drawn|=appendModelJobs(kit.part[kr],pose,kitProjection(kr,~0u,true),plan);continue;}
            const uint32_t keep=pieceBones[k]&~partGone;if((kr==ModelAsset::Head&&headGone)||!(kit.bones[kr]&keep))continue;
            if(appendModelJobs(kit.part[kr],pose,kitProjection(kr,keep,!headGone),plan)){drawn=true;if(auto caps=limbCaps(*kit.part[kr],pieceBones[k],0,body.get()))appendModelJobs(caps,pose,capProjection,plan);}}
        const float dx=raw.m[3]-bones[r].m[3],dy=raw.m[7]-bones[r].m[7],dz=raw.m[11]-bones[r].m[11],drift=std::sqrt(dx*dx+dy*dy+dz*dz);
        char note[96];sprintf_s(note,"piece:%p:%u:%u",context.actor,r,unsigned(drift>300));
        if(modelObserved.size()<4000&&modelObserved.insert(note).second)log("MODEL_PART_PIECE %s model=%02x actor=%p part=%u parent=%d bones=%x flags=%x drift=%.0f region=%u drawn=%u",name.c_str(),context.modelId,context.actor,r,pieceParent[k],pieceBones[k],context.bones[r].flags,drift,unsigned(region),unsigned(drawn));
    }
    projection.vertexTint=nullptr;projection.boneTint=nullptr; // the body's own vertex order only
    if(partMaterials){projection.hiddenMaterials=nullptr;projection.sortWithinBucketByMaterial=false;} // the body's own materials only
    projection.hiddenTriangles=nullptr;projection.keepBones=~0u;
    if(jill||(context.isPlayer&&body->jillBody)){const auto tag=recordModelPoseSequence(context,bodyReady?modelLastSkinMode:"native-fallback",bodyReady&&body->affineDualQuaternion?&modelLastShoulderFactors:nullptr,bones);if(!tag.empty()&&!plan.jobs.empty())reinterpret_cast<ModelJob*>(plan.jobs.front().token)->captureTag=tag;}
    if(!bodyReady)return false;
    if(wearsOverlay)appendOverlay(name,rule->overlay,bodySkinned,projection,plan);
    if(woundsWanted&&!tailOnly){const auto* hiddenBody=zones||partMaterials?&hiddenMaterials:nullptr;static const std::string bodyMesh;
        woundHue=context.isPlayer?re3wound::HueRed:re3wound::bloodHueOf(context.modelId);   // release 1.50: green blood of the creatures
        struct HueReset{~HueReset(){woundHue=re3wound::HueRed;}}hueReset;
        if(!kit.any){
            // no kit part this frame: the 2 Nov path (wounds a kit part got earlier in the visit are not the body's: left out)
            if(!bodySkinned.empty())takeShots(context,actor,*body,bodySkinned,hiddenBody,name);
            const auto visibleWounds=roomWoundWindow(actor);
            if(bodyDraw&&bodyDraw->skin==re3gpu::Skin::Linear)appendWoundsGpu(visibleWounds,*body,bodyDraw,hiddenBody,projection,plan,&body->vertexBone,partGone|split,&bodyMesh);
            else appendWounds(visibleWounds,bodySkinned,hiddenBody,projection,plan,body->id,&body->vertexBone,partGone|split,&bodyMesh);
        }else{
            // 03.11b: the shot goes into the body's shown regions and every part drawn now; each mesh draws its own wounds with
            // its own vertices, materials (kitPartMaterials: a headless upper shows its stump, never the head's) and gone bones
            std::vector<uint8_t> woundHidden[3];std::vector<KitShotTarget> targets;
            if(bodyShown&&bodySkinned.size()==body->mesh.vertices.size())targets.push_back({body.get(),&bodySkinned,hiddenBody,std::string()});
            for(unsigned r=0;r<3;++r)if(kitDrawn[r]){kitPartMaterials(*kit.part[r],r,headGone,woundHidden[r]);
                if(kitSkinned[r].size()==kit.part[r]->mesh.vertices.size())targets.push_back({kit.part[r].get(),&kitSkinned[r],&woundHidden[r],kit.part[r]->id});}
            if(!targets.empty()&&hitPending)takeShotsKit(context,actor,targets,name);
            const auto visibleWounds=roomWoundWindow(actor);
            if(bodyShown){
                if(bodyDraw&&bodyDraw->skin==re3gpu::Skin::Linear)appendWoundsGpu(visibleWounds,*body,bodyDraw,hiddenBody,projection,plan,&body->vertexBone,partGone|split,&bodyMesh);
                else appendWounds(visibleWounds,bodySkinned,hiddenBody,projection,plan,body->id,&body->vertexBone,partGone|split,&bodyMesh);}
            for(unsigned r=0;r<3;++r){if(!kitDrawn[r])continue;const auto& part=*kit.part[r];
                if(kitDraw[r]&&kitDraw[r]->skin==re3gpu::Skin::Linear)appendWoundsGpu(visibleWounds,part,kitDraw[r],&woundHidden[r],projection,plan,&part.vertexBone,partGone|split,&part.id);
                else if(kitSkinned[r].size()==part.mesh.vertices.size())appendWounds(visibleWounds,kitSkinned[r],&woundHidden[r],projection,plan,part.id,&part.vertexBone,partGone|split,&part.id);}
        }}
    if(weapon&&context.bones[4].visible){
        std::vector<re3model::Matrix3x4> hand{display.Parent(bones[4])};
        if(!appendModelJobs(weapon,hand,projection,plan)&&!tram)return false;
    }
    if(weaponAux){
        // part 22 keeps its own native motion (barrel spin, M37 lever spin) relative to the native hand; carried over
        // to the smoothed HD hand so the piece stays on the weapon
        const auto raw4=re3model::FromNativeMatrix(context.bones[4].world),raw22=re3model::FromNativeMatrix(context.bones[attachment].world);
        re3model::Matrix3x4 handInverse;if(!re3model::InverseAffine(raw4,handInverse))return false;
        auto local22=re3model::Multiply(handInverse,raw22);
        const auto move=modelWeaponFits.find(weaponAux->id);   // fix 2026-10-24: follows its moved weapon (hand frame)
        if(move!=modelWeaponFits.end()&&move->second.move22){local22.m[3]+=move->second.hand22[0];local22.m[7]+=move->second.hand22[1];local22.m[11]+=move->second.hand22[2];}
        // The M37 is entirely in the moving part. For the two other
        // multipart props this is the very same parent as the main mesh.
        std::vector<re3model::Matrix3x4> part22{re3model::Multiply(display.Parent(bones[4]),local22)};
        if(!appendModelJobs(weaponAux,part22,projection,plan)&&!tram)return false;
    }
    if(weaponRule&&(weaponAux||weaponRule->hide22||!weaponRule->aux22.empty())&&context.bones.size()>attachment)plan.suppressParts[attachment]=1;
    if(tram&&modelObserved.insert("tram:"+name+":"+std::to_string(context.weaponId)).second)
        log("MODEL_TRAM_DISPLAY %s model=%02x part15=%u",name.c_str(),context.modelId,unsigned(plan.suppressParts[15]));
    // rigid HD meshes for enemy parts past the skeleton (Nemesis rocket launcher): the part's own native matrix
    // Render 0x20 is the native shatter state (4358F0 -> 4326C0/432AC0/436F70): the engine stops updating the part's
    // matrix and draws its polygons flying apart until the counter at +0x7C passes 28 and clears the part (EM35 launcher
    // shot by Carlos in R30D). The HD mesh would hang intact on the frozen matrix (round 3), so the part stays native.
    if(rule&&!rule->player)for(const auto& [part,asset]:rule->extraParts){
        if(part>=context.bones.size()||!context.bones[part].visible)continue;
        if(part<boneCount&&(context.bones[part].flags&0xa)!=0xa)continue; // a skeleton part's piece only while it falls
        if(context.bones[part].renderAttributes&0x20){
            if(modelObserved.insert("extra-shatter:"+name+":"+std::to_string(part)).second)log("MODEL_EXTRA_PART_SHATTER %s part=%u native shatter kept",name.c_str(),part);
            continue;
        }
        auto extra=getModel(asset);if(!extra)return false;
        if(!extra->followStations.empty()){
            // a worm wholly clipped this frame keeps its native part instead of turning the whole actor native
            if(!appendModelJobs(extra,followNativePart(*extra,context.bones[part],part),projection,plan))continue;
        }else{
        std::vector<re3model::Matrix3x4> local{re3model::FromNativeMatrix(context.bones[part].world)};
        if(!appendModelJobs(extra,local,projection,plan))return false;
        }
        plan.suppressParts[part]=1;
        if(modelObserved.insert("extra:"+name+":"+std::to_string(part)).second)log("MODEL_EXTRA_PART %s part=%u asset=%s",name.c_str(),part,asset.c_str());
    }
    if(heldWeapon){
        // Part 15 hangs on the wrist of hand 4; follow the (smoothed) HD hand unless the engine moved it apart.
        // Swapped into part 4, the weapon simply rides hand 4.
        bool same=true;
        if(!weaponInHand4){
            const auto raw15=re3model::FromNativeMatrix(context.bones[15].world),raw4=re3model::FromNativeMatrix(context.bones[4].world);
            for(unsigned k=0;k<12;++k)same=same&&std::abs(raw15.m[k]-raw4.m[k])<=((k%4==3)?2.f:0.002f);
            if(!same){std::vector<re3model::Matrix3x4> hand{raw15};if(!appendModelJobs(heldWeapon,hand,projection,plan))return false;}
        }
        if(same){std::vector<re3model::Matrix3x4> hand{bones[4]};if(!appendModelJobs(heldWeapon,hand,projection,plan))return false;}
        plan.suppressParts[15]=1;
        if(modelObserved.insert("held-weapon:"+rule->weapon15+(weaponInHand4?":part4":":part15")).second)log("MODEL_HELD_WEAPON %s %s via=%s",rule->asset.c_str(),rule->weapon15.c_str(),weaponInHand4?"part4-swap":"part15");
    }
    for(unsigned i=0;i<boneCount;i++)plan.suppressParts[i]=1;
    for(unsigned i=0;i<boneCount&&i<32;i++)if(((partShatter|cutShatter)>>i)&1u)plan.suppressParts[i]=0; // its flying polygons stay native
    if(torso15Shown){plan.suppressParts[15]=1;if(modelObserved.insert("torso15:"+name).second)log("MODEL_TORSO15 %s model=%02x upper=var-%s part0visible=%u",name.c_str(),context.modelId,rule->torso15.c_str(),unsigned(context.bones[0].visible));}
    // Diagnostic original-mesh parity retains the native weapon+hand command.
    // Production HD body includes its hands and uses a separate gun-only mesh.
    if(jill&&modelParity&&context.weaponId)plan.suppressParts[4]=0;
    if(context.isPlayer&&context.modelId<=1){
        static std::string previous;
        if(previous!=name){previous=name;log("JILL_HD_BODY asset=%s native=%u hd=%u model=%02x",name.c_str(),context.playerCostume,hdJillCostume(context),context.modelId);}
    }
    if(modelObserved.insert("actor:"+name).second)log("MODEL_ACTOR %s model=%02x weapon=%02x costume=%u parts=%u actor=%p",name.c_str(),context.modelId,context.weaponId,context.playerCostume,context.partCount,context.actor);
    if(!tram&&fit&&fit->muzzle){if(muzzleHands.size()>64)muzzleHands.clear();auto& m=muzzleHands[static_cast<const uint8_t*>(context.bones[4].nativePart)+0x40];std::copy(fit->shift,fit->shift+3,m.shift);std::copy(fit->port,fit->port+3,m.port);m.serial=context.serial;
        m.display=display;m.dropped=dropped;if(dropped){std::copy(dropRot,dropRot+9,m.drop);m.pivot[0]=dropPivot.x;m.pivot[1]=dropPivot.y;m.pivot[2]=dropPivot.z;m.hand=re3model::FromNativeMatrix(context.bones[4].world);}}
    modelPreparedActorMask|=(jill||(context.isPlayer&&body->jillBody))?1u:dario?2u:4u;++modelPreparedActors;
    lightScope.commit=true;
    return true;
}
static bool beginModelBuild(void*,uint32_t serial){
    fpsprobe::Mark('B',serial,re3bridge::RenderSerial(),_ReturnAddress());
    static double lastBuildTime=0;static bool previousMode=false;
    static unsigned dualSamples=0,soloSamples=0;static double dualTime=0,soloTime=0,dualMax=0,soloMax=0;
    const double entryTime=modelClockMs(),delta=entryTime-lastBuildTime;
    static uint32_t previousCamera=~0u;static unsigned steadyWarm=0,steadySamples=0;static double steadyTime=0,steadyMax=0;
    const uint32_t cameraKey=(*(uint16_t*)(gameBase+0x661fa6)<<16)|(*(uint16_t*)(gameBase+0x661fa8)<<8)|*(uint16_t*)(gameBase+0x661faa);
    if(lastBuildTime&&previousMode&&modelPreparedActorMask==3&&modelRenderedActorMask==3&&cameraKey==previousCamera&&delta>0&&delta<1000){
        if(++steadyWarm>10){++steadySamples;steadyTime+=delta;steadyMax=(std::max)(steadyMax,delta);if(steadySamples==120){log("MODEL_STEADY_DUAL_RATE camera=%06x actors=2 mode=remastered samples=120 warmup_frames=10 elapsed_ms=%.3f fps=%.3f max_frame_ms=%.3f",cameraKey,steadyTime,120000.0/steadyTime,steadyMax);steadySamples=0;steadyTime=steadyMax=0;}}
    }else{steadyWarm=steadySamples=0;steadyTime=steadyMax=0;}
    previousCamera=cameraKey;modelRenderedActorMask=0;
    fps60BuildCamera[serial&63][0]=serial;fps60BuildCamera[serial&63][1]=cameraKey;
    // v12: wounds and damage red belong to the enemies of one room visit; queued hits wait 30 frames for their actor
    woundSubmitted=0;
    static uint32_t woundRoom=~0u;
    if((cameraKey>>8)!=woundRoom){
        ruleMemos.clear();
        size_t cleared=0;for(auto& entry:actorRuntime){cleared+=entry.second.wounds.size();entry.second.wounds.clear();entry.second.damageTint.clear();entry.second.damagedParts=0;}
        if(cleared)log("MODEL_WOUND_CLEAR room=%04x wounds=%zu",unsigned(cameraKey>>8),cleared);
        woundOrder=0;woundRoom=cameraKey>>8;re3wound::pendingHits.clear();corpseDiagnosed=corpseAliveLogged=corpseTests=corpseHitsLogged=0;
    }
    re3wound::pendingHits.erase(std::remove_if(re3wound::pendingHits.begin(),re3wound::pendingHits.end(),[&](const re3wound::PendingHit& h){return serial-h.serial>30;}),re3wound::pendingHits.end());
    // QA wound-test (03.11b): the nearest candidate of the last build gets one queued hit from the eye toward its part, as if
    // the player had hit it (weapon 02 = handgun: one of the three bullet decals); picked up at its next preparation
    if(modelWoundTestRegion>=0&&woundTestBest.actor&&woundTestBest.region==unsigned(modelWoundTestRegion)){
        const auto d=woundTestBest.target-woundTestBest.eye;const float length=std::sqrt(re3model::Dot(d,d));
        re3wound::PendingHit hit;hit.actor=woundTestBest.actor;hit.weapon=2;hit.serial=serial;hit.hand=re3model::Matrix3x4{};
        hit.hand.m[3]=woundTestBest.eye.x;hit.hand.m[7]=woundTestBest.eye.y;hit.hand.m[11]=woundTestBest.eye.z;
        hit.hand.m[1]=d.x/length;hit.hand.m[5]=d.y/length;hit.hand.m[9]=d.z/length;   // only the origin and the Y column (barrel) are read
        if(re3wound::pendingHits.size()<32)re3wound::pendingHits.push_back(hit);
        log("MODEL_WOUND_TEST region=%s actor=%p distance=%.0f target=%.0f,%.0f,%.0f (one queued hit from the camera eye)",kitRegionName[woundTestBest.region],woundTestBest.actor,woundTestBest.distance,woundTestBest.target.x,woundTestBest.target.y,woundTestBest.target.z);
        modelWoundTestRegion=-1;woundTestBest=WoundTestCandidate{};}
    // kit anti-repeat (round models-2026-11-03): a new room visit forgets the picks; the MODEL_KIT_ROOM summary
    if(!modelKit.empty())kitRoomTick(cameraKey>>8,serial);
    // AlphaBlend slices of the CPU path left over from the last OT (EndScene not seen): dropped, never drawn a frame late
    cpuBlendDropStale();
    // kit (round models-2026-11-02): 90 builds (3 s) after a room change the kit part packs that no actor of this room drew are
    // released (a 2048 albedo is 16 MB + mips of video memory; MANAGED fallbacks and meshes are address space of the 2 GB
    // process); a part needed again later loads again lazily
    {static uint32_t kitRoom=~0u,kitRoomSerial=0;static bool kitSwept=true;
        if((cameraKey>>8)!=kitRoom){kitRoom=cameraKey>>8;kitRoomSerial=serial;kitSwept=modelKitAssets.empty();}
        if(!kitSwept&&serial-kitRoomSerial>=90){kitSwept=true;size_t n=0,bytes=0,texBytes=0;
            for(auto it=modelAssets.begin();it!=modelAssets.end();){const auto& a=*it->second;
                if(modelKitAssets.count(it->first)&&int32_t(a.lastUsed-kitRoomSerial)<0&&it->second.use_count()==1){++n;bytes+=a.bytes;texBytes+=a.textureBytes;
                    log("MODEL_KIT_EVICT %s room=%04x bytes=%zu texture_bytes=%zu (not drawn in this room)",it->first.c_str(),unsigned(kitRoom),a.bytes,a.textureBytes);it=modelAssets.erase(it);}
                else ++it;}
            if(n){size_t freeBytes=0,largest=0;addressSpace(freeBytes,largest);PROCESS_MEMORY_COUNTERS_EX pm{};pm.cb=sizeof pm;K32GetProcessMemoryInfo(GetCurrentProcess(),(PROCESS_MEMORY_COUNTERS*)&pm,sizeof pm);
                log("MODEL_KIT_EVICTED parts=%zu bytes=%zu texture_bytes=%zu; PROCESS_VA free_mb=%zu largest_mb=%zu private_mb=%zu",n,bytes,texBytes,freeBytes>>20,largest>>20,(size_t)pm.PrivateUsage>>20);}}}
    if(lastBuildTime&&previousMode&&delta>0&&delta<1000){
        if(modelPreparedActorMask==3){++dualSamples;dualTime+=delta;dualMax=(std::max)(dualMax,delta);if(dualSamples==300){log("MODEL_ACTOR_RATE actors=2 mode=remastered samples=%u elapsed_ms=%.3f fps=%.3f max_frame_ms=%.3f",dualSamples,dualTime,300000.0/dualTime,dualMax);dualSamples=0;dualTime=dualMax=0;}}
        else if(modelPreparedActorMask==1){++soloSamples;soloTime+=delta;soloMax=(std::max)(soloMax,delta);if(soloSamples==300){log("MODEL_ACTOR_RATE actors=1 mode=remastered samples=%u elapsed_ms=%.3f fps=%.3f max_frame_ms=%.3f",soloSamples,soloTime,300000.0/soloTime,soloMax);soloSamples=0;soloTime=soloMax=0;}}
        // frames with characters from actors.txt, grouped by the number of HD actors (6 = six or more)
        if(modelPreparedActorMask&4){
            static unsigned samples[7]{};static double time[7]{},longest[7]{},prepare[7]{},draw[7]{};static unsigned jobs[7]{};const unsigned n=(std::min)(modelPreparedActors,6u);
            ++samples[n];time[n]+=delta;longest[n]=(std::max)(longest[n],delta);prepare[n]+=modelFramePrepareMs;draw[n]+=modelFrameDrawMs;jobs[n]+=modelFrameJobs;
            if(samples[n]==300){log("MODEL_ACTOR_RATE characters actors=%u%s mode=remastered samples=300 elapsed_ms=%.3f fps=%.3f max_frame_ms=%.3f prepare_ms=%.3f draw_ms=%.3f slices=%.1f state=%s",n,n==6?"+":"",time[n],300000.0/time[n],longest[n],
                prepare[n]/300,draw[n]/300,jobs[n]/300.0,modelRenderer.lightStateRestore?"light":"full");samples[n]=0;time[n]=longest[n]=prepare[n]=draw[n]=0;jobs[n]=0;}
        }
    }
    lastBuildTime=entryTime;modelPreparedActorMask=0;modelPreparedActors=0;modelFramePrepareMs=modelFrameDrawMs=0;modelFrameJobs=0;modelFrameDeferred=0;
    // deferred frames whose jobs were never drawn: dropped from the queue (prepared alone if one is drawn after all)
    if(pendingFrames.size()>96){for(auto& pf:pendingFrames)pf->queued=false;pendingFrames.clear();}
    if(modelStateRestoreRequest>=0){modelRenderer.lightStateRestore=modelStateRestoreRequest!=0;modelStateRestoreRequest=-1;log("MODEL_STATE_RESTORE %s",modelRenderer.lightStateRestore?"light":"full");}
    if(modelGpuRequestCommand>=0){modelGpuEnabled=modelGpuRequestCommand!=0;modelGpuRequestCommand=-1;log("MODEL_GPU %s",modelGpuEnabled?"on":"off");}
    if(modelGpuPixelRequestCommand>=0){modelRenderer.gpuPixelLight=modelGpuPixelRequestCommand!=0;modelGpuPixelRequestCommand=-1;log("MODEL_GPU_LIGHT %s",modelRenderer.gpuPixelLight?"pixel":"vertex");}
    if(serial%300==0&&(cpuBlendDeferred||cpuBlendStale)){log("MODEL_BLEND_CPU builds=300 deferred_slices=%llu drawn=%llu stale=%llu (AlphaBlend runs of CPU slices drawn after the opaque stretch)",cpuBlendDeferred,cpuBlendDrawn,cpuBlendStale);cpuBlendDeferred=cpuBlendDrawn=cpuBlendStale=0;}
    if(serial%300==0&&gpuStats.flushes){const double n=300;log("MODEL_GPU_STATS builds=300 flushes=%.1f entries=%.1f draws=%.1f triangles=%.0f upload_kb=%.1f flush_ms=%.3f full_flushes=%.1f (per build; in-between frames add theirs)",gpuStats.flushes/n,gpuStats.entries/n,gpuStats.draws/n,gpuStats.triangles/n,gpuStats.bytes/n/1024,gpuStats.milliseconds/n,gpuStats.flushesFull/n);gpuStats=re3gpu::Stats{};}
    pollToggle();modelDraws=0;lightBeginBuild(serial);
    previousMode=desiredEnabled;if(serial%300==1)modelAutoCapture=GetPrivateProfileIntA("pilot","auto_capture",1,(root+"\\pilot.ini").c_str())!=0;
    diagnosticActorControl();
    if(modelReloadRequested){modelReloadRequested=false;modelAssets.clear();modelObserved.clear();modelFatal=false;modelKitChecked.clear();loadKit();log("MODEL_RELOAD next-build assets refreshed; queued GPU payloads retained");}
    if(!modelLoadRequest.empty()&&gameDevice){const bool ready=getModel(modelLoadRequest)!=nullptr;log("MODEL_LOAD_TEST %s ready=%u",modelLoadRequest.c_str(),ready);modelLoadRequest.clear();}
    if(gameDevice&&modelRenderer.resetDevice(gameDevice))modelRenderer.beginFrame(serial);
    if(serial%300==0&&modelRenderer.depthResets){log("MODEL_DEPTH_RESETS builds=300 resets=%llu (one per frame when every model of an OT shares its build epoch)",modelRenderer.depthResets);modelRenderer.depthResets=0;}
    if(serial%300==0){const auto stats=re3bridge::GetStats();log("MODEL_STATS build=%llu prepared=%llu copied=%llu drawn=%llu failed=%llu invalid=%llu capacity=%llu sourceRetired=%llu queueResets=%llu framesRetired=%llu nearCut=%llu emptyNearCut=%llu affineLbs=%llu frameBuilds=%llu zoneOrphans=%llu stalePayloads=%llu",stats.builds,stats.actorsPrepared,stats.packetsCopied,stats.jobsDrawn,stats.drawFailures,stats.invalidPackets,stats.capacityFallbacks,stats.sourceSlotsRetired,stats.queueResets,stats.framesRetired,stats.nativeNearCutJobs,stats.emptyAfterNativeNearCut,modelAffineFallbacks,stats.frameBuilds,stats.zoneSlotsOrphaned,stats.stalePayloads);
        // address space of the 2 GB process: large replacement images need free blocks (texture_strips.h)
        size_t freeBytes,largest,assetBytes=0,textureBytes=0;addressSpace(freeBytes,largest);for(const auto& a:modelAssets){assetBytes+=a.second->bytes;textureBytes+=a.second->textureBytes;}
        PROCESS_MEMORY_COUNTERS_EX pm{};pm.cb=sizeof pm;K32GetProcessMemoryInfo(GetCurrentProcess(),(PROCESS_MEMORY_COUNTERS*)&pm,sizeof pm);
        log("PROCESS_VA free_mb=%zu largest_mb=%zu private_mb=%zu model_assets_mb=%zu model_textures_mb=%zu strip_loads=%u staging_loads=%u",freeBytes>>20,largest>>20,(size_t)pm.PrivateUsage>>20,assetBytes>>20,textureBytes>>20,stripLoads,stagingLoads);}
    static double intervalStart=0;static unsigned intervalCount=0;const double now=modelClockMs();if(!intervalStart)intervalStart=now;else if(++intervalCount==300){log("MODEL_BUILD_RATE samples=300 elapsed_ms=%.3f fps=%.3f",now-intervalStart,300000.0/(now-intervalStart));intervalStart=now;intervalCount=0;}
    return desiredEnabled;
}
// Puzzle/close-up event programs draw room objects and effects in their own frame loop, without the gameplay build
// start: one build per native frame for them (uploads retire, F8 is polled), logged once per episode.
static void ensureFrameBuild(){
    static uint32_t lastFrameBuild=0;
    if(!re3bridge::EnsureFrameBuild())return;
    const auto serial=re3bridge::BuildSerial();
    if(serial-lastFrameBuild>1)log("MODEL_FRAME_BUILD build=%u scene=%s (room objects drawn by an event program loop; one build per native frame)",serial,currentScene.c_str());
    lastFrameBuild=serial;
}
// fps60: the in-between copy of a frame (its InterpData moved halfway), made once per pass; the frame itself when it has
// nothing to move toward or the copy fails.
static const re3model::GpuFrame* fps60Mid(const std::shared_ptr<re3model::GpuFrame>& real){
    if(!real->interp)return real.get();
    auto hit=fps60Mids.find(real.get());if(hit!=fps60Mids.end())return hit->second?hit->second.get():real.get();
    std::shared_ptr<re3model::GpuFrame> mid;const auto& data=*std::static_pointer_cast<re3fps60::InterpData>(real->interp);
    // not moved since the build before (standing, held still): the real frame is the in-between frame
    if(data.previous&&data.current&&data.previous->size()==data.current->size()&&!std::memcmp(data.previous->data(),data.current->data(),data.current->size()*sizeof(re3model::Vec3))){
        ++fps60PassKept;fps60Mids.emplace(real.get(),nullptr);return real.get();}
    {static unsigned logged=0;if(logged<12){++logged;log("FPS60_MID item_build=%u previous_build=%u vertices=%u",data.serial,data.previousSerial,real->vertexCount);}}
    if(data.previous){
        const double started=modelClockMs();std::vector<re3model::DrawVertex> moved=re3model::VertexRecycler::Get().Take(real->cpuVertices.size());
        const bool moved2=re3fps60::Reproject(data,real->cpuVertices,fps60PassWeight,moved);const double reprojected=modelClockMs();fps60PassReprojectMs+=reprojected-started;
        if(moved2){HRESULT hr;mid=modelRenderer.uploadLike(*real,std::move(moved),fps60PassEpoch,&hr);}
        fps60PassUploadMs+=modelClockMs()-reprojected;
        if(mid)++fps60PassMoved;else ++fps60PassFailed;
    }else ++fps60PassKept;
    fps60Mids.emplace(real.get(),mid);
    return mid?mid.get():real.get();
}
static bool drawModelJob(void*,void* renderer,uintptr_t token){
    if(auto lightJob=reinterpret_cast<ModelJob*>(token);lightJob&&lightJob->glow)return drawLightJob(*lightJob,renderer);   // lighting round 2026-11-10
    if(auto slimeJob=reinterpret_cast<ModelJob*>(token);slimeJob&&slimeJob->slime)return drawSlimeJob(*slimeJob,renderer);   // fx 2026-11-11e
    if(auto gpuJob=reinterpret_cast<ModelJob*>(token);gpuJob&&gpuJob->gpu){
        ModelCostTimer cost(fps60Pass?fps60PassDrawMs:modelFrameDrawMs);gpuInJob=true;if(!fps60Pass)++modelFrameJobs;const bool okay=drawGpuJob(*gpuJob,renderer);gpuInJob=false;
        if(okay&&!fps60Pass&&gpuJob->captureTag.compare(0,4,"SEQ-")==0){
            captureTag=gpuJob->captureTag;captureRequested=true;
        }
        return okay;}
    // round models-2026-11-03: a slice with AlphaBlend runs draws its other runs now and queues the blended ones (cpuBlendFlush);
    // the queue is held over our own draws (the slice, its EndScene) and goes down before the next native work
    struct CpuJobScope{CpuJobScope(){cpuJobActive=true;}~CpuJobScope(){cpuJobActive=false;cpuBlendHold=false;}};
    if(fps60Pass){
        auto job=reinterpret_cast<ModelJob*>(token);if(!job||!gameDevice)return false;
        if(job->name=="muzzle-flash-new")return true; // fx 2026-11-08 muzzle: a flash born in this build is not shown in the in-between frame before it
        CpuJobScope scope;
        cpuBlendHold=true;gpuFlushPending();cpuBlendHold=false;
        if(job->pending){const double resolving=modelClockMs();const bool any=resolvePendingJob(*job);fps60PassResolveMs+=modelClockMs()-resolving;if(!any)return true;}
        if(!job->geometry)return false;
        const auto* shown=fps60Mid(job->geometry);
        ModelCostTimer drawCost(fps60PassDrawMs);
        flushGame(renderer);auto dd=gogWrapper;if(!dd)return false;
        auto critical=reinterpret_cast<CRITICAL_SECTION*>(dd+0x181fb0);EnterCriticalSection(critical);((void(__cdecl*)())(dd+0x45b30))();LeaveCriticalSection(critical);
        bool ownScene=!*(uint32_t*)(dd+0x181fe4);if(ownScene&&FAILED(gameDevice->BeginScene()))return false;
        const bool deferBlend=re3model::ModelRenderer::sliceHasBlend(*shown,job->slice,job->options);
        cpuBlendHold=true;
        auto hr=modelRenderer.drawSlice(*shown,job->slice,job->options,deferBlend?1u:0u);
        if(deferBlend&&SUCCEEDED(hr)){std::shared_ptr<re3model::GpuFrame> keep=job->geometry;const auto mid=fps60Mids.find(job->geometry.get());if(mid!=fps60Mids.end()&&mid->second)keep=mid->second;
            cpuBlendPending.push_back({keep,job->slice,job->options,frame});++cpuBlendDeferred;}
        if(ownScene)gameDevice->EndScene();
        return SUCCEEDED(hr)||re3model::IsTransientDrawStatus(hr);
    }
    ModelCostTimer cost(modelFrameDrawMs);++modelFrameJobs;
    CpuJobScope scope;
    cpuBlendHold=true;gpuFlushPending();cpuBlendHold=false;
    auto job=reinterpret_cast<ModelJob*>(token);if(!job||!gameDevice)return false;
    if(job->pending&&!resolvePendingJob(*job))return true;   // deferred: empty bucket (or its frame failed, logged once)
    if(!job->geometry)return false;
    flushGame(renderer);auto dd=gogWrapper;if(!dd)return false;
    auto critical=reinterpret_cast<CRITICAL_SECTION*>(dd+0x181fb0);EnterCriticalSection(critical);((void(__cdecl*)())(dd+0x45b30))();LeaveCriticalSection(critical);
    bool ownScene=!*(uint32_t*)(dd+0x181fe4);if(ownScene&&FAILED(gameDevice->BeginScene()))return false;
    if(gpuTraceNow()){char text[128];sprintf_s(text,"cpu-slice %s slice=%zu",job->name.c_str(),size_t(job->slice));gpuTraceNote(text);}
    const bool deferBlend=re3model::ModelRenderer::sliceHasBlend(*job->geometry,job->slice,job->options);
    cpuBlendHold=true;
    auto hr=modelRenderer.drawSlice(*job->geometry,job->slice,job->options,deferBlend?1u:0u);
    if(deferBlend&&SUCCEEDED(hr)){cpuBlendPending.push_back({job->geometry,job->slice,job->options,frame});++cpuBlendDeferred;}
    if(ownScene)gameDevice->EndScene();
    cpuBlendHold=false;
    if(re3model::IsTransientDrawStatus(hr)){if(modelObserved.insert("transient-device").second)log("MODEL_DEVICE_WAIT hr=%08lx",hr);return true;}
    if(FAILED(hr)){log("MODEL_DRAW_FAILED %s hr=%08lx",job->name.c_str(),hr);modelFatal=true;return false;}
    modelDraws++;
    if(jillBodySlot(job->name)>=0)modelRenderedActorMask|=1;else if(job->name=="dario")modelRenderedActorMask|=2;
    if((modelAutoCapture||job->captureTag.compare(0,4,"SEQ-")==0)&&!job->captureTag.empty()&&GetPrivateProfileIntA("pilot","debug_warp",0,(root+"\\pilot.ini").c_str())){captureTag=job->captureTag;captureRequested=true;}
    if(modelObserved.insert("drawn:"+job->name).second)log("MODEL_DRAWN %s epoch=%llu slices=%zu",job->name.c_str(),job->geometry->epoch,job->geometry->slices.size());
    if(modelAutoCapture&&job->name.compare(0,7,"casing-")==0&&GetPrivateProfileIntA("pilot","debug_warp",0,(root+"\\pilot.ini").c_str())){static std::unordered_map<std::string,unsigned> samples;auto n=++samples[job->name];if(n==1||n==6||n==12){captureRequested=true;captureTag=job->name+"-"+std::to_string(n);}}
    if(job->name=="dario"&&job->slice==0&&GetPrivateProfileIntA("pilot","debug_warp",0,(root+"\\pilot.ini").c_str())){static unsigned samples=0;auto n=++samples;if(modelAutoCapture&&(n==10||n==60||n==120)){captureRequested=true;captureTag="DARIO-"+std::to_string(n);}if(n==10&&diagnosticFreezeDario){diagnosticFreezeDario=false;setDiagnosticPause(true);}}
    return true;
}
static size_t releaseModelDeviceResources(ULONG* deviceReferences){
    gpuDropDraws();lightMaskForget();   // fix 2026-11-11d: the mask textures it holds belong to the old device
    if(deviceReferences)*deviceReferences=modelRenderer.deviceReferences();
    const size_t assets=modelAssets.size();
    modelRenderer.releaseDeviceResources();modelAssets.clear();modelObserved.clear();modelFatal=false;
    return assets;
}
static void beforeModelDeviceReset(){gpuDropDraws();lightMaskForget();modelRenderer.beforeReset();}
static void afterModelDeviceReset(HRESULT result){modelRenderer.afterReset(result);if(SUCCEEDED(result)){modelFatal=false;modelObserved.erase("transient-device");}}
// v12 wounds: the enemy shot test 452DB0 (hand matrix, per-model weapon table, weapon) walks the enemy list (A5CDCC up
// to the end pointer at A5CE6C: the actor loop's own actor pointers past the player and partner) and writes a hit into
// the enemy it picks: life +0xCC lowered by the weapon damage, routine +4 = damage (low byte 2), weapon +0x12C. Its
// gun callers (player weapon routines, Carlos/NPC shots) are wrapped and the enemies compared before and after.
// (4553A0, wrapped in the first v12, is the test for shootable objects such as barrels: it never sees a zombie.)
using ShotTest=int(__cdecl*)(const re3bridge::Matrix32*,const void*,int);
static ShotTest originalShotTest=nullptr;
static unsigned shotTestsLogged=0;
// Fix round 2026-11-07 (user: "corpses should keep reacting to new hits"): the native test never picks a dead enemy
// (routine byte +4 = 07 or life <= 0), so a shot that hit no live enemy is tested against the bodies lying in the room:
// the barrel ray (hand origin + Y column, as the queued hits read it) against the box around the corpse's part origins
// (actor+8 parts at actor+0x108, stride 0xBC, world matrix +0x40 as the bridge reads it) grown by 260 units. The nearest corpse along the ray
// within 14 m gets a queued hit like a live enemy: its HD wound (ray against the drawn mesh) and the HD spray follow.
static uint64_t corpseHits=0;
// Fix 2026-11-11 (user: "as Carlos the hits on dead enemies do not work - checked on Nemesis only": the downed second form in
// the clock tower hall; no log of that session was left, so every gap found by reading is closed):
//  - Nemesis' tentacle is an actor of its own (EM37/3B, EM39) lying dead beside him with a box of ~3 m: the nearest box along
//    the ray took the shot and the wound went to the tentacle. Tentacles are no bodies any more;
//  - a body whose joints span more than 4 m was dropped as "not world positions": Nemesis lying down is 3.3 m already
//    (log 10.11: box=3274). No size limit now; a body wider than 4 m counts when the ray also passes within 0.7 m of one of
//    its joints (its box alone would take shots 2 m off);
//  - a body was "routine 07 or life <= 0" only: now also an enemy the native test 452DB0 itself passes over (its three
//    checks: actor+0 bit 0 clear, +0x12D set, +0x47 & 0xC0) - downed but not dead;
//  - helicopters (EM3E/3F, metal) are never bodies. The log budgets are per room (per session they were used up long before).
static void corpseShotRay(const re3model::Matrix3x4& h,int weapon){
    const re3model::Vec3 origin{h.m[3],h.m[7],h.m[11]};re3model::Vec3 dir{h.m[1],h.m[5],h.m[9]};
    const float len=std::sqrt(re3model::Dot(dir,dir));if(len<1e-4f)return;dir=dir*(1.f/len);
    uint8_t* best=nullptr;float bestT=14000.f;
    auto why=[&](const uint8_t* actor,const char* reason,unsigned parts,const float* lo,const float* hi){
        const bool alive=!lo&&reason[0]=='a';
        if(alive?corpseAliveLogged>=12:corpseDiagnosed>=60)return;++(alive?corpseAliveLogged:corpseDiagnosed);
        log("MODEL_CORPSE_CAND actor=%p model=%02x routine=%08x life=%d flags=%02x/%02x/%02x parts=%u box=%.0f,%.0f,%.0f %s",actor,unsigned(re3bridge::detail::Read<uint8_t>(actor,0x4a)),
            re3bridge::detail::Read<uint32_t>(actor,4),int(re3bridge::detail::Read<int16_t>(actor,0xcc)),unsigned(re3bridge::detail::Read<uint8_t>(actor,0)),unsigned(re3bridge::detail::Read<uint8_t>(actor,0x12d)),
            unsigned(re3bridge::detail::Read<uint8_t>(actor,0x47)),parts,lo?hi[0]-lo[0]:0.f,lo?hi[1]-lo[1]:0.f,lo?hi[2]-lo[2]:0.f,reason);};
    const auto end=re3bridge::detail::Read<uintptr_t>(reinterpret_cast<void*>(gameBase+0x65ce6c));
    for(uintptr_t at=gameBase+0x65cdcc;at<end&&at<gameBase+0x65cdcc+48*4;at+=4){
        auto* actor=re3bridge::detail::Read<uint8_t*>(reinterpret_cast<void*>(at));
        if(!re3bridge::detail::Accessible(actor,0x134))continue;
        const unsigned model=re3bridge::detail::Read<uint8_t>(actor,0x4a);
        if(sfxhits::noFleshTarget(model)||sfxhits::appendageTarget(model))continue;
        const bool dead=re3bridge::detail::Read<uint8_t>(actor,4)==7||re3bridge::detail::Read<int16_t>(actor,0xcc)<=0;
        const bool passedOver=!(re3bridge::detail::Read<uint8_t>(actor,0)&1)||re3bridge::detail::Read<uint8_t>(actor,0x12d)!=0||(re3bridge::detail::Read<uint8_t>(actor,0x47)&0xc0)!=0;
        if(!dead&&!passedOver){why(actor,"alive",0,nullptr,nullptr);continue;}
        {const auto found=actorRuntime.find(actor);   // only bodies drawn in HD in the last second take wounds
            if(found==actorRuntime.end()||re3bridge::BuildSerial()-found->second.lastSerial>30){why(actor,"not-hd",0,nullptr,nullptr);continue;}}
        const unsigned parts=re3bridge::detail::Read<uint8_t>(actor,8);auto* part=re3bridge::detail::Read<const uint8_t*>(actor,0x108);
        if(!parts||parts>48||!re3bridge::detail::Accessible(part,size_t(parts)*0xbc)){why(actor,"parts",parts,nullptr,nullptr);continue;}
        // fix 2026-11-08: only the parts within 3 m of the root part (Nemesis EM34 lying down keeps spare parts, the launcher
        // among them, parked away from the body)
        float lo[3]={1e9f,1e9f,1e9f},hi[3]={-1e9f,-1e9f,-1e9f};re3model::Vec3 joint[48];unsigned joints=0;
        const auto rootPart=re3bridge::detail::Read<re3bridge::Matrix32>(part,0x40);
        for(unsigned k=0;k<parts;++k){const auto m=re3bridge::detail::Read<re3bridge::Matrix32>(part+k*0xbc,0x40);
            if(std::abs(float(m.translation[0])-float(rootPart.translation[0]))>3000.f||std::abs(float(m.translation[1])-float(rootPart.translation[1]))>3000.f||
               std::abs(float(m.translation[2])-float(rootPart.translation[2]))>3000.f)continue;
            joint[joints++]={float(m.translation[0]),float(m.translation[1]),float(m.translation[2])};
            for(unsigned a=0;a<3;++a){lo[a]=(std::min)(lo[a],float(m.translation[a]));hi[a]=(std::max)(hi[a],float(m.translation[a]));}}
        const bool wide=hi[0]-lo[0]>4000.f||hi[1]-lo[1]>4000.f||hi[2]-lo[2]>4000.f;
        why(actor,wide?(dead?"candidate-wide":"candidate-wide-passed-over"):dead?"candidate":"candidate-passed-over",parts,lo,hi);
        // slab test of the ray against the grown box
        float t0=0.f,t1=bestT;const float o[3]={origin.x,origin.y,origin.z},d[3]={dir.x,dir.y,dir.z};bool hitBox=true;
        for(unsigned a=0;a<3&&hitBox;++a){const float l=lo[a]-260.f,u=hi[a]+260.f;
            if(std::fabs(d[a])<1e-6f){if(o[a]<l||o[a]>u)hitBox=false;continue;}
            float ta=(l-o[a])/d[a],tb=(u-o[a])/d[a];if(ta>tb)std::swap(ta,tb);t0=(std::max)(t0,ta);t1=(std::min)(t1,tb);if(t0>t1)hitBox=false;}
        if(hitBox&&wide){bool close=false;
            for(unsigned k=0;k<joints&&!close;++k){const auto v=joint[k]-origin;const float t=re3model::Dot(v,dir);close=t>=0.f&&re3model::Dot(v,v)-t*t<700.f*700.f;}
            hitBox=close;}
        if(hitBox&&t0<bestT){bestT=t0;best=actor;}
    }
    if(corpseTests<40){++corpseTests;log("MODEL_CORPSE_TEST weapon=%02x origin=%.0f,%.0f,%.0f dir=%.2f,%.2f,%.2f corpse=%p distance=%.0f",unsigned(weapon),origin.x,origin.y,origin.z,dir.x,dir.y,dir.z,best,best?bestT:-1.f);}
    if(!best)return;
    re3wound::PendingHit hit;hit.actor=best;hit.weapon=uint8_t(weapon);hit.serial=re3bridge::BuildSerial();hit.hand=h;
    if(modelWoundsEnabled&&re3wound::pendingHits.size()<32)re3wound::pendingHits.push_back(hit);++corpseHits;
    sfxhits::onCorpseHit(weapon,best,origin,dir,bestT);   // fx 2026-11-08 hit-sound
    if(corpseHitsLogged<24){++corpseHitsLogged;log("MODEL_CORPSE_HIT weapon=%02x actor=%p model=%02x distance=%.0f routine=%08x life=%d (shot that hit no live enemy, queued on the body)",unsigned(weapon),best,
        unsigned(re3bridge::detail::Read<uint8_t>(best,0x4a)),bestT,re3bridge::detail::Read<uint32_t>(best,4),int(re3bridge::detail::Read<int16_t>(best,0xcc)));}
}
static void corpseShot(const re3bridge::Matrix32* hand,int weapon){corpseShotRay(re3model::FromNativeMatrix(*hand),weapon);}
// QA (pilot.command enemy-life-1, debug_warp; fix 2026-11-08): every enemy of the list with more life gets 1 (one shot downs it);
// fx 2026-11-11f: enemy-life-<n> gives n
static void enemyLifeOne(int wanted=1){
    const auto end=re3bridge::detail::Read<uintptr_t>(reinterpret_cast<void*>(gameBase+0x65ce6c));
    for(uintptr_t at=gameBase+0x65cdcc;at<end&&at<gameBase+0x65cdcc+48*4;at+=4){
        auto* actor=re3bridge::detail::Read<uint8_t*>(reinterpret_cast<void*>(at));
        if(!re3bridge::detail::Accessible(actor,0x134))continue;
        auto* life=reinterpret_cast<int16_t*>(actor+0xcc);
        log("MODEL_QA_ENEMY_LIFE actor=%p model=%02x routine=%08x life=%d -> %d",actor,unsigned(actor[0x4a]),re3bridge::detail::Read<uint32_t>(actor,4),int(*life),*life>wanted?wanted:int(*life));
        if(*life>wanted)*life=int16_t(wanted);}
}
// QA (pilot.command blood-corpse-test, debug_warp): one M4A1 shot from Jill's chest height at the nearest HD corpse's root
// part, through the same box test and queued-hit path as a real shot that hit no live enemy
static void corpseShotTest(){
    const auto* player=reinterpret_cast<const uint8_t*>(gameBase+0x65cbf4);
    const re3model::Vec3 eye{float(re3bridge::detail::Read<int32_t>(player,0x34)),float(re3bridge::detail::Read<int32_t>(player,0x38))-1300.f,float(re3bridge::detail::Read<int32_t>(player,0x3c))};
    const uint8_t* best=nullptr;float bestD=1e12f;re3model::Vec3 target{};
    const auto end=re3bridge::detail::Read<uintptr_t>(reinterpret_cast<void*>(gameBase+0x65ce6c));
    for(uintptr_t at=gameBase+0x65cdcc;at<end&&at<gameBase+0x65cdcc+48*4;at+=4){
        auto* actor=re3bridge::detail::Read<uint8_t*>(reinterpret_cast<void*>(at));
        if(!re3bridge::detail::Accessible(actor,0x134))continue;
        {const auto found=actorRuntime.find(actor);if(found==actorRuntime.end()||re3bridge::BuildSerial()-found->second.lastSerial>30)continue;}
        if(!(re3bridge::detail::Read<uint8_t>(actor,4)==7||re3bridge::detail::Read<int16_t>(actor,0xcc)<=0))continue;
        auto* part=re3bridge::detail::Read<const uint8_t*>(actor,0x108);if(!re3bridge::detail::Accessible(part,0xbc*2))continue;
        const auto m=re3bridge::detail::Read<re3bridge::Matrix32>(part,0x40);const re3model::Vec3 p{float(m.translation[0]),float(m.translation[1]),float(m.translation[2])};
        const auto d=p-eye;const float dd=re3model::Dot(d,d);if(dd<bestD){bestD=dd;best=actor;target=p;}}
    if(!best){log("MODEL_CORPSE_QA no HD corpse in the room");return;}
    const auto d=re3model::Normalize(target-eye);re3model::Matrix3x4 h{};h.m[3]=eye.x;h.m[7]=eye.y;h.m[11]=eye.z;h.m[1]=d.x;h.m[5]=d.y;h.m[9]=d.z;
    log("MODEL_CORPSE_QA shot at %p from %.0f,%.0f,%.0f to %.0f,%.0f,%.0f",best,eye.x,eye.y,eye.z,target.x,target.y,target.z);
    corpseShotRay(h,0x0f);
}
static int __cdecl shotTestHook(const re3bridge::Matrix32* hand,const void* table,int weapon){
    std::lock_guard<std::recursive_mutex> guard(mutex);
    struct Enemy{uint8_t* actor;int16_t life;uint32_t routine;};
    Enemy before[40];unsigned count=0;
    try{
        const auto end=re3bridge::detail::Read<uintptr_t>(reinterpret_cast<void*>(gameBase+0x65ce6c));
        for(uintptr_t at=gameBase+0x65cdcc;at<end&&count<40;at+=4){
            auto* actor=re3bridge::detail::Read<uint8_t*>(reinterpret_cast<void*>(at));
            if(re3bridge::detail::Accessible(actor,0x134))before[count++]={actor,re3bridge::detail::Read<int16_t>(actor,0xcc),re3bridge::detail::Read<uint32_t>(actor,4)};
        }
    }catch(...){count=0;}
    // Glock 18C AUTO: the M92F damage table with the M4A1 AUTO hit cooldown (glock18c.h)
    const int result=originalShotTest(hand,glockCombatFor(table,weapon),weapon);
    try{
        unsigned hits=0;
        for(unsigned i=0;i<count;++i){
            const auto life=re3bridge::detail::Read<int16_t>(before[i].actor,0xcc);const auto routine=re3bridge::detail::Read<uint32_t>(before[i].actor,4);
            if(life>=before[i].life&&(routine==before[i].routine||(routine&0xff)!=2))continue;
            ++hits;glockShotDone(weapon,before[i].actor,before[i].life);
            sfxhits::onHit(weapon,before[i].actor,before[i].life);   // fx 2026-11-08 hit-sound
            // the knife (weapon 1) runs the same test with its own short range: no bullet wound
            if(weapon==1||!modelWoundsEnabled||!hand||!re3bridge::detail::Accessible(hand,sizeof(*hand)))continue;
            if(sfxhits::noFleshTarget(re3bridge::detail::Read<uint8_t>(before[i].actor,0x4a)))continue;   // fix 2026-11-11 (user: pistol hits left wound decals on the helicopter as on a zombie)
            re3wound::PendingHit hit;hit.actor=before[i].actor;hit.weapon=uint8_t(weapon);hit.serial=re3bridge::BuildSerial();hit.hand=re3model::FromNativeMatrix(*hand);
            if(re3wound::pendingHits.size()<32)re3wound::pendingHits.push_back(hit);
            if(modelObserved.insert("shot-hit:"+std::to_string(weapon)).second)log("MODEL_SHOT_HIT weapon=%02x actor=%p life=%d->%d routine=%08x",unsigned(weapon),hit.actor,before[i].life,life,routine);
        }
        sfxhits::onShotDone(weapon,hand);   // fx 2026-11-08 hit-sound
        if(!hits)glockShotDone(weapon,nullptr,0);
        if(!hits&&weapon!=1&&hand&&re3bridge::detail::Accessible(hand,sizeof(*hand)))corpseShot(hand,weapon);
        if(shotTestsLogged<16){++shotTestsLogged;log("MODEL_SHOT_TEST weapon=%02x enemies=%u result=%d hits=%u",unsigned(weapon),count,result,hits);}
    }catch(...){log("MODEL_SHOT_HIT bookkeeping failed; native shot retained");}
    return result;
}
static void installShotHooks(){
    // player weapon routines (table 52A3B0) and the two NPC gun routines that aim with their hand matrix
    static const uintptr_t sites[]={0x64075,0x65e6e,0x65fa1,0x662ef,0x663f1,0x66e52,0x66fef,0x671de,0x6752b,0x675df,0x678a4,0x678c0,0x67c0b,0x67c27,0x67d4f,0x67ee1,0x68282,
        0xe345e,0xeb99d};
    constexpr size_t count=sizeof(sites)/sizeof(sites[0]);
    re3bridge::detail::Patch patches[count];
    for(size_t i=0;i<count;++i)if(!re3bridge::detail::BuildCallPatch(patches[i],gameBase+sites[i],gameBase+0x52db0,reinterpret_cast<void*>(shotTestHook))){log("MODEL_SHOT_HOOKS_SKIPPED call %zu signature mismatch; no wounds",i);return;}
    originalShotTest=reinterpret_cast<ShotTest>(gameBase+0x52db0);
    size_t done=0;for(;done<count;++done)if(!re3bridge::detail::WritePatch(patches[done],true))break;
    if(done!=count){while(done)re3bridge::detail::WritePatch(patches[--done],false);log("MODEL_SHOT_HOOKS_FAILED native calls restored");return;}
    log("MODEL_SHOT_HOOKS_OK calls=%zu (wounds on HD enemies)",count);
}
// Fix 2026-10-24: the gun routines spawn muzzle flash/smoke/sparks and the casing with 43D370(kind, key, hand matrix
// = part 4 +0x40, short offset[3] in the hand frame, extra) at fixed offsets (pistols flash 100,450,0, M4A1
// 190,1300,20, ...), i.e. at the NATIVE muzzle. For a hand drawn with an HD weapon that has a muzzle row in the last
// frames the offset moves by its muzzle shift (muzzle sites) or port shift (casing/ejection sites).
namespace re3extra{namespace muzzle{static void onSpawn(bool,int,int,const void*,const int16_t*,const int16_t*,int,const void*);}} // fx 2026-11-08 muzzle (fx_muzzle.h)
namespace re3extra{namespace muzzle{static void onSpawn(bool,int,int,const void*,const int16_t*,const int16_t*,int,const void*);}} // fx 2026-11-08 muzzle (fx_muzzle.h)
using EffectSpawn=int(__cdecl*)(int,int,const void*,const int16_t*,const void*);
static EffectSpawn originalEffectSpawn=nullptr;
template<bool Port> static int __cdecl effectSpawnHook(int kind,int key,const void* hand,const int16_t* offset,const void* extra){
    int16_t moved[3];const int16_t* use=offset;
    try{
        std::lock_guard<std::recursive_mutex> guard(mutex);
        const auto hit=offset?muzzleHands.find(hand):muzzleHands.end();
        if(hit!=muzzleHands.end()&&re3bridge::BuildSerial()-hit->second.serial<=3&&re3bridge::detail::Accessible(offset,6)){
            const float* s=Port?hit->second.port:hit->second.shift;
            const auto& display=hit->second.display;
            float local[]={display.shift.x,display.shift.y,display.shift.z};
            for(int k=0;k<3;++k)local[k]+=display.size*(offset[k]+s[k]);
            re3model::Matrix3x4 inv;const MuzzleHand& h=hit->second;   // fix 2026-10-25c: lowered arms carry the effect point
            if(h.dropped&&re3model::InverseAffine(h.hand,inv)){const re3model::Vec3 p{h.pivot[0],h.pivot[1],h.pivot[2]};
                const re3model::Vec3 w=re3model::TransformPoint(h.hand,{local[0],local[1],local[2]}),back=re3model::TransformPoint(inv,p+re3grip::Apply(h.drop,w-p));
                local[0]=back.x;local[1]=back.y;local[2]=back.z;}
            for(int k=0;k<3;++k)moved[k]=int16_t((std::max)(-32768L,(std::min)(32767L,std::lround(local[k]))));
            use=moved;
            if(modelObserved.insert(std::string(Port?"port-shift:":"muzzle-shift:")+std::to_string(kind)).second)log("MODEL_MUZZLE_SHIFT %s kind=%x offset=%d,%d,%d -> %d,%d,%d",Port?"port":"muzzle",unsigned(kind),offset[0],offset[1],offset[2],moved[0],moved[1],moved[2]);
        }
    }catch(...){use=offset;}
    const int spawned=originalEffectSpawn(kind,key,hand,use,extra);re3extra::muzzle::onSpawn(Port,kind,key,hand,offset,use,spawned,_ReturnAddress());return spawned; // fx 2026-11-08 muzzle
}
static void installMuzzleHooks(){
    // static table: qa/fix-2026-10-24/weapons/work/spawn_table.py (player routines 52A3B0 for 02-05/0A/0B/0D-0F/11-13, NPC
    // 4E3430/4E3530/4EB830/4EBA20); port = casings, ejection/side smoke, magnum cylinder flash, rocket back-blast
    // fix 2026-10-25b: grenade launcher 06-09 (4666C0..466C40: flash 150,1300,0 and smoke 150,1100,0; the shell itself
    // and the break-open smoke stay native) and M37 10 (467860: flash, sparks, pellets; casing and receiver smoke = port)
    static const uintptr_t muzzle[]={0x65f1e,0x65f45, 0x66007,0x66048,0x6606e,0x66097,0x660c8,0x660fb,0x66182,0x661f1,0x66257,0x662bf,
        0x66457,0x66498,0x664e7,0x66572,0x665e0,0x66648,0x666b0, 0x67290,0x672bf, 0x67337,0x67377,0x673b9,0x673fd,0x67444,0x674bd,
        0x67643,0x67686,0x676c8,0x6770c,0x67750,0x677fa, 0x67dfa,0x67e36,0x67e5a,0x67e80,
        0x67f47,0x67f88,0x67fb1,0x67fd7,0x68000,0x6802c,0x6805c,0x6808d,0x68113,0x68181,0x681e9,0x68251,
        0xe34e6,0xe3516,0xe3587,0xe35c5,0xe360a,0xe364c,0xe3691,0xe3713, 0xeb945,0xeb974,0xebab1,0xebaf1,0xebb33,0xebb7a,0xebbbe,0xebc4e,
        0x66d0e,0x66d37,0x66d5b, 0x66eac,0x66eea,0x66fc7,
        0x66760,0x66789,0x668c0,0x668e9,0x66a20,0x66a49,0x66b80,0x66ba9, 0x67929,0x6796c,0x679bd,0x679ef,0x67a23,0x67aac,0x67b1d,0x67b85,0x67bef};
    static const uintptr_t port[]={0x65eed,0x67dcc,0x6725a,0x67481,0x674fd,0x67790,0x6783a,0xe34b5,0xe36d5,0xe374f,0xeb917,0xebbf8,0xebc8e,
        0x6635b,0x66381,0x682eb,0x68311,0x664be, 0x66d82,0x66dba, 0x66f27,0x66f62, 0x67993,0x67c96,0x67cbb};
    constexpr size_t nm=sizeof(muzzle)/sizeof(muzzle[0]),count=nm+sizeof(port)/sizeof(port[0]);
    re3bridge::detail::Patch patches[count];
    for(size_t i=0;i<count;++i)if(!re3bridge::detail::BuildCallPatch(patches[i],gameBase+(i<nm?muzzle[i]:port[i-nm]),gameBase+0x3d370,reinterpret_cast<void*>(i<nm?&effectSpawnHook<false>:&effectSpawnHook<true>))){log("MODEL_MUZZLE_HOOKS_SKIPPED call %zu signature mismatch; native muzzle effects",i);return;}
    originalEffectSpawn=reinterpret_cast<EffectSpawn>(gameBase+0x3d370);
    size_t done=0;for(;done<count;++done)if(!re3bridge::detail::WritePatch(patches[done],true))break;
    if(done!=count){while(done)re3bridge::detail::WritePatch(patches[--done],false);log("MODEL_MUZZLE_HOOKS_FAILED native calls restored");return;}
    log("MODEL_MUZZLE_HOOKS_OK calls=%zu (muzzle %zu, port %zu)",count,nm,count-nm);
}
static void installModels(){
    modelActive=GetPrivateProfileIntA("pilot","models",0,(root+"\\pilot.ini").c_str())!=0;
    modelParity=GetPrivateProfileIntA("pilot","model_parity",0,(root+"\\pilot.ini").c_str())!=0;
    modelJillAllRooms=GetPrivateProfileIntA("pilot","jill_all_rooms",0,(root+"\\pilot.ini").c_str())!=0;
    modelDeferPrepare=GetPrivateProfileIntA("pilot","defer_prepare",1,(root+"\\pilot.ini").c_str())!=0;
    modelFaceEnabled=GetPrivateProfileIntA("pilot","face_animation",1,(root+"\\pilot.ini").c_str())!=0;
    fps60Enabled=GetPrivateProfileIntA("pilot","fps60",1,(root+"\\pilot.ini").c_str())!=0;
    modelMotionSmoothing=GetPrivateProfileIntA("pilot","motion_smoothing",1,(root+"\\pilot.ini").c_str())!=0;
    modelCharactersAllRooms=GetPrivateProfileIntA("pilot","characters_all_rooms",1,(root+"\\pilot.ini").c_str())!=0;
    modelGpuEnabled=GetPrivateProfileIntA("pilot","gpu_models",1,(root+"\\pilot.ini").c_str())!=0;
    modelWoundsEnabled=GetPrivateProfileIntA("pilot","wounds",1,(root+"\\pilot.ini").c_str())!=0;   // fix 2026-11-11: live
    setRoomWoundLimit(int(GetPrivateProfileIntA("pilot","wound_room_limit",re3wound::kDefaultRoomLimit,(root+"/pilot.ini").c_str())));
    modelRenderer.gpuPixelLight=GetPrivateProfileIntA("pilot","gpu_pixel_light",0,(root+"\\pilot.ini").c_str())!=0;
    lightLoadConfig();   // lighting round 2026-11-10
    voiceDiscoverPacks();   // voice packs 2026-11-11: 3DD-Voice folders, speakers.ini, pilot.ini voice_pack
    installVoiceHooks();    // with or without the HD models; the English lip tracks are loaded below with the models
    if(!modelActive)return;modelRenderer.setLogger(modelMessage);
    loadActorRules();
    if(GetPrivateProfileIntA("pilot","characters",1,(root+"\\pilot.ini").c_str())){loadLooks();loadKit();}
    else { // Jill is included in the smaller player-only setting as well.
        modelActorRules.erase(std::remove_if(modelActorRules.begin(),modelActorRules.end(),[](const ActorRule& r){
            return !(r.player&&r.modelId<=1&&!r.anyCostume&&r.costume<8);}),modelActorRules.end());
    }
    initJillOutfit();
    loadWeapons();
    {unsigned bad=0;if(re3handik::Load(root+"/model-pack/hand-ik.txt",modelHandIk,bad)||bad)log("MODEL_HAND_IK_TABLE rows=%zu invalid=%u",modelHandIk.size(),bad);}
    if(modelFaceEnabled){
        std::string lipError;
        if(!faceLipSync.Load(root+"/model-pack/lipsync.r3lip",&lipError))log("FACE_LIPSYNC_UNAVAILABLE %s",lipError.c_str());
        if(voiceHooksReady)log("FACE_VOICE_HOOKS_INSTALLED lipsync_clips=%zu",faceLipSync.ClipCount());
    }
    re3bridge::Callbacks callbacks;callbacks.beginBuild=beginModelBuild;callbacks.prepareActor=prepareModelActor;callbacks.drawJob=drawModelJob;callbacks.message=modelMessage;
    if(!re3bridge::Install(gameBase,callbacks,reinterpret_cast<void*>(frameHook))){modelActive=false;log("MODEL_INSTALL_FAILED keeping original geometry");}
    else{if(!modelParity)installShotHooks();if(!modelParity&&!modelWeaponFits.empty())installMuzzleHooks();log("MODEL_INSTALL_OK parity=%u jillAllRooms=%u faceAnimation=%u motionSmoothing=%u characters=%zu charactersAllRooms=%u",modelParity,modelJillAllRooms,modelFaceEnabled,modelMotionSmoothing,modelActorRules.size(),modelCharactersAllRooms);}
}
