#pragma once

// Controller recovery for 1.60. The normal path uses the game's own DirectInput
// poll. Only the explicit Restore command may switch to the XInput reader.
// Included after mod_menu.h. Device operations run on the game task, never
// inside the window callback, including while a menu frame is being held.
#include <Xinput.h>
namespace re3pad {
using namespace re3menu;
namespace menu = re3menu::detail;

struct XboxSample {
    int axis[8]{}, pov=-1;
    unsigned char button[32]{};
    int value(int ofs) const {
        if (ofs>=0 && ofs<32 && !(ofs&3)) return axis[ofs/4];
        if (ofs>=32 && ofs<48) return ofs==32?pov:-1;
        return ofs>=48 && ofs<80 ? button[ofs-48] : 0;
    }
    bool down(PadBind b) const {
        const int v=value(b.ofs);
        if (b.ofs>=0 && b.ofs<32) return b.val>0?v>b.val:b.val<0&&v<b.val;
        if (b.ofs>=32 && b.ofs<48) return v>=0 && v==b.val;
        return v!=0;
    }
    bool quiet() const {
        if (pov>=0 || std::abs(axis[0])>235 || std::abs(axis[1])>235) return false;
        for (auto key:button) if(key) return false;
        return true;
    }
};
inline int axisValue(SHORT v) { return int(v)*1000/(v<0?32768:32767); }
inline XboxSample translate(const XINPUT_GAMEPAD& p,bool dpadAxes) {
    XboxSample s;
    s.axis[0]=axisValue(p.sThumbLX); s.axis[1]=-axisValue(p.sThumbLY);
    s.axis[3]=axisValue(p.sThumbRX); s.axis[4]=-axisValue(p.sThumbRY);
    const int dx=!!(p.wButtons&XINPUT_GAMEPAD_DPAD_RIGHT)-!!(p.wButtons&XINPUT_GAMEPAD_DPAD_LEFT);
    const int dy=!!(p.wButtons&XINPUT_GAMEPAD_DPAD_DOWN)-!!(p.wButtons&XINPUT_GAMEPAD_DPAD_UP);
    if(dx||dy){
        s.pov=dy<0?(dx<0?31500:dx?4500:0):dy>0?(dx<0?22500:dx?13500:18000):dx<0?27000:9000;
        if(dpadAxes){s.axis[0]=1000*dx; s.axis[1]=1000*dy;}
    }
    constexpr WORD masks[]={ XINPUT_GAMEPAD_A,XINPUT_GAMEPAD_B,XINPUT_GAMEPAD_X,XINPUT_GAMEPAD_Y,
        XINPUT_GAMEPAD_LEFT_SHOULDER,XINPUT_GAMEPAD_RIGHT_SHOULDER,0,0,
        XINPUT_GAMEPAD_BACK,XINPUT_GAMEPAD_START,XINPUT_GAMEPAD_LEFT_THUMB,XINPUT_GAMEPAD_RIGHT_THUMB };
    for(unsigned i=0;i<12;++i) s.button[i]=(p.wButtons&masks[i])?128:0;
    s.button[6]=p.bLeftTrigger>XINPUT_GAMEPAD_TRIGGER_THRESHOLD?128:0;
    s.button[7]=p.bRightTrigger>XINPUT_GAMEPAD_TRIGGER_THRESHOLD?128:0;
    return s;
}
inline uint32_t mapped(const XboxSample& s,const Bindings& binds) {
    uint32_t bits=0;
    for(int a=0;a<kActions;++a) for(auto b:binds.pad[a])
        if(b.Valid() && s.down(b)){ bits|=kNative[a].raw;break; }
    return bits;
}
using GetFn=DWORD(WINAPI*)(DWORD,XINPUT_STATE*);
using PublishFn=void(__fastcall*)(void*,void*);
inline GetFn readXbox=nullptr;
inline PublishFn publish=nullptr;
inline int slot=0, lastRead=3;
inline XboxSample xbox{};
inline bool enabled=true, dpadToAxes=true, waiting=true, lateBindings=false;
inline DWORD nextScan=0, attachedAt=0, sampleAt=0;
inline unsigned inputPolls=0, recoveryEvents=0;
inline volatile LONG needsFocus=0, needsRescan=0;
inline bool foreground() {
    DWORD pid=0; const HWND window=GetForegroundWindow();
    return window && GetWindowThreadProcessId(window,&pid) && pid==GetCurrentProcessId() && !IsIconic(window);
}
// Treat a focus bounce as one event. Do not track the title or path of the foreground app.
inline void Window(UINT msg,WPARAM wp) {
    if(msg==WM_KILLFOCUS || (msg==WM_ACTIVATEAPP && !wp) || (msg==WM_ACTIVATE && LOWORD(wp)==WA_INACTIVE))
        InterlockedExchange(&needsFocus,1);
    if(msg==WM_DEVICECHANGE && (wp==7 || wp==0x8000 || wp==0x8004))
        InterlockedExchange(&needsRescan,1);
}
inline int Slot() {return slot;}
inline int Value(int ofs) {return xbox.value(ofs);}
inline bool Axes(bool right,int& x,int& y){
    if(!slot)return false;
    x=xbox.axis[right?3:0]; y=xbox.axis[right?4:1];return true;
}
inline void xboxPoll() {
    if(!slot || !readXbox)return;
    xbox=XboxSample{};
    if(!foreground()) {waiting=true;lastRead=2;return;}
    const DWORD now=GetTickCount();
    if(lastRead==0 && now-sampleAt<500)return; // keep a disconnected controller inexpensive
    sampleAt=now;
    XINPUT_STATE state{};
    if(readXbox(slot-1,&state)!=ERROR_SUCCESS){
        if(lastRead!=0){log("PAD_BACKUP XInput %d disconnected; keyboard available",slot);re3modern::ResetMovement();}
        lastRead=0;waiting=true;return;
    }
    const auto s=translate(state.Gamepad,dpadToAxes);
    // Switching sources must not turn the button opening the menu into a game action.
    if(waiting){if(!s.quiet()){lastRead=2;return;}waiting=false;log("PAD_BACKUP XInput %d ready",slot);}
    xbox=s;lastRead=1;
}
inline int Health(){
    if(slot)return lastRead;
    if(!menu::NativePadCount())return 0;
    return needsFocus?2:lastRead;
}
inline int nativeRefresh(bool manual){
    if(!menu::ready || !menu::NativePadCount())return lastRead=0;
    if(!foreground())return lastRead=2;
    auto* dev=*reinterpret_cast<void****>(menu::diw+0x154);
    if(!dev || !re3modern::detail::Readable(dev,sizeof(void*)) ||
       !*dev || !re3modern::detail::Readable(*dev,26*sizeof(void*)))return lastRead=-1;
    using Acquire=HRESULT(STDMETHODCALLTYPE*)(void*);
    using Read=HRESULT(STDMETHODCALLTYPE*)(void*,DWORD,void*);
    const auto acquire=reinterpret_cast<Acquire>((*dev)[7]);
    const auto release=reinterpret_cast<Acquire>((*dev)[8]); // IDirectInputDevice::Unacquire
    const auto get=reinterpret_cast<Read>((*dev)[9]);
    const auto poll=reinterpret_cast<Acquire>((*dev)[25]);
    if(!acquire||!release||!get||!poll)return lastRead=-1;
    if(manual)release(dev);
    const auto a=acquire(dev);
    // The GOG adapter only refreshes the state cache at Poll (native 407AB0).
    // GetDeviceState immediately after a successful Acquire can still be stale.
    const auto p=SUCCEEDED(a)?poll(dev):a;
    DWORD data[20]{};
    const auto result=SUCCEEDED(a)?get(dev,sizeof(data),data):a;
    if(++recoveryEvents<60 || manual)log("PAD_RECOVERY %s devices=%d acquire=%08lx poll=%08lx read=%08lx",manual?"manual":"foreground",menu::NativePadCount(),a,p,result);
    return lastRead=SUCCEEDED(result)?1:-1;
}
inline void BeforePoll(){
    if(!enabled || !menu::ready)return;
    if(inputPolls<120)++inputPolls;
    if(InterlockedExchange(&needsRescan,0))nextScan=GetTickCount()+1750; // GOG hotplug settles at 1500ms
    if(!needsFocus && !nextScan)return;
    const DWORD now=GetTickCount();
    if(!needsFocus && nextScan && int(now-nextScan)<0)return;
    if(!foreground())return;
    if(nextScan && int(now-nextScan)>=0)nextScan=0;
    const bool focus=InterlockedExchange(&needsFocus,0)!=0;
    if(focus) re3modern::ResetMovement();
    if(slot){ if(focus)waiting=true; return; }
    if(inputPolls<8) {nextScan=now+600;return;}
    if(attachedAt && now-attachedAt<450){nextScan=now+500;return;}
    attachedAt=now;
    nativeRefresh(false);
}
// Called at the final conversion of input bits into the game's two pad buffers.
// Native keyboard and pad composition is untouched outside the requested recovery session.
inline void __fastcall Publish(void* object,void* unused){
    if(slot && menu::ready)menu::NativePadCount();
    if(slot && menu::ready && object==menu::input){
        xboxPoll();
        auto* input=static_cast<uint8_t*>(object);
        auto* manager=menu::diw;
        const auto count=*reinterpret_cast<int32_t*>(input+0x81c);
        if(manager && *reinterpret_cast<uintptr_t*>(manager)==gameBase+0x10a7e4 && count>=0 && count<=256){
            using Scan=int(__fastcall*)(void*,void*,int);
            const auto key=reinterpret_cast<Scan>(menu::Slot(manager,8));
            if(reinterpret_cast<uintptr_t>(key)!=gameBase+0x7b90) {publish(object,unused);return;}
            const auto* keys=reinterpret_cast<const int32_t*>(input+0x1c);
            uint32_t bits=mapped(xbox,menu::Native());
            for(int i=0;i<count;++i)if(key(manager,nullptr,keys[i*2]))bits|=uint32_t(keys[2*i+1]);
            *reinterpret_cast<uint32_t*>(input+12)=bits;
        }
    }
    publish(object,unused);
}
inline bool allowBackup(){
    menu::NativePadCount();
    if(publish)return *reinterpret_cast<void**>(gameBase+0x10ac74)==reinterpret_cast<void*>(&Publish);
    if(!menu::input || !menu::diw || *reinterpret_cast<uintptr_t*>(menu::input)!=gameBase+0x10ac04 ||
        reinterpret_cast<uintptr_t>(menu::Slot(menu::diw,8))!=gameBase+0x7b90)return false;
    auto** target=reinterpret_cast<void**>(gameBase+0x10ac74);
    static const unsigned char tail[]={0x8b,0x06,0x8b,0xce,0xff,0x50,0x70};
    if(reinterpret_cast<uintptr_t>(*target)!=gameBase+0x20830 || memcmp(reinterpret_cast<void*>(gameBase+0x1007f),tail,sizeof(tail)))return false;
    DWORD prot=0,unused=0;
    if(!VirtualProtect(target,sizeof(*target),PAGE_READWRITE,&prot))return false;
    publish=reinterpret_cast<PublishFn>(*target);
    *target=reinterpret_cast<void*>(&Publish);
    VirtualProtect(target,sizeof(*target),prot,&unused);
    return true;
}
inline void loadLateBindings(){
    if(lateBindings || menu::NativePadCount() || !menu::app)return;
    auto& b=menu::Native();
    DefaultPad(b);
    for(int a=0;a<kActions;++a){
        char line[512]{};
        GetPrivateProfileStringA("Gamepad",kNative[a].ini,"\1",line,sizeof(line),".\\bio3.ini");
        if(line[0]!='\1')LoadPadsLine(line,b,a);
    }
    // No automatic INI writes for a pad attached after startup.
    for(auto& row:b.pad)for(auto& bind:row)
        for(const auto& action:menu::cfg.mod)
            if(bind.Valid() && bind.ofs==action.pad.ofs && bind.ofs>=48)bind=PadBind{};
    lateBindings=true;
}
inline GetFn getFunction(){
    if(!readXbox)for(const wchar_t* name:{L"xinput1_4.dll",L"xinput9_1_0.dll"}){
        const HMODULE dll=LoadLibraryExW(name,nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
        if(!dll)continue;
        const auto f=GetProcAddress(dll,"XInputGetState");
        if(f){std::memcpy(&readXbox,&f,sizeof(f));break;}
        FreeLibrary(dll);
    }
    return readXbox;
}
inline int Recover(){
    if(!enabled || !menu::ready || !foreground())return -1;
    re3modern::ResetMovement();
    if(slot){
        slot=0;xbox=XboxSample{};waiting=true;lastRead=3;
        log("PAD_BACKUP returning to native (manual)");
        return nativeRefresh(true);
    }
    const auto read=getFunction();
    const auto ini=root+"\\pilot.ini";
    const int chosen=int(GetPrivateProfileIntA("pilot","recovery_xinput_slot",0,ini.c_str()));
    int found=0, match=0;
    if(read && chosen>=0 && chosen<=4) for(int i=1;i<=4;++i){
        XINPUT_STATE state{};
        if((!chosen||chosen==i) && read(i-1,&state)==ERROR_SUCCESS){++found;match=i;}
    }
    // Multiple visible controllers can include accessibility peripherals. No implicit rerouting.
    if(found==1 && allowBackup()){
        loadLateBindings();
        char opt[16]{};GetPrivateProfileStringA("general","dpadtoanalog","TRUE",opt,sizeof(opt),".\\goginput.ini");
        dpadToAxes=_stricmp(opt,"false")!=0 && strcmp(opt,"0")!=0;
        slot=match;lastRead=3;waiting=true;log("PAD_BACKUP manual XInput %d for this session only",slot);
        xboxPoll();return lastRead;
    }
    log("PAD_BACKUP native refresh (XInput matches %d)",found);
    return nativeRefresh(true);
}
inline void Wire(){
    enabled=GetPrivateProfileIntA("pilot","pad_recovery",1,(root+"\\pilot.ini").c_str())!=0;
    if(!enabled){log("PAD_RECOVERY disabled by player");return;}
    onPadRecover=Recover;onPadHealth=Health;
    onBackupSlot=Slot;onBackupValue=Value;onBackupRefresh=xboxPoll;
    re3modern::onBackupAxes=Axes;
    log("PAD_RECOVERY ready: foreground reacquire; XInput by menu request only");
}
} // namespace re3pad
