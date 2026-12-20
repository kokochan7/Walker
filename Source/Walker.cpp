#include "Win.h"
#include "Logic.h"
#include "Hotkeys.h"
#include "BossRotation.h"
#include "PickMyLoot.h"
#include "Marker.h"

static constexpr char version[]="4.0.8";

// Lifecycle order follows the eight virtual entries in SDK v6 PluginSDK.h.
// Services and all data structures use the SDK's C ABI directly.
struct PluginV6 {
    virtual ~PluginV6()=default;
    virtual const char* GetName()const=0;
    virtual void OnEnable(bool)=0;
    virtual void OnDisable()=0;
    virtual void DrawSettings()=0;
    virtual void DrawUI()=0;
    virtual void SaveSettings()=0;
    virtual bool WantsOverlay()const=0;
};

static inline bool keyDown(int k){return k>0&&(GetAsyncKeyState(k)&0x8000)!=0;}

// Temporary user-input blockers (mouse clicks, modifiers, chat/menu keys).
// Never permanently disarms Walker — simply pauses synthetic input until released.
static inline bool userInputBusy(const Hotkeys& bind,int dodgeKey,int interactKey=0,int pulsedMouseBtn=0,bool recentSynthMouse=false){
    static const int kBlock[]={0x1b,0x0d,0x09,0x11,0x12,0x5b,0x5c,0x01,0x02};
    for(int k:kBlock){
        if(k==0x01&&(pulsedMouseBtn==1||recentSynthMouse))continue;
        if(k!=bind.run&&k!=dodgeKey&&k!=interactKey&&keyDown(k))return true;
    }
    return false;
}

static inline bool focused(const SnapshotAbi& s){
    if(!s.game_window||!s.process_id)return false;
    HWND fg=GetForegroundWindow();
    if(!fg)return false;
    if(fg==s.game_window)return true;
    DWORD pid=0;
    return GetWindowThreadProcessId(fg,&pid)&&pid==s.process_id;
}

// Non-blocking, DPI-safe Win32 SendInput driver supporting:
//   - WASD 8-way keyboard movement + simultaneous WASD kiting & held-key casting (Entangle)
//   - Click-to-Move cursor + continuous Move-only key hold
//   - Directional Dodge Roll (Space / custom key) with hardware scan codes
//   - World interactable Left Click or custom Interact keybind
struct InputDriver {
    static constexpr unsigned char kWasdW=0x01;
    static constexpr unsigned char kWasdS=0x02;
    static constexpr unsigned char kWasdA=0x04;
    static constexpr unsigned char kWasdD=0x08;

    int heldMoveKey=0;
    int heldCastKey=0;      // continuously held skill key during WASD simultaneous move+cast
    unsigned char heldWasdMask=0;
    U64 lastWasdChangeAt=0;
    int pulsedKey=0;
    int pulsedMouseBtn=0;   // 0=none, 1=LMB
    U64 pulseReleaseAt=0;
    U64 lastMouseReleaseAt=0;
    U64 lastMouseAt=0;
    U64 lastCastAimAt=0;
    unsigned sentCount=0;

    static unsigned short scanOf(int vk){
        return (unsigned short)MapVirtualKeyW((unsigned)vk,0); // MAPVK_VK_TO_VSC
    }

    static bool sendKeyEvent(int vk,bool up){
        if(vk<=0)return false;
        RGInput in{};
        in.type=1; // INPUT_KEYBOARD
        in.k.key=(unsigned short)vk;
        in.k.scan=scanOf(vk);
        in.k.flags=up?2u:0u; // KEYEVENTF_KEYUP = 2
        return SendInput(1,&in,sizeof(RGInput))==1;
    }

    static bool sendMouseLeft(bool up){
        RGInput in{};
        in.type=0; // INPUT_MOUSE
        in.m.flags=up?0x0004u:0x0002u; // MOUSEEVENTF_LEFTUP : MOUSEEVENTF_LEFTDOWN
        return SendInput(1,&in,sizeof(RGInput))==1;
    }

    static const char* wasdLabel(unsigned char m){
        switch(m&0x0F){
            case kWasdW:          return "W";
            case kWasdS:          return "S";
            case kWasdA:          return "A";
            case kWasdD:          return "D";
            case kWasdW|kWasdA:   return "WA";
            case kWasdW|kWasdD:   return "WD";
            case kWasdS|kWasdA:   return "SA";
            case kWasdS|kWasdD:   return "SD";
            default:              return "";
        }
    }

    // Compute 8-way WASD bitmask from screen-space vector (dx, dy) = (target - player).
    // Uses angular hysteresis around tan(22.5 deg) ~= 0.4142 to prevent jitter on sector edges.
    static unsigned char computeWasdMask(float dx,float dy,unsigned char prevMask){
        float ax=fabsf(dx),ay=fabsf(dy);
        if(ax<8.f&&ay<8.f)return 0;
        bool wasDiag=((prevMask&(kWasdW|kWasdS))!=0)&&((prevMask&(kWasdA|kWasdD))!=0);
        float ratio=wasDiag?0.35f:0.46f;
        unsigned char m=0;
        if(ay<ax*ratio){
            m=(dx>0.f)?kWasdD:kWasdA;
        }else if(ax<ay*ratio){
            m=(dy<0.f)?kWasdW:kWasdS;
        }else{
            m=(unsigned char)(((dy<0.f)?kWasdW:kWasdS)|((dx<0.f)?kWasdA:kWasdD));
        }
        return m;
    }

    bool setWasdMask(unsigned char newMask){
        newMask&=0x0F;
        if(newMask==heldWasdMask)return true;
        static const int kVk[4]={'W','S','A','D'};
        RGInput batch[8]={};
        unsigned count=0;
        for(int i=0;i<4;++i){
            unsigned char bit=(unsigned char)(1u<<i);
            if((heldWasdMask&bit)&&!(newMask&bit)){
                batch[count].type=1;
                batch[count].k.key=(unsigned short)kVk[i];
                batch[count].k.scan=scanOf(kVk[i]);
                batch[count].k.flags=2u; // KEYUP
                ++count;
            }
        }
        for(int i=0;i<4;++i){
            unsigned char bit=(unsigned char)(1u<<i);
            if(!(heldWasdMask&bit)&&(newMask&bit)){
                batch[count].type=1;
                batch[count].k.key=(unsigned short)kVk[i];
                batch[count].k.scan=scanOf(kVk[i]);
                batch[count].k.flags=0u; // KEYDOWN
                ++count;
            }
        }
        if(count==0){heldWasdMask=newMask;return true;}
        unsigned sent=SendInput(count,batch,sizeof(RGInput));
        if(sent==count){
            heldWasdMask=newMask;
            ++sentCount;
            return true;
        }
        for(int i=0;i<4;++i){
            if((heldWasdMask|newMask)&(1u<<i))sendKeyEvent(kVk[i],true);
        }
        heldWasdMask=0;
        return false;
    }

    void releaseWasd(){
        if(heldWasdMask)setWasdMask(0);
    }

    void releaseCast(){
        if(heldCastKey){
            sendKeyEvent(heldCastKey,true);
            heldCastKey=0;
        }
    }

    bool walkWasd(float playerX,float playerY,float aimX,float aimY,U64 now,bool allowDuringPulse=false,bool urgent=false){
        if((pulsedKey||pulsedMouseBtn)&&!allowDuringPulse)return true;
        if(heldMoveKey){sendKeyEvent(heldMoveKey,true);heldMoveKey=0;}
        unsigned char desired=computeWasdMask(aimX-playerX,aimY-playerY,heldWasdMask);
        bool opposing=((heldWasdMask&kWasdW)&&(desired&kWasdS))||
                      ((heldWasdMask&kWasdS)&&(desired&kWasdW))||
                      ((heldWasdMask&kWasdA)&&(desired&kWasdD))||
                      ((heldWasdMask&kWasdD)&&(desired&kWasdA));
        U64 minChangeMs=urgent?0:(opposing?85:120);
        if(desired!=heldWasdMask&&(heldWasdMask==0||desired==0||now-lastWasdChangeAt>=minChangeMs)){
            if(setWasdMask(desired))lastWasdChangeAt=now;
            else return false;
        }
        return true;
    }

    static bool toVirtualScreen(const SnapshotAbi& s,float aimX,float aimY,long& dx,long& dy){
        RGRect rect{};RGPoint offset{};
        if(!GetClientRect(s.game_window,&rect)||!ClientToScreen(s.game_window,&offset))return false;
        int cw=int(rect.r-rect.l),ch=int(rect.b-rect.t);
        if(cw<=0||ch<=0||s.screen_width<=0||s.screen_height<=0)return false;
        float sx=aimX*(float(cw)/float(s.screen_width));
        float sy=aimY*(float(ch)/float(s.screen_height));
        int vx=GetSystemMetrics(76),vy=GetSystemMetrics(77);
        int vw=GetSystemMetrics(78),vh=GetSystemMetrics(79);
        if(vw<=1||vh<=1)return false;
        int px=int(offset.x)+int(sx+0.5f)-vx;
        int py=int(offset.y)+int(sy+0.5f)-vy;
        if(px<0||py<0||px>=vw||py>=vh)return false;
        dx=long((65536LL*px+32768)/vw);
        dy=long((65536LL*py+32768)/vh);
        return true;
    }

    void service(U64 now){
        if(pulsedKey&&now>=pulseReleaseAt){
            sendKeyEvent(pulsedKey,true);
            pulsedKey=0;pulseReleaseAt=0;
        }
        if(pulsedMouseBtn&&now>=pulseReleaseAt){
            sendMouseLeft(true);
            pulsedMouseBtn=0;pulseReleaseAt=0;
            lastMouseReleaseAt=now;
        }
    }

    void releaseMove(){
        releaseWasd();
        if(heldMoveKey){
            sendKeyEvent(heldMoveKey,true);
            heldMoveKey=0;
        }
    }

    void releaseAll(){
        releaseCast();
        if(pulsedKey){sendKeyEvent(pulsedKey,true);pulsedKey=0;pulseReleaseAt=0;}
        if(pulsedMouseBtn){sendMouseLeft(true);pulsedMouseBtn=0;pulseReleaseAt=0;}
        lastMouseReleaseAt=0;
        releaseMove();
    }

    // Continuous simultaneous Move + Cast (optimized for PoE2 WASD + Entangle):
    // Keeps W/A/S/D untouched, holds the skill key down continuously, and smoothly tracks
    // the cursor onto the target every ~28ms so the game engine blends walking & casting seamlessly!
    bool holdCastAt(const SnapshotAbi& s,float aimX,float aimY,int key,U64 now){
        if(key<=0)return false;
        if(heldMoveKey){sendKeyEvent(heldMoveKey,true);heldMoveKey=0;}
        if(pulsedKey){sendKeyEvent(pulsedKey,true);pulsedKey=0;pulseReleaseAt=0;}
        if(pulsedMouseBtn){sendMouseLeft(true);pulsedMouseBtn=0;pulseReleaseAt=0;}
        long dx=0,dy=0;
        if(!toVirtualScreen(s,aimX,aimY,dx,dy))return false;
        if(heldCastKey!=key){
            releaseCast();
            RGInput batch[2]={};
            batch[0].type=0;
            batch[0].m.x=dx;batch[0].m.y=dy;
            batch[0].m.flags=0xC001;
            batch[1].type=1;
            batch[1].k.key=(unsigned short)key;
            batch[1].k.scan=scanOf(key);
            batch[1].k.flags=0;
            if(SendInput(2,batch,sizeof(RGInput))<2)return false;
            heldCastKey=key;
            lastCastAimAt=now;
            lastMouseAt=now;
            ++sentCount;
            return true;
        }
        if(now-lastCastAimAt>=28){
            RGInput mv{};
            mv.type=0;mv.m.x=dx;mv.m.y=dy;mv.m.flags=0xC001;
            if(SendInput(1,&mv,sizeof(RGInput))<1)return false;
            lastCastAimAt=now;
            lastMouseAt=now;
            ++sentCount;
        }
        return true;
    }

    // Cast a skill (tap-pulse): move cursor to target + press key down with hardware scancode.
    // When keepWasd==true (WASD kiting), preserves held W/A/S/D keys so the character
    // moves/kites smoothly while casting!
    bool castSkill(const SnapshotAbi& s,float aimX,float aimY,int key,int holdMs,U64 now,bool keepWasd=false){
        releaseCast();
        if(!keepWasd)releaseMove();
        else if(heldMoveKey){sendKeyEvent(heldMoveKey,true);heldMoveKey=0;}
        if(pulsedKey){sendKeyEvent(pulsedKey,true);pulsedKey=0;pulseReleaseAt=0;}
        if(pulsedMouseBtn){sendMouseLeft(true);pulsedMouseBtn=0;pulseReleaseAt=0;}
        long dx=0,dy=0;
        if(!toVirtualScreen(s,aimX,aimY,dx,dy))return false;
        RGInput batch[2]={};
        batch[0].type=0;
        batch[0].m.x=dx;batch[0].m.y=dy;
        batch[0].m.flags=0xC001;
        batch[1].type=1;
        batch[1].k.key=(unsigned short)key;
        batch[1].k.scan=scanOf(key);
        batch[1].k.flags=0;
        if(SendInput(2,batch,sizeof(RGInput))<2)return false;
        pulsedKey=key;
        pulseReleaseAt=now+(U64)high(16,holdMs);
        lastMouseAt=now;
        ++sentCount;
        return true;
    }

    // Interact with a world object (Chest, Shrine, Effigy, Supplies, Pot, etc.):
    // moves cursor onto the object and sends Left Click (interactKey==0) or custom Interact key.
    bool interactAt(const ClickGuards& guards,const SnapshotAbi& s,float aimX,float aimY,int interactKey,int holdMs,U64 now){
        if(guards.blocksInteraction(aimX,aimY)){releaseAll();return false;}
        releaseCast();
        releaseMove();
        if(pulsedKey){sendKeyEvent(pulsedKey,true);pulsedKey=0;pulseReleaseAt=0;}
        if(pulsedMouseBtn){sendMouseLeft(true);pulsedMouseBtn=0;pulseReleaseAt=0;}
        long dx=0,dy=0;
        if(!toVirtualScreen(s,aimX,aimY,dx,dy))return false;
        if(interactKey<=0){
            RGInput batch[2]={};
            batch[0].type=0;
            batch[0].m.x=dx;batch[0].m.y=dy;
            batch[0].m.flags=0xC001;
            batch[1].type=0;
            batch[1].m.flags=0x0002; // MOUSEEVENTF_LEFTDOWN
            if(SendInput(2,batch,sizeof(RGInput))<2)return false;
            pulsedMouseBtn=1;
            pulseReleaseAt=now+(U64)high(20,holdMs);
            lastMouseAt=now;
            ++sentCount;
            return true;
        }
        RGInput batch[2]={};
        batch[0].type=0;
        batch[0].m.x=dx;batch[0].m.y=dy;
        batch[0].m.flags=0xC001;
        batch[1].type=1;
        batch[1].k.key=(unsigned short)interactKey;
        batch[1].k.scan=scanOf(interactKey);
        batch[1].k.flags=0;
        if(SendInput(2,batch,sizeof(RGInput))<2)return false;
        pulsedKey=interactKey;
        pulseReleaseAt=now+(U64)high(20,holdMs);
        lastMouseAt=now;
        ++sentCount;
        return true;
    }

    // Tap a standalone keyboard hotkey (e.g. Expedition explosive key 'V') without moving cursor.
    bool tapKey(int key,int holdMs,U64 now){
        if(key<=0)return false;
        releaseCast();
        releaseMove();
        if(pulsedKey){sendKeyEvent(pulsedKey,true);pulsedKey=0;pulseReleaseAt=0;}
        if(pulsedMouseBtn){sendMouseLeft(true);pulsedMouseBtn=0;pulseReleaseAt=0;}
        if(!sendKeyEvent(key,false))return false;
        pulsedKey=key;
        pulseReleaseAt=now+(U64)high(20,holdMs);
        ++sentCount;
        return true;
    }

    // Directional Dodge Roll:
    // - WASD mode: sets W/A/S/D toward safe escape direction, then taps dodgeKey (e.g. Space).
    // - Click-to-Move mode: moves cursor to safe escape point, then taps dodgeKey.
    bool dodgeRoll(const SnapshotAbi& s,int inputMode,float playerX,float playerY,
                   float escapeX,float escapeY,int dodgeKey,U64 now){
        if(dodgeKey<=0)return false;
        releaseCast();
        if(pulsedKey){sendKeyEvent(pulsedKey,true);pulsedKey=0;pulseReleaseAt=0;}
        if(pulsedMouseBtn){sendMouseLeft(true);pulsedMouseBtn=0;pulseReleaseAt=0;}
        if(heldMoveKey){sendKeyEvent(heldMoveKey,true);heldMoveKey=0;}

        if(inputMode==MoveWasd){
            unsigned char dir=computeWasdMask(escapeX-playerX,escapeY-playerY,heldWasdMask);
            if(!dir||!setWasdMask(dir)){releaseWasd();return false;}
            lastWasdChangeAt=now;
            if(!sendKeyEvent(dodgeKey,false))return false;
            pulsedKey=dodgeKey;
            pulseReleaseAt=now+45;
            ++sentCount;
            return true;
        }

        // Click-to-Move: aim cursor toward safe escape direction and tap Dodge Roll key.
        releaseWasd();
        long dx=0,dy=0;
        if(!toVirtualScreen(s,escapeX,escapeY,dx,dy))return false;
        RGInput batch[2]={};
        batch[0].type=0;batch[0].m.x=dx;batch[0].m.y=dy;batch[0].m.flags=0xC001;
        batch[1].type=1;batch[1].k.key=(unsigned short)dodgeKey;batch[1].k.scan=scanOf(dodgeKey);
        if(SendInput(2,batch,sizeof(RGInput))<2)return false;
        pulsedKey=dodgeKey;
        pulseReleaseAt=now+45;
        lastMouseAt=now;
        ++sentCount;
        return true;
    }

    // Move-only stays held across steering updates. Only cursor-based movement
    // needs to steer around labels. WASD follows the original path.
    bool walkTo(const ClickGuards& guards,const SnapshotAbi& s,float ox,float oy,float aimX,float aimY,int moveKey,U64 now){
        releaseCast();
        if(pulsedKey||pulsedMouseBtn)return true;
        releaseWasd();
        long dx=0,dy=0;
        if(!guards.steer(ox,oy,aimX,aimY,s.screen_width,s.screen_height)||
           !toVirtualScreen(s,aimX,aimY,dx,dy)){
            releaseMove();
            return false;
        }
        if(heldMoveKey!=moveKey){
            releaseMove();
            RGInput batch[2]={};
            batch[0].type=0;
            batch[0].m.x=dx;batch[0].m.y=dy;batch[0].m.flags=0xC001;
            batch[1].type=1;
            batch[1].k.key=(unsigned short)moveKey;
            batch[1].k.scan=scanOf(moveKey);
            batch[1].k.flags=0;
            if(SendInput(2,batch,sizeof(RGInput))<2)return false;
            heldMoveKey=moveKey;
            lastMouseAt=now;
            ++sentCount;
            return true;
        }
        if(now-lastMouseAt>=30){
            RGInput mv{};
            mv.type=0;mv.m.x=dx;mv.m.y=dy;mv.m.flags=0xC001;
            if(SendInput(1,&mv,sizeof(RGInput))<1){releaseMove();return false;}
            lastMouseAt=now;
            ++sentCount;
        }
        return true;
    }
};

struct InteractCmd {
    uint8_t kind; // 1=recordInteractAttempt, 2=ignoreInteract
    unsigned id;
    bool highVal;
    U64 atMs;
    U64 durMs;
};

struct WorkerCommands {
    static constexpr int kMaxIntCmd=16;
    uint64_t seq=0;
    bool configDirty=false;
    WalkerConfig cfgCopy{};
    bool needReload=false;
    bool needReset=false;
    bool needRecoverStall=false;
    bool needAckDodge=false;
    U64 ackDodgeAt=0;
    bool needExtendLoot=false;
    U64 extendLootAt=0;
    int expInput=0;
    U64 expInputAt=0;
    U64 expZone=0;
    InteractCmd intCmds[kMaxIntCmd]={};
    int nIntCmd=0;

    bool any()const{
        return configDirty||needReload||needReset||needRecoverStall||needAckDodge||
               needExtendLoot||expInput!=0||nIntCmd>0;
    }
    void clear(){
        configDirty=needReload=needReset=needRecoverStall=needAckDodge=needExtendLoot=false;
        expInput=0;nIntCmd=0;
    }
};

struct Walker final : PluginV6 {
    Logic b{};
    WalkerConfig cfg{};
    Hotkeys bind{};
    InputDriver input{};
    LootCursor lootCursor{};
    U64 lastPickerFrame=0;

    // Background scan/pathing worker & published immutable snapshot for render/input thread
    SRWLOCK_ABI lock{};
    PublishedFrame sharedFrame{};
    PublishedFrame view{};
    WorkerCommands cmd{};
    HANDLE workerThread=nullptr;
    HANDLE wakeEvent=nullptr;
    bool workerRunning=false;
    volatile int stopFlag=0;
    volatile int wantRunFlag=0;
    volatile int areaDirtyFlag=0;
    volatile U64 heartbeatMs=0;
    uint64_t publishSeq=0;
    uint64_t workerAckSeq=0;
    uint64_t sentExpCmdSeq=0;
    unsigned workerTicks=0;
    U64 workerLastMs=0;
    U64 lastAreaCounter=0;

    ImGuiContext* gui=nullptr;
    ImGuiContext* settingsGui=nullptr;
    ImGuiContext* overlayGui=nullptr;
    bool fallbackHudMoving=false;
    char dir[1400]={};

    // Host event subscriptions (EventsServiceAbi)
    uint64_t areaEventTok=0;
    uint64_t detachEventTok=0;
    volatile int detachedFlag=0;

    // capture: 0=none, 1=run key, 2=emergency stop, 3=dodge roll key, 4=interact key, 5=expedition key
    int capture=0;
    const char* note=nullptr;
    const char* holdReason=nullptr;

    // Toggle-to-run & Hold-to-run state
    bool armed=true,toggledOn=false,prevRunDown=false,released=true;
    bool second=false,live=false,runningNow=false;
    U64 nextCastAt=0,nextSecondaryAt=0,retreatStartedAt=0,nextDodgeAt=0,lastDodgeAt=0;
    U64 nextInteractAt=0,interactApproachAt=0,interactStartAt=0;
    int expPlaceStage=0;
    U64 expNextActAt=0,expApproachAt=0;
    U64 runStartedAt=0,lastLogicTick=0,progressAt=0,stamp=0,stampAt=0,settingsUntil=0;
    Cell anchor{},interactAnchor{},expAnchor{};
    unsigned hoverId=0,clickTarget=0;
    U64 clickTargetAt=0;
    U64 hoverAt=0;
    float hoverX=0,hoverY=0;
    unsigned interactApproachId=0;
    int lastNavGoalKind=GoalNone;
    static constexpr int kMaxSecTargets=32;
    unsigned secondaryCastIds[kMaxSecTargets]={};
    int secondaryCastHead=0;
    unsigned stallCount=0,dodgeCount=0,interactCount=0;

    Walker(){
        InitializeSRWLock(&lock);
    }

    BossRotation rotation{};
    unsigned pendingBoss=0;
    U64 pendingCastAt=0;
    int pendingSlot=-1,pendingCooldowns=0;
    void checkBossCast(U64 now){
        if(!pendingBoss||view.scannedAt<=pendingCastAt)return;
        if((view.lastAbilityStart>pendingCastAt&&view.lastAbilityStart<=pendingCastAt+750)||
           (pendingSlot>=0&&view.scannedAt<=pendingCastAt+750&&
            view.barSlots[pendingSlot].activeCooldowns>pendingCooldowns)){
            rotation.sent(pendingBoss);
        }else if(now<pendingCastAt+750)return;
        pendingBoss=0;
    }
    void clearCombatHistory(){
        rotation={};pendingBoss=0;
        for(int i=0;i<kMaxSecTargets;++i)secondaryCastIds[i]=0;
        secondaryCastHead=0;
    }
    bool hasSecondaryCastOn(unsigned id)const{
        if(!id)return false;
        for(int i=0;i<kMaxSecTargets;++i)if(secondaryCastIds[i]==id)return true;
        return false;
    }
    void markSecondaryCastOn(unsigned id){
        if(!id||hasSecondaryCastOn(id))return;
        secondaryCastIds[secondaryCastHead]=id;
        secondaryCastHead=(secondaryCastHead+1)%kMaxSecTargets;
    }
    bool canCastSecondaryOnTarget(U64 now)const{
        if(cfg.secondary<=0)return false;
        if(!view.isSkillSlotReady(cfg.secondarySlot))return false;
        if(now<nextSecondaryAt)return false;
        if(cfg.secondaryRareBossOnly){
            if(view.aimTier>1)return false; // Only Rare (1) or Unique/Boss (0) — never white/magic!
            if(!view.aimId||hasSecondaryCastOn(view.aimId))return false; // Cast once per target!
        }
        return true;
    }

    const char* GetName()const override {return "Walker";}

    void syncEntityScanFlags(){
        if(!b.h)return;
        bool wantWide=live&&(cfg.interactEnabled||cfg.mechEssence||cfg.mechExpedition||
                             cfg.mechBreach||cfg.mechRitual||cfg.mechDelirium||
                             cfg.mechAbyss||cfg.mechIncursion);
        if(b.sdkHasOverlay)b.h->overlay.set_include_sleeping_entities(this,wantWide?1:0);
        if(b.sdkHasEntityScanFlags)b.h->set_entity_scan_flags(this,wantWide?PSDK_SCAN_INCLUDE_SLEEPING:0u);
    }

    void applyLogicConfig(const WalkerConfig& c){
        b.radius=c.radius;
        b.look=(c.inputMode==MoveWasd)?low(c.look,18):c.look;
        b.navMode=c.navMode;
        b.endgameOnly=c.endgameOnly;
        b.kiteEnabled=c.kiteEnabled;
        b.kiteAlwaysStrafe=c.inputMode==MoveWasd&&c.kiteAlwaysStrafe;
        b.kiteRange=c.kiteRange;
        b.entangleLead=c.entangleLead;
        b.avoidGroundEffects=c.avoidGroundEffects;
        b.dodgeEnabled=c.dodgeEnabled;
        b.dodgeDamagePct=c.dodgeDamagePct;
        b.dodgeOnHazard=c.dodgeOnHazard;
        b.dodgeOnThreat=c.dodgeOnThreat;
        b.lootYieldEnabled=c.lootYieldEnabled;
        b.lootRange=c.lootRange;
        b.lootWaitMs=c.lootWaitMs;
        b.interactEnabled=c.interactEnabled;
        b.interactRange=c.interactRange;
        b.interactScreenRare=c.interactScreenRare;
        b.interactShrines=c.interactShrines;
        b.interactChests=c.interactChests;
        b.interactSpecial=c.interactSpecial;
        b.mechEssence=c.mechEssence;
        b.mechExpedition=c.mechExpedition;
        b.expeditionCharges=c.expeditionCharges;
        b.mechBreach=c.mechBreach;
        b.mechRitual=c.mechRitual;
        b.mechDelirium=c.mechDelirium;
        b.mechAbyss=c.mechAbyss;
        b.mechIncursion=c.mechIncursion;
    }

    void syncLogicConfig(){
        if(workerRunning){
            AcquireSRWLockExclusive(&lock);
            cmd.cfgCopy=cfg;
            cmd.configDirty=true;
            ++cmd.seq;
            ReleaseSRWLockExclusive(&lock);
            if(wakeEvent)SetEvent(wakeEvent);
            return;
        }
        applyLogicConfig(cfg);
    }

    void applyCommandsToLogic(const WorkerCommands& c){
        if(c.configDirty)applyLogicConfig(c.cfgCopy);
        if(c.needReload){
            b.reset();
            b.targets.load(dir);
            b.status=b.targets.altRadarLoaded?"Ready (AltRadar rules loaded)":"Ready (built-in & SDK room rules)";
        }else if(c.needReset){
            b.reset();
        }
        if(c.needAckDodge)b.acknowledgeDodge(c.ackDodgeAt);
        if(c.needExtendLoot)b.extendLootWindow(c.extendLootAt);
        if(c.needRecoverStall)b.recoverFromStall();
        if(c.expInput&&c.expZone==b.zone)b.expeditionInput(c.expInput,c.expInputAt);
        for(int i=0;i<c.nIntCmd;++i){
            const auto& ic=c.intCmds[i];
            if(ic.kind==1)b.recordInteractAttempt(ic.id,ic.atMs,ic.highVal);
            else if(ic.kind==2)b.ignoreInteract(ic.id,ic.atMs,ic.durMs);
        }
    }

    void publishCurrentFrame(U64 now){
        PublishedFrame out{};
        fillPublishedFrame(b,out,++publishSeq,workerAckSeq,now,workerTicks,workerLastMs);
        AcquireSRWLockExclusive(&lock);
        sharedFrame=out;
        ReleaseSRWLockExclusive(&lock);
    }

    void postReset(){
        if(workerRunning){
            AcquireSRWLockExclusive(&lock);
            cmd.needReset=true;
            ++cmd.seq;
            ReleaseSRWLockExclusive(&lock);
            if(wakeEvent)SetEvent(wakeEvent);
            return;
        }
        b.reset();
    }

    void postReload(){
        input.releaseAll();
        expPlaceStage=0;expNextActAt=0;expApproachAt=0;
        clearCombatHistory();
        if(workerRunning){
            AcquireSRWLockExclusive(&lock);
            cmd.cfgCopy=cfg;
            cmd.configDirty=true;
            cmd.needReload=true;
            ++cmd.seq;
            ReleaseSRWLockExclusive(&lock);
            if(wakeEvent)SetEvent(wakeEvent);
            return;
        }
        b.reset();
        applyLogicConfig(cfg);
        b.targets.load(dir);
        b.status=b.targets.altRadarLoaded?"Ready (AltRadar rules loaded)":"Ready (built-in & SDK room rules)";
        publishCurrentFrame(GetTickCount64());
    }

    void postAckDodge(U64 now){
        if(workerRunning){
            AcquireSRWLockExclusive(&lock);
            cmd.needAckDodge=true;
            cmd.ackDodgeAt=now;
            ++cmd.seq;
            ReleaseSRWLockExclusive(&lock);
            if(wakeEvent)SetEvent(wakeEvent);
            return;
        }
        b.acknowledgeDodge(now);
    }

    void postExtendLoot(U64 now){
        if(workerRunning){
            AcquireSRWLockExclusive(&lock);
            cmd.needExtendLoot=true;
            cmd.extendLootAt=now;
            ++cmd.seq;
            ReleaseSRWLockExclusive(&lock);
            if(wakeEvent)SetEvent(wakeEvent);
            return;
        }
        b.extendLootWindow(now);
    }

    void postInteractAttempt(unsigned id,U64 now,bool highVal){
        if(workerRunning){
            AcquireSRWLockExclusive(&lock);
            if(cmd.nIntCmd<WorkerCommands::kMaxIntCmd)
                cmd.intCmds[cmd.nIntCmd++]={1,id,highVal,now,0};
            ++cmd.seq;
            ReleaseSRWLockExclusive(&lock);
            if(wakeEvent)SetEvent(wakeEvent);
            return;
        }
        b.recordInteractAttempt(id,now,highVal);
    }

    void postInteractIgnore(unsigned id,U64 now,U64 durMs){
        if(workerRunning){
            AcquireSRWLockExclusive(&lock);
            if(cmd.nIntCmd<WorkerCommands::kMaxIntCmd)
                cmd.intCmds[cmd.nIntCmd++]={2,id,false,now,durMs};
            ++cmd.seq;
            ReleaseSRWLockExclusive(&lock);
            if(wakeEvent)SetEvent(wakeEvent);
            return;
        }
        b.ignoreInteract(id,now,durMs);
    }

    void postExpInput(int action,U64 now){
        if(workerRunning){
            AcquireSRWLockExclusive(&lock);
            cmd.expInput=action;cmd.expInputAt=now;cmd.expZone=view.snap.area_change_counter;
            sentExpCmdSeq=++cmd.seq;
            ReleaseSRWLockExclusive(&lock);
            if(wakeEvent)SetEvent(wakeEvent);
            return;
        }
        b.expeditionInput(action,now);
    }

    void postRecoverStall(){
        if(workerRunning){
            AcquireSRWLockExclusive(&lock);
            cmd.needRecoverStall=true;
            ++cmd.seq;
            ReleaseSRWLockExclusive(&lock);
            if(wakeEvent)SetEvent(wakeEvent);
            return;
        }
        b.recoverFromStall();
    }

    static DWORD workerThreadProc(void* param){
        auto* self=static_cast<Walker*>(param);
        if(self)self->workerLoop();
        return 0;
    }

    void workerLoop(){
        while(!__atomic_load_n(&stopFlag,__ATOMIC_ACQUIRE)){
            U64 now=GetTickCount64();
            U64 beat=__atomic_load_n(&heartbeatMs,__ATOMIC_ACQUIRE);
            bool wantRun=__atomic_load_n(&wantRunFlag,__ATOMIC_ACQUIRE)!=0;
            bool hasAreaDirty=__atomic_exchange_n(&areaDirtyFlag,0,__ATOMIC_ACQ_REL)!=0;

            WorkerCommands localCmd{};
            uint64_t cmdSeqNow=0;
            AcquireSRWLockExclusive(&lock);
            localCmd=cmd;
            cmdSeqNow=cmd.seq;
            cmd.clear();
            ReleaseSRWLockExclusive(&lock);

            bool hasWork=hasAreaDirty||localCmd.any();
            bool recentlyActive=(beat>0&&now>=beat&&now-beat<=500);
            if(!hasWork&&!recentlyActive){
                if(wakeEvent)WaitForSingleObject(wakeEvent,200u);
                else Sleep(20u);
                continue;
            }

            if(hasAreaDirty)b.areaDirty=true;
            applyCommandsToLogic(localCmd);
            workerAckSeq=cmdSeqNow;

            U64 t0=GetTickCount64();
            b.h->game.get_snapshot(&b.snap);
            if(b.inMap&&(b.areaDirty||b.zone!=b.snap.area_change_counter)){
                b.reset();
            }
            b.update(t0,wantRun);
            if(wantRun&&b.intent==1)b.trackAttackProgress(t0);
            else b.watchTargetId=0;
            U64 t1=GetTickCount64();

            ++workerTicks;
            workerLastMs=(t1>=t0)?(t1-t0):0;
            publishCurrentFrame(t1);

            DWORD sleepMs=wantRun?16u:80u;
            if(wakeEvent)WaitForSingleObject(wakeEvent,sleepMs);
            else Sleep(sleepMs);
        }
    }

    void startWorker(){
        if(workerRunning||!b.h||!live)return;
        __atomic_store_n(&stopFlag,0,__ATOMIC_RELEASE);
        __atomic_store_n(&heartbeatMs,GetTickCount64(),__ATOMIC_RELEASE);
        if(!wakeEvent)wakeEvent=CreateEventW(nullptr,0,0,nullptr);
        if(!wakeEvent)return;
        DWORD tid=0;
        workerThread=CreateThread(nullptr,0,workerThreadProc,this,0,&tid);
        if(workerThread){
            workerRunning=true;
            SetEvent(wakeEvent);
        }else{
            CloseHandle(wakeEvent);
            wakeEvent=nullptr;
        }
    }

    void stopWorker(){
        if(workerThread){
            __atomic_store_n(&stopFlag,1,__ATOMIC_RELEASE);
            if(wakeEvent)SetEvent(wakeEvent);
            WaitForSingleObject(workerThread,3000u);
            CloseHandle(workerThread);
            workerThread=nullptr;
        }
        if(wakeEvent){
            CloseHandle(wakeEvent);
            wakeEvent=nullptr;
        }
        workerRunning=false;
        AcquireSRWLockExclusive(&lock);
        WorkerCommands rem=cmd;
        workerAckSeq=cmd.seq;
        cmd.clear();
        ReleaseSRWLockExclusive(&lock);
        if(live&&b.h&&rem.any())applyCommandsToLogic(rem);
    }

    void disarm(const char* why=nullptr){
        input.releaseAll();
        armed=false;toggledOn=false;runningNow=false;second=false;progressAt=0;
        __atomic_store_n(&wantRunFlag,0,__ATOMIC_RELEASE);
        interactApproachId=0;interactApproachAt=0;interactStartAt=0;
        expPlaceStage=0;expNextActAt=0;expApproachAt=0;
        clearCombatHistory();
        nextCastAt=nextSecondaryAt=retreatStartedAt=nextInteractAt=0;
        holdReason=why;
    }

    void pauseTick(const char* why){
        hoverId=clickTarget=0;
        input.releaseAll();
        runningNow=false;
        __atomic_store_n(&wantRunFlag,0,__ATOMIC_RELEASE);
        progressAt=0;
        interactApproachId=0;interactApproachAt=0;interactStartAt=0;
        expPlaceStage=0;expApproachAt=0;
        holdReason=why;
    }

    static void onAreaChangeEvent(void* ud){
        auto* self=static_cast<Walker*>(ud);
        if(self)__atomic_store_n(&self->areaDirtyFlag,1,__ATOMIC_RELEASE);
    }
    static void onGameDetachedEvent(void* ud){
        auto* self=static_cast<Walker*>(ud);
        if(self)__atomic_store_n(&self->detachedFlag,1,__ATOMIC_RELEASE);
    }

    void subscribeEvents(){
        if(!b.h||!b.h->events.subscribe)return;
        if(!areaEventTok)areaEventTok=b.h->events.subscribe(PSDK_EVENT_AREA_CHANGE,onAreaChangeEvent,this);
        if(!detachEventTok)detachEventTok=b.h->events.subscribe(PSDK_EVENT_GAME_DETACHED,onGameDetachedEvent,this);
    }

    void unsubscribeEvents(){
        if(!b.h||!b.h->events.unsubscribe){areaEventTok=detachEventTok=0;return;}
        if(areaEventTok){b.h->events.unsubscribe(areaEventTok);areaEventTok=0;}
        if(detachEventTok){b.h->events.unsubscribe(detachEventTok);detachEventTok=0;}
    }

    void OnEnable(bool)override{
        if(gui)ImGui::SetCurrentContext(gui);
        if(!b.h)return;
        stopWorker();
        if(!b.route)b.route=(Route*)calloc(1,sizeof(Route));
        if(!b.route){holdReason="Unable to reserve path memory";return;}
        b.ensureMetaCache();
        b.detectCapabilities();
        bind.load(dir);
        cfg.load(dir);
        fallbackHudMoving=false;
        applyLogicConfig(cfg);
        capture=0;note=nullptr;holdReason=nullptr;
        lastPickerFrame=0;
        armed=true;toggledOn=false;prevRunDown=false;released=true;runningNow=false;
        live=true;lastLogicTick=stamp=stampAt=nextDodgeAt=lastDodgeAt=0;
        nextCastAt=nextSecondaryAt=retreatStartedAt=0;
        nextInteractAt=interactApproachAt=interactStartAt=0;interactApproachId=0;
        expPlaceStage=0;expNextActAt=0;expApproachAt=0;
        clearCombatHistory();
        __atomic_store_n(&detachedFlag,0,__ATOMIC_RELEASE);
        __atomic_store_n(&areaDirtyFlag,0,__ATOMIC_RELEASE);
        __atomic_store_n(&wantRunFlag,0,__ATOMIC_RELEASE);
        stallCount=dodgeCount=interactCount=0;
        workerTicks=0;workerLastMs=0;publishSeq=0;workerAckSeq=0;sentExpCmdSeq=0;lastAreaCounter=0;
        AcquireSRWLockExclusive(&lock);
        cmd=WorkerCommands{};
        sharedFrame=PublishedFrame{};
        ReleaseSRWLockExclusive(&lock);
        view=PublishedFrame{};
        subscribeEvents();
        postReload();
        syncEntityScanFlags();
        if(cfg.backgroundWorker)startWorker();
        b.logInfo("Walker 4.0.5 enabled");
    }

    void OnDisable()override{
        unsubscribeEvents();
        stopWorker();
        lootCursor.close();
        lastPickerFrame=0;
        input.releaseAll();
        bool wasLive=live;
        live=false;toggledOn=false;runningNow=false;
        __atomic_store_n(&wantRunFlag,0,__ATOMIC_RELEASE);
        syncEntityScanFlags();
        if(wasLive)SaveSettings();
        b.reset();
        b.freeMetaCache();
        free(b.route);b.route=nullptr;
    }

    ~Walker()override{OnDisable();}
    bool WantsOverlay()const override{return true;}

    void SaveSettings()override{
        if(!dir[0])return;
        cfg.save(dir);
        bind.save(dir);
    }

    bool rotationKeysValid()const{
        int primary='A'+cfg.primary;
        if(primary=='E'||primary=='R')return false;
        int dodge=cfg.dodgeEnabled?cfg.dodgeKey:0;
        int interact=cfg.interactEnabled?cfg.interactKey:0;
        return cfg.inputMode==MoveWasd?bind.validWasd('E','R',dodge,interact)
                                     :bind.valid('E','R','A'+cfg.move,dodge,interact);
    }

    bool validKeys()const{
        int p='A'+cfg.primary;
        int s=cfg.secondary?'A'+cfg.secondary-1:0;
        int d=cfg.dodgeEnabled?cfg.dodgeKey:0;
        int it=(cfg.interactEnabled&&cfg.interactKey>0)?cfg.interactKey:0;
        if(cfg.inputMode==MoveWasd)return bind.validWasd(p,s,d,it);
        return bind.valid(p,s,'A'+cfg.move,d,it);
    }

    static void beginCard(const char* id){
        const ImGuiStyle& s=ImGui::GetStyle();
        ImVec4 bg=s.Colors[ImGuiCol_ChildBg];
        if(bg.w<=0.f)bg={s.Colors[ImGuiCol_WindowBg].x,s.Colors[ImGuiCol_WindowBg].y,s.Colors[ImGuiCol_WindowBg].z,0.55f};
        ImGui::PushStyleColor(ImGuiCol_ChildBg,bg);
        ImGui::PushStyleColor(ImGuiCol_Border,s.Colors[ImGuiCol_TableBorderLight]);
        ImGui::BeginChild(id,{0.f,0.f},ImGuiChildFlags_Borders|ImGuiChildFlags_AutoResizeY|ImGuiChildFlags_AlwaysUseWindowPadding);
    }
    static void endCard(){
        ImGui::EndChild();
        ImGui::PopStyleColor(2);
    }

    void hotkeyPanel(){
        if(capture){
            int k=Hotkeys::pressed();
            if(k){
                if(k>0){
                    if((capture==3||capture==4||capture==5)&&k>=4&&k<=6){
                        note="Use a keyboard key for Dodge/Interact/Expedition (Mouse 3-5 are for Run/Stop).";
                    }else if(capture==5){
                        bool wasdConflict=(cfg.inputMode==MoveWasd)&&(k=='W'||k=='A'||k=='S'||k=='D');
                        if(wasdConflict||k==bind.run||k==bind.halt){
                            note="Expedition key conflicts with W/A/S/D or Run/Stop. Choose another.";
                        }else{
                            cfg.expeditionKey=k;
                            SaveSettings();
                            note="Expedition explosive key updated and saved.";
                        }
                    }else{
                        Hotkeys oldBind=bind;
                        int oldDodge=cfg.dodgeKey;
                        int oldInteract=cfg.interactKey;
                        if(capture==1)bind.run=k;
                        else if(capture==2)bind.halt=k;
                        else if(capture==3)cfg.dodgeKey=k;
                        else if(capture==4)cfg.interactKey=k;
                        if(!validKeys()){
                            bind=oldBind;cfg.dodgeKey=oldDodge;cfg.interactKey=oldInteract;
                            note="Key already used or conflicts with W/A/S/D. Choose another.";
                        }else{
                            SaveSettings();
                            note="Hotkey updated and saved.";
                        }
                    }
                }else note="Binding cancelled.";
                capture=0;
                input.releaseAll();
            }
        }
        char a[16]={},bkey[16]={},dkey[16]={};
        if(ImGui::Button(cfg.toggleMode?"Toggle to run###btnRun":"Hold to run###btnRun")){
            input.releaseAll();toggledOn=false;capture=1;note=nullptr;
        }
        ImGui::SameLine();ImGui::TextUnformatted(capture==1?"Press key...":Hotkeys::label(bind.run,a));
        ImGui::SameLine(0.f,16.f);
        if(ImGui::Button("Emergency stop###btnStop")){
            input.releaseAll();toggledOn=false;capture=2;note=nullptr;
        }
        ImGui::SameLine();ImGui::TextUnformatted(capture==2?"Press key...":Hotkeys::label(bind.halt,bkey));
        ImGui::SameLine(0.f,16.f);
        if(ImGui::Button("Dodge Roll key###btnDodge")){
            input.releaseAll();toggledOn=false;capture=3;note=nullptr;
        }
        ImGui::SameLine();ImGui::TextUnformatted(capture==3?"Press key...":Hotkeys::label(cfg.dodgeKey,dkey));

        if(ImGui::Button("Reset hotkeys###btnResetHk")){
            input.releaseAll();toggledOn=false;capture=0;bind=Hotkeys{};cfg.dodgeKey=0x20;cfg.interactKey=0;cfg.expeditionKey='V';SaveSettings();
            note="Defaults restored (Run: F8, Stop: F10, Dodge: Space, Interact: Left Click, Exp: V).";
        }
        ImGui::SameLine();
        if(ImGui::Button("Save settings###btnSave")){
            capture=0;
            note=!validKeys()?"Resolve duplicate bindings first.":
                ((cfg.save(dir)&&bind.save(dir))?"Settings & hotkeys saved.":"Could not write INI files.");
        }
        if(capture)ImGui::TextDisabled("F1-F12, A-Z, 0-9, Numpad, Space, Shift, `, CapsLock, or Mouse 3-5. Esc cancels.");
        else if(note)ImGui::TextColored({.38f,.91f,.75f,1},"%s",note);
    }

    void DrawSettings()override{
        if(!gui)return;
        ImGui::SetCurrentContext(gui);
        settingsGui=gui;
        settingsUntil=GetTickCount64()+200;

        ImGui::TextColored({.38f,.91f,.75f,1},"WALKER %s",version);
        ImGui::SameLine();
        ImVec4 stateCol=!armed?ImVec4(0.95f,0.35f,0.35f,1.f):
                         runningNow?ImVec4(0.32f,0.94f,0.55f,1.f):
                         holdReason?ImVec4(0.95f,0.72f,0.25f,1.f):
                         ImVec4(0.38f,0.86f,0.95f,1.f);
        ImGui::TextColored(stateCol,"  [%s]",
            !armed?"DISARMED":runningNow?"RUNNING":holdReason?"HOLDING STILL":(toggledOn?"TOGGLED ON":"STANDBY"));

        if(!b.h){ImGui::TextUnformatted("Incompatible host. POEFixer SDK v6 required.");return;}
        if(!live){ImGui::TextUnformatted("Enable the plugin first.");return;}

        PublishedFrame uiFrame{};
        AcquireSRWLockExclusive(&lock);
        uiFrame=sharedFrame;
        ReleaseSRWLockExclusive(&lock);

        // --- Status & Control Card ---
        beginCard("##walkerStatus");
        char runLbl[16]={},stopLbl[16]={};
        const char* runTxt=Hotkeys::label(bind.run,runLbl);
        const char* stopTxt=Hotkeys::label(bind.halt,stopLbl);
        if(!validKeys()){
            ImGui::TextColored({1,.45f,.35f,1},"Key binding conflict detected (check W/A/S/D, skills, Dodge & Interact).");
        }else{
            if(ImGui::Checkbox("Enable Walker###armed",&armed)){
                if(!armed)disarm("Disarmed in settings");
                else holdReason=nullptr;
            }
            if(cfg.toggleMode&&armed){
                ImGui::SameLine(0.f,16.f);
                if(ImGui::Button(toggledOn?"Stop running###btnToggleNow":"Start running###btnToggleNow")){
                    toggledOn=!toggledOn;
                    if(!toggledOn)input.releaseAll();
                }
            }
        }
        if(cfg.toggleMode){
            ImGui::TextDisabled("Press %s in game to toggle ON / OFF. %s disarms immediately.",runTxt,stopTxt);
        }else{
            ImGui::TextDisabled("Hold %s in game to run. Release to stop immediately. %s disarms.",runTxt,stopTxt);
        }
        ImGui::Text("Area: %s%s%s",
            uiFrame.areaName[0]?uiFrame.areaName:(uiFrame.area[0]?uiFrame.area:"Not in playable area"),
            uiFrame.area[0]?"  (":"", uiFrame.area[0]?uiFrame.area:"");
        if(uiFrame.area[0]){ImGui::SameLine(0.f,0.f);ImGui::TextUnformatted(")");}
        if(uiFrame.status)ImGui::Text("Status: %s",uiFrame.status);
        if(holdReason&&armed)ImGui::TextColored({1,.74f,.32f,1},"Paused: %s",holdReason);
        if(uiFrame.hasGoal)ImGui::Text("Goal: %s  (%d, %d)",uiFrame.goalLabel(),uiFrame.goal.x,uiFrame.goal.y);
        endCard();
        ImGui::Spacing();

        // --- Tier 1 & 4: Combat & Skills Card ---
        bool changed=false;
        bool workerToggled=false;
        beginCard("##walkerCombat");
        ImGui::TextColored({.38f,.91f,.75f,1},"Combat & Skills (close threats first, distant enemies after loot)");
        ImGui::Separator();
        const char* keys="A\0B\0C\0D\0E\0F\0G\0H\0I\0J\0K\0L\0M\0N\0O\0P\0Q\0R\0S\0T\0U\0V\0W\0X\0Y\0Z\0";
        const char* optKeys="Off\0A\0B\0C\0D\0E\0F\0G\0H\0I\0J\0K\0L\0M\0N\0O\0P\0Q\0R\0S\0T\0U\0V\0W\0X\0Y\0Z\0";
        const char* slotItems="Auto / None\0Slot 0\0Slot 1\0Slot 2\0Slot 3\0Slot 4\0Slot 5\0Slot 6\0Slot 7\0Slot 8\0Slot 9\0Slot 10\0Slot 11\0Slot 12\0";
        changed|=ImGui::Combo("Primary spell###primary",&cfg.primary,keys);
        changed|=ImGui::Combo("Second spell###secondary",&cfg.secondary,optKeys);
        if(cfg.secondary>0){
            changed|=ImGui::Checkbox("Cast second spell once on Rare / Unique / Boss only (e.g. Thrashing Vines)###secRare",&cfg.secondaryRareBossOnly);
        }
        if(cfg.inputMode==MoveClickToMove){
            changed|=ImGui::Combo("Move only###move",&cfg.move,keys);
        }else{
            ImGui::TextDisabled("Movement keys: W / A / S / D (do not bind skills or hotkeys to W/A/S/D)");
        }
        if(ImGui::Checkbox("Boss rotation (recognized bosses)###bossRotation",&cfg.bossRotation)){
            rotation={};pendingBoss=0;
            changed=true;
        }
        if(cfg.bossRotation){
            ImGui::TextDisabled("Vulnerability (E) once, then repeat Thrashing Vines (R) + 3x Entangle (%c).",'A'+cfg.primary);
            if(!rotationKeysValid())ImGui::TextColored({1,.45f,.35f,1},"Rotation inactive. Free E and R from primary and control bindings.");
        }
        int pSlotUi=cfg.primarySlot+1;
        if(ImGui::Combo("Primary bar slot (cooldown check)###pslot",&pSlotUi,slotItems)){cfg.primarySlot=pSlotUi-1;changed=true;}
        if(cfg.secondary>0){
            int sSlotUi=cfg.secondarySlot+1;
            if(ImGui::Combo("Second bar slot (cooldown check)###sslot",&sSlotUi,slotItems)){cfg.secondarySlot=sSlotUi-1;changed=true;}
        }
        changed|=ImGui::SliderInt("Combat range###radius",&cfg.radius,12,140,"%d cells");
        changed|=ImGui::SliderInt("Cast interval###delay",&cfg.delay,80,2500,"%d ms");
        changed|=ImGui::SliderInt("Key hold duration###holdMs",&cfg.castHoldMs,16,120,"%d ms");
        changed|=ImGui::Checkbox("Wait for cast animation (SDK ActorAction)###waitCast",&cfg.waitForCast);
        endCard();
        ImGui::Spacing();

        // --- Tier 0: Kiting, Entangle, Ground Effects & Dodge Roll Card ---
        beginCard("##walkerEvasion");
        ImGui::TextColored({.38f,.91f,.75f,1},"Tier 0: Safety, Kiting, Entangle, Ground Effects & Dodge Roll");
        ImGui::Separator();
        changed|=ImGui::Checkbox("Retreat from close enemies###kite",&cfg.kiteEnabled);
        if(cfg.kiteEnabled){
            changed|=ImGui::SliderInt("Kiting spacing###kiteRange",&cfg.kiteRange,12,70,"%d cells");
            if(cfg.inputMode==MoveWasd)changed|=ImGui::Checkbox("Keep strafing/orbiting in combat (even at safe range)###alwaysStrafe",&cfg.kiteAlwaysStrafe);
        }
        if(cfg.inputMode==MoveWasd){
            changed|=ImGui::Checkbox("Continuous cast while moving (Hold skill + WASD - best for Entangle)###contCast",&cfg.continuousCast);
        }
        changed|=ImGui::Checkbox("Lead moving enemies (Entangle / ground AoE prediction)###entLead",&cfg.entangleLead);
        changed|=ImGui::Checkbox("Avoid Ground Effects & Delirium Bombs (SDK GroundEffect)###groundFx",&cfg.avoidGroundEffects);
        ImGui::Separator();
        changed|=ImGui::Checkbox("Auto Dodge Roll to avoid damage###dodge",&cfg.dodgeEnabled);
        if(cfg.dodgeEnabled){
            changed|=ImGui::SliderInt("Dodge cooldown###dodgeCd",&cfg.dodgeCooldownMs,500,5000,"%d ms");
            changed|=ImGui::SliderInt("HP+ES burst damage trigger###dodgeDmg",&cfg.dodgeDamagePct,3,50,"%d%%");
            changed|=ImGui::Checkbox("Dodge out of Ground Effects###dodgeHz",&cfg.dodgeOnHazard);
            ImGui::SameLine();
            changed|=ImGui::Checkbox("Evade aimed attacks, slams and swarms###dodgeThr",&cfg.dodgeOnThreat);
        }
        endCard();
        ImGui::Spacing();

        // --- Tier 3: Looting (Pick My Loot) Card ---
        beginCard("##walkerLoot");
        ImGui::TextColored({.38f,.91f,.75f,1},"Pick My Loot compatibility");
        ImGui::Separator();
        changed|=ImGui::Checkbox("Pause Walker for Pick My Loot###lootYield",&cfg.lootYieldEnabled);
        if(cfg.lootYieldEnabled){
            ImGui::TextDisabled("Cursor channel: %s",lootCursor.linked()?"connected":"not detected");
            changed|=ImGui::SliderInt("Loot detection range###lootRange",&cfg.lootRange,15,80,"%d cells");
            changed|=ImGui::SliderInt("Loot pickup wait window###lootWait",&cfg.lootWaitMs,200,2500,"%d ms");
            ImGui::TextDisabled("Active pickups override the timer. Ignored drops time out.");
        }
        endCard();
        ImGui::Spacing();

        // --- Tier 2 & 5: Auto-Interact Card (Shrines, Supplies, Chests, Effigies) ---
        beginCard("##walkerInteract");
        ImGui::TextColored({.38f,.91f,.75f,1},"Auto-Interact (Shrines within 35 cells, Supplies, Chests and Effigies)");
        ImGui::Separator();
        changed|=ImGui::Checkbox("Auto-interact with nearby objects when in range###interactOn",&cfg.interactEnabled);
        changed|=ImGui::SliderInt("Interact range###interactRange",&cfg.interactRange,10,150,"%d cells");
        changed|=ImGui::Checkbox("Include distant encounters, valuable chests, Supplies and Shrines (up to 150 cells)###intScreenRare",&cfg.interactScreenRare);
        if(cfg.interactEnabled){
            changed|=ImGui::Checkbox("Shrines###intShrine",&cfg.interactShrines);
            ImGui::SameLine(0.f,16.f);
            changed|=ImGui::Checkbox("Chests, Strongboxes & Supplies###intChest",&cfg.interactChests);
            ImGui::SameLine(0.f,16.f);
            changed|=ImGui::Checkbox("Effigies & Wisps###intSpec",&cfg.interactSpecial);
            char ikey[16]={};
            if(ImGui::Button("Interact action###btnInteract")){
                input.releaseAll();toggledOn=false;capture=4;note=nullptr;
            }
            ImGui::SameLine();
            ImGui::TextUnformatted(capture==4?"Press key...":Hotkeys::label(cfg.interactKey,ikey));
            if(cfg.interactKey!=0){
                ImGui::SameLine(0.f,12.f);
                if(ImGui::Button("Use Left Click###btnIntLmb")){
                    cfg.interactKey=0;capture=0;changed=true;
                    note="Interact action reset to Left Click.";
                }
            }
        }
        endCard();
        ImGui::Spacing();

        // --- Tier 2 & 6: Endgame Mechanics Card ---
        beginCard("##walkerMechanics");
        ImGui::TextColored({.38f,.91f,.75f,1},"Endgame Mechanics (Delirium, Breach, Abyss, Essence, Ritual, Expedition)");
        ImGui::Separator();
        changed|=ImGui::Checkbox("Essences (click monoliths & imprisoned rares)###mechEss",&cfg.mechEssence);
        changed|=ImGui::Checkbox("Expedition (auto-place optimal charges & detonate)###mechExp",&cfg.mechExpedition);
        if(cfg.mechExpedition){
            changed|=ImGui::SliderInt("Expedition charges###expCharges",&cfg.expeditionCharges,1,10,"%d charges");
            char ekey[16]={};
            if(ImGui::Button("Expedition explosive key###btnExpKey")){
                input.releaseAll();toggledOn=false;capture=5;note=nullptr;
            }
            ImGui::SameLine();
            ImGui::TextUnformatted(capture==5?"Press key...":Hotkeys::label(cfg.expeditionKey,ekey));
        }
        changed|=ImGui::Checkbox("Breach (stand on starter, fight waves & open Clasped Hands)###mechBreach",&cfg.mechBreach);
        ImGui::SameLine(0.f,16.f);
        changed|=ImGui::Checkbox("Ritual (activate Altars)###mechRitual",&cfg.mechRitual);
        changed|=ImGui::Checkbox("Delirium (stand on Mirrors to activate)###mechDelirium",&cfg.mechDelirium);
        ImGui::SameLine(0.f,16.f);
        changed|=ImGui::Checkbox("Abyss (trigger cracks & Troves)###mechAbyss",&cfg.mechAbyss);
        changed|=ImGui::Checkbox("Incursion / Vaal Temple devices###mechIncursion",&cfg.mechIncursion);
        endCard();
        ImGui::Spacing();

        // --- Navigation Card ---
        beginCard("##walkerNav");
        ImGui::TextColored({.38f,.91f,.75f,1},"Navigation");
        ImGui::Separator();
        int actMode=cfg.toggleMode?0:1;
        if(ImGui::Combo("Run activation###actMode",&actMode,"Toggle to run (press once)\0Hold to run\0")){
            cfg.toggleMode=(actMode==0);
            toggledOn=false;
            input.releaseAll();
            changed=true;
        }
        const char* inputModes="WASD (W / A / S / D)\0Click to Move (Mouse + Move key)\0";
        if(ImGui::Combo("In-game input method###inputMode",&cfg.inputMode,inputModes)){
            input.releaseAll();
            changed=true;
        }
        const char* modes="Auto (Full map content before boss)\0Boss Rush Only\0Clear Monsters\0Combat Assist Only\0";
        changed|=ImGui::Combo("Navigation mode###navMode",&cfg.navMode,modes);
        if(cfg.navMode==NavAuto)ImGui::TextDisabled("Explores the map, completes encounters and clears packs before heading to the boss.");
        changed|=ImGui::SliderInt("Path look ahead###look",&cfg.look,8,48,"%d cells");
        changed|=ImGui::Checkbox("Restrict to endgame maps only (Map*)###endgameOnly",&cfg.endgameOnly);
        if(ImGui::Checkbox("Background scan worker thread (offload scanning & A* from render FPS)###bgWorker",&cfg.backgroundWorker)){
            changed=true;
            workerToggled=true;
        }
        if(ImGui::Button("Reload rules & reset route###reload")){postReload();}
        endCard();
        ImGui::Spacing();

        // --- Hotkeys & Overlay Card ---
        beginCard("##walkerHotkeys");
        ImGui::TextColored({.38f,.91f,.75f,1},"Hotkeys & Overlay");
        ImGui::Separator();
        hotkeyPanel();
        ImGui::Separator();
        changed|=ImGui::Checkbox("Target crosshair & hazard rings###preview",&cfg.preview);
        ImGui::SameLine();
        changed|=ImGui::Checkbox("Show cell range rings (Combat / Kite / Interact / Loot)###showRanges",&cfg.showRanges);
        changed|=ImGui::Checkbox("Route on map###mapRoute",&cfg.mapRoute);
        ImGui::SameLine();
        changed|=ImGui::Checkbox("Compact status HUD###showHud",&cfg.showHud);
        if(cfg.showHud)ImGui::TextDisabled("Drag the grip or status text. Unlock the HUD in the gear menu.");
        endCard();
        ImGui::Spacing();

        // --- Diagnostics Card ---
        if(ImGui::CollapsingHeader("Diagnostics & SDK Telemetry###diag")){
            beginCard("##walkerDiag");
            char castCh=input.heldCastKey?(char)input.heldCastKey:'-';
            const char* tierTxt=(uiFrame.aimTier==0)?"Boss":(uiFrame.aimTier==1)?"Rare / Unique":(uiFrame.aimTier==2)?"Magic":"Normal";
            ImGui::Text("Mode: %s / %s  WASD=[%s]  heldCast=[%c]  sent=%u  dodges=%u  interacts=%u  stalls=%u",
                cfg.toggleMode?"Toggle":"Hold",
                cfg.inputMode==MoveWasd?"WASD":"Click-to-Move",
                input.heldWasdMask?InputDriver::wasdLabel(input.heldWasdMask):"-",
                castCh,input.sentCount,dodgeCount,interactCount,stallCount);
            ImGui::Text("Perf: Worker=%s (%u ticks, %llums)  MetaCache=%u hits/%u misses  Proj=%s (%u local/%u ABI)",
                workerRunning?"ON":"sync",uiFrame.workerTicks,(unsigned long long)uiFrame.workerLastMs,
                uiFrame.metaCacheHits,uiFrame.metaCacheMisses,
                uiFrame.localProjMode==1?"Matrix(vM)":(uiFrame.localProjMode==2?"Matrix(Mv)":"ABI"),
                uiFrame.localProjCalls,uiFrame.abiProjCalls);
            ImGui::Text("Priority: focus=%s  loot=%d (picked=%u, yield=%s)  nearbyInt=%d  exp=%d/%d  densePack=%d",
                uiFrame.intent==1?tierTxt:"-",
                uiFrame.nearbyLootCount,uiFrame.lootPickedCount,uiFrame.lootWaitActive?"YES":"no",
                uiFrame.nInteract,uiFrame.expPlanPlaced,uiFrame.expPlanCount,uiFrame.densePackCount);
            if(uiFrame.guards.suppressed)ImGui::TextDisabled("Auto-interact paused near a portal or checkpoint");
            ImGui::Text("Evasion: hazards=%d (inHazard=%s)  kite=%s  threat=%s  burst=%d%%",
                uiFrame.nHazard,uiFrame.inHazard?"YES":"no",
                uiFrame.needKite?"RETREAT":(uiFrame.combatStrafe?"STRAFE":"no"),
                uiFrame.incomingThreat?"YES":"no",uiFrame.damageBurstPct);
            ImGui::Text("SDK v6 Services: Rooms=%s  GroundEffect=%s  ActorAction=%s  Pathfinding=%s  HeightGrid=%s",
                uiFrame.sdkHasRooms?"ON":"off",uiFrame.sdkHasGroundEffect?"ON":"off",
                uiFrame.sdkHasActorAction?"ON":"off",uiFrame.sdkHasPathfinding?"ON":"off",
                uiFrame.sdkHasHeightGrid?"ON":"off");
            ImGui::Text("SDK Guards: HostAuto=%s (%s)  UiFind=%s  InfoWindow=%s  WideScan=%s",
                uiFrame.sdkHasHostAuto?"ON":"off",uiFrame.hostAutoActive?"ACTIVE":"idle",
                uiFrame.sdkHasUiFind?"ON":"off",uiFrame.sdkHasInfoWindow?"ON":"off",
                (uiFrame.sdkHasOverlay||uiFrame.sdkHasEntityScanFlags)?"ON":"off");
            ImGui::Text("Rules: AltRadar=%d tiles  RoomRules=%d  |  AreaRooms=%d (%d boss)  Tiles=%d (%d boss)",
                uiFrame.targetsCount,uiFrame.targetsRoomCount,uiFrame.roomsTotal,uiFrame.roomsMatched,uiFrame.tiles,uiFrame.matched);
            ImGui::Text("Player: grid=(%d,%d)  anim=%d  casting=%s  moving=%s  pathNodes=%d  barSkills=%d",
                uiFrame.player.x,uiFrame.player.y,uiFrame.playerAnimId,
                uiFrame.playerUsingAbility?"yes":"no",uiFrame.playerMoving?"yes":"no",
                uiFrame.gamePathNodes,uiFrame.barSkillCount);
            ImGui::Text("Route: state=%d  mode=%s  nodes=%d",
                uiFrame.routeState,
                uiFrame.routeCoarseMode?"2x2-coarse":"1x1-fine",
                uiFrame.routePathCount);
            if(uiFrame.nHazard>0){
                ImGui::Separator();
                ImGui::TextDisabled("Active Hazards:");
                for(int i=0;i<low(uiFrame.nHazard,6);++i){
                    ImGui::Text("  %s at (%d,%d) r=%.0f",uiFrame.hazards[i].type,
                        uiFrame.hazards[i].p.x,uiFrame.hazards[i].p.y,uiFrame.hazards[i].radius);
                }
            }
            if(uiFrame.barSkillCount>0){
                ImGui::Separator();
                ImGui::TextDisabled("Skill Bar Slots:");
                for(int i=0;i<16;++i){
                    if(!uiFrame.barSlots[i].valid)continue;
                    ImGui::Text("  Slot %d: %s  [%s]",i,
                        uiFrame.barSlots[i].name[0]?uiFrame.barSlots[i].name:"(unnamed)",
                        uiFrame.isSkillSlotReady(i)?"ready":"cooldown/unusable");
                }
            }
            if(uiFrame.nProbes>0){
                ImGui::Separator();
                ImGui::TextDisabled("Nearby Targetable / Icon Objects (<=55c):");
                for(int i=0;i<uiFrame.nProbes;++i){
                    const auto& pr=uiFrame.probes[i];
                    ImGui::Text("  %dc t=%d sub=%d st=%d r=%d [%s%s%s] %s%s%s",
                        pr.distCells,pr.type,pr.subtype,pr.state,pr.rarity,
                        pr.hasChest?"C":"",pr.hasIcon?"I":"",pr.hasTgt?"T":"",
                        pr.pathTail[0]?pr.pathTail:"(no path)",
                        pr.iconTail[0]?"  icon=":"",pr.iconTail[0]?pr.iconTail:"");
                    if(pr.decision)ImGui::TextDisabled("    #%u  %s",pr.id,pr.decision);
                }
            }
            endCard();
        }

        if(changed){
            cfg.clamp();
            if(workerToggled){
                if(cfg.backgroundWorker)startWorker();
                else stopWorker();
            }
            syncLogicConfig();
            syncEntityScanFlags();
            SaveSettings();
        }
    }

    bool handleBossRotation(const SnapshotAbi& snap,U64 now,bool keepWasd){
        if(!cfg.bossRotation||view.aimTier!=0||!view.aimId||!rotationKeysValid())return false;
        // Own casting even between pulses so the normal held primary cannot interrupt.
        input.releaseCast();
        if(pendingBoss||input.pulsedKey||input.pulsedMouseBtn||now<nextCastAt)return true;
        if(view.actionValid&&view.playerUsingAbility)return true;
        if(cfg.waitForCast&&view.playerUsingAbility&&now<nextCastAt+250)return true;

        int primary='A'+cfg.primary;
        int key=rotation.keyFor(view.aimId,primary);
        int slot=key==primary?cfg.primarySlot:
                 (cfg.secondary==key-'A'+1?cfg.secondarySlot:-1);
        if(slot<0){
            for(int i=0;i<16;i++){
                const auto& bar=view.barSlots[i];
                if(!bar.valid)continue;
                if((key=='E'&&containsCI(bar.name,"vulnerability"))||
                   (key=='R'&&containsCI(bar.name,"thrashing")&&containsCI(bar.name,"vine"))||
                   (key==primary&&containsCI(bar.name,"entangle"))){slot=i;break;}
            }
        }
        if(!view.isSkillSlotReady(slot))return true;
        float x=key==primary?view.aimX:view.targetX;
        float y=key==primary?view.aimY:view.targetY;
        if(input.castSkill(snap,x,y,key,cfg.castHoldMs,now,keepWasd)){
            if(view.actionValid||(slot>=0&&view.barSlots[slot].valid&&view.barSlots[slot].cooldownMs>0)){
                pendingBoss=view.aimId;pendingSlot=slot;pendingCastAt=now;
                pendingCooldowns=slot>=0?view.barSlots[slot].activeCooldowns:0;
            }else rotation.sent(view.aimId); // older hosts without ActorAction
            nextCastAt=now+(U64)cfg.delay;
        }
        return true;
    }

    int chooseCastKey(U64 now,bool& isSecondaryOut){
        isSecondaryOut=false;
        bool pReady=view.isSkillSlotReady(cfg.primarySlot);
        bool sCan=canCastSecondaryOnTarget(now);
        if(sCan&&(cfg.secondaryRareBossOnly||second)){
            isSecondaryOut=true;
            return 'A'+cfg.secondary-1;
        }
        if(pReady)return 'A'+cfg.primary;
        if(sCan){
            isSecondaryOut=true;
            return 'A'+cfg.secondary-1;
        }
        return 0;
    }

    void tick(U64 now,SnapshotAbi& liveSnap){
        // Always service timed key releases first so no key is ever left stuck down!
        input.service(now);

        if(__atomic_exchange_n(&detachedFlag,0,__ATOMIC_ACQ_REL)){
            toggledOn=false;
            input.releaseAll();
            __atomic_store_n(&wantRunFlag,0,__ATOMIC_RELEASE);
            postReset();
            expPlaceStage=0;expNextActAt=0;expApproachAt=0;
            clearCombatHistory();
            holdReason="Game detached";
            return;
        }

        if(armed&&keyDown(bind.halt)){
            disarm("Disarmed by emergency stop");
            return;
        }
        if(!b.h||!live)return;

        b.h->game.get_snapshot(&liveSnap);
        bool pickerBusy=cfg.lootYieldEnabled&&lootCursor.shouldYield(now);

        // Area change: release held keys & reset local timers immediately, NEVER disarm Walker!
        bool areaFlag=__atomic_load_n(&areaDirtyFlag,__ATOMIC_ACQUIRE)!=0;
        bool areaChanged=areaFlag||(lastAreaCounter!=0&&liveSnap.area_change_counter!=lastAreaCounter);
        if(areaChanged){
            input.releaseAll();
            hoverId=clickTarget=0;
            expPlaceStage=0;expNextActAt=0;expApproachAt=0;
            clearCombatHistory();
            progressAt=0;
            interactApproachId=0;interactApproachAt=0;interactStartAt=0;
        }
        lastAreaCounter=liveSnap.area_change_counter;

        bool runDown=keyDown(bind.run);

        // Handle menu visibility cleanly for BOTH overlay menu and Separate Menu Window (366+).
        bool separateMenu=(settingsGui!=nullptr&&overlayGui!=nullptr&&settingsGui!=overlayGui);
        bool overlayMenuBlocking=!separateMenu&&(now<settingsUntil||b.h->game.is_menu_visible()!=0);
        if(capture||overlayMenuBlocking){
            prevRunDown=runDown;
            released=false;
            pauseTick(capture?"Capturing hotkey":"Menu open");
            return;
        }

        // Edge-triggered Toggle-to-run (only toggles when armed and game is focused).
        if(cfg.toggleMode){
            if(armed&&focused(liveSnap)&&runDown&&!prevRunDown){
                toggledOn=!toggledOn;
                if(!toggledOn){
                    input.releaseAll();
                    second=false;
                    progressAt=0;
                    interactApproachId=0;interactApproachAt=0;interactStartAt=0;
                    expPlaceStage=0;expApproachAt=0;
                }
            }
            prevRunDown=runDown;
        }else{
            prevRunDown=runDown;
            if(!runDown){
                released=true;
                second=false;
                progressAt=0;
                interactApproachId=0;interactApproachAt=0;interactStartAt=0;
                expPlaceStage=0;expApproachAt=0;
                input.releaseCast();
                input.releaseMove();
            }
        }

        if(!armed){
            toggledOn=false;
            input.releaseAll();
            runningNow=false;
            __atomic_store_n(&wantRunFlag,0,__ATOMIC_RELEASE);
            return;
        }

        if(!validKeys()){
            pauseTick(cfg.inputMode==MoveWasd?"Key conflicts with W/A/S/D or duplicate":"Duplicate key bindings");
            return;
        }

        if(stamp!=liveSnap.last_update_time){stamp=liveSnap.last_update_time;stampAt=now;}
        if(stamp&&now-stampAt>1500){
            pauseTick("Waiting for game snapshot");
            return;
        }

        bool wantRun=cfg.toggleMode?toggledOn:(runDown&&released);
        // While the picker owns input, keep telemetry fresh but do not count
        // the pause toward the attack watchdog or consume new loot waits.
        bool drive=wantRun&&!pickerBusy;

        if(workerRunning){
            __atomic_store_n(&heartbeatMs,now,__ATOMIC_RELEASE);
            int prevWant=__atomic_exchange_n(&wantRunFlag,drive?1:0,__ATOMIC_ACQ_REL);
            if((drive&&!prevWant)||areaChanged){
                if(wakeEvent)SetEvent(wakeEvent);
            }
            AcquireSRWLockExclusive(&lock);
            view=sharedFrame;
            ReleaseSRWLockExclusive(&lock);
            if(view.seq==0||(liveSnap.area_change_counter!=0&&view.snap.area_change_counter!=liveSnap.area_change_counter)){
                if(wakeEvent)SetEvent(wakeEvent);
                input.releaseAll();
                runningNow=false;
                holdReason="Updating area";
                return;
            }
        }else{
            // Synchronous fallback when background worker is disabled:
            if(__atomic_exchange_n(&areaDirtyFlag,0,__ATOMIC_ACQ_REL))b.areaDirty=true;
            b.snap=liveSnap;
            if(b.inMap&&(b.areaDirty||b.zone!=b.snap.area_change_counter)){
                b.reset();
            }
            U64 cadence=wantRun?24:100;
            if(!lastLogicTick||(drive&&lastPickerFrame)||(now>=lastLogicTick&&now-lastLogicTick>=cadence)){
                lastLogicTick=now;
                b.update(now,drive);
                if(drive&&b.intent==1)b.trackAttackProgress(now);
                else b.watchTargetId=0;
            }
            fillPublishedFrame(b,view,++publishSeq,workerAckSeq,now,0,0);
            AcquireSRWLockExclusive(&lock);
            sharedFrame=view;
            ReleaseSRWLockExclusive(&lock);
        }

        // Auto-stop toggle safely on town/hideout or player death so it never runs unexpectedly!
        if(cfg.toggleMode&&toggledOn&&
           (liveSnap.is_town||liveSnap.is_hideout||liveSnap.vitals.is_town_or_hideout||
            liveSnap.vitals.current_hp<=0||view.deathScreenOpen)){
            toggledOn=false;
            wantRun=false;
            __atomic_store_n(&wantRunFlag,0,__ATOMIC_RELEASE);
            input.releaseAll();
        }

        if(wantRun&&view.active()&&(!view.scannedAt||now>view.scannedAt+250)){
            pauseTick("Waiting for fresh scan");
            return;
        }
        checkBossCast(now);
        if(pendingBoss&&view.intent==1&&view.aimId!=pendingBoss)pendingBoss=0;
        // Sample on the input thread, including between worker scans. This
        // must precede dodge, casts, mouse handling and every movement path.
        if(wantRun&&(pickerBusy||(cfg.lootYieldEnabled&&lootCursor.shouldYield(GetTickCount64())))){
            lastPickerFrame=now;
            pauseTick("Pick My Loot has the cursor");
            return;
        }
        if(lastPickerFrame){
            // Drop any aim/approach decision made before the loot handoff.
            if(wantRun&&view.intent&&view.scannedAt<=lastPickerFrame){
                pauseTick("Refreshing after pickup");
                return;
            }
            lastPickerFrame=0;
        }

        if(view.hostAutoActive){
            pauseTick("POEFixer automation active");
            return;
        }
        if(!view.active()){
            pauseTick(view.status);
            return;
        }
        if(!focused(liveSnap)){
            pauseTick("Game window not focused");
            return;
        }
        bool recentSynthLmb=(input.lastMouseReleaseAt>0&&now>=input.lastMouseReleaseAt&&now-input.lastMouseReleaseAt<35);
        if(userInputBusy(bind,cfg.dodgeEnabled?cfg.dodgeKey:0,cfg.interactEnabled?cfg.interactKey:0,input.pulsedMouseBtn,recentSynthLmb)){
            // If Pick My Loot (or the player) Left-Clicks while visible ground loot is nearby,
            // extend the Loot Yield window so Walker does not steal the mouse on the next frame!
            if(cfg.lootYieldEnabled&&view.nearbyLootCount>0&&input.pulsedMouseBtn==0&&!recentSynthLmb&&keyDown(0x01)){
                postExtendLoot(now);
            }
            pauseTick("User input / modifier held");
            return;
        }

        holdReason=nullptr;

        if(!wantRun){
            input.releaseAll();
            runningNow=false;
            return;
        }

        if(!runningNow){
            runStartedAt=now;
            retreatStartedAt=0;
        }
        runningNow=true;
        if(view.intent!=1||!view.needKite)retreatStartedAt=0;
        float ox=view.hasPlayerScreen?view.playerScreenX:liveSnap.screen_width*0.5f;
        float oy=view.hasPlayerScreen?view.playerScreenY:liveSnap.screen_height*0.47f;

        if(view.intent!=3||view.interactId!=hoverId||now>hoverAt+300)hoverId=0;
        if(view.intent!=3||view.interactId!=clickTarget)clickTarget=0;
        if(view.intent==4){
            input.releaseAll();
            progressAt=0;
            interactApproachId=0;interactApproachAt=0;interactStartAt=0;
            expPlaceStage=0;expApproachAt=0;
            return;
        }

        // Let the roll start before another cast or movement command redirects it.
        // Key releases, focus checks, loot handoff and manual stops still run above.
        if(cfg.navMode!=NavCombatOnly&&lastDodgeAt&&now-lastDodgeAt<180)return;
        if(cfg.navMode!=NavCombatOnly&&cfg.dodgeEnabled&&view.shouldDodge&&view.hasKiteAim&&
           now>=nextDodgeAt&&view.scannedAt>=runStartedAt&&now<=view.scannedAt+100&&
           fabsf(liveSnap.player.grid_x-view.player.x)<=4.f&&fabsf(liveSnap.player.grid_y-view.player.y)<=4.f){
            if(input.dodgeRoll(liveSnap,cfg.inputMode,ox,oy,view.kiteAimX,view.kiteAimY,cfg.dodgeKey,now)){
                pendingBoss=0; // dodge can interrupt a cast and also starts an ability
                nextDodgeAt=now+(U64)cfg.dodgeCooldownMs;
                lastDodgeAt=now;progressAt=0;hoverId=clickTarget=0;
                ++dodgeCount;
                postAckDodge(now);
                return;
            }
        }

        // --- Priority 1: Walker Combat (Attack nearby Monsters first, Entangle + Rare/Boss Thrashing Vines) ---
        if(view.intent==1){
            progressAt=0;
            interactApproachId=0;interactApproachAt=0;interactStartAt=0;
            expPlaceStage=0;expApproachAt=0;
            bool shouldEvadeOrKite=cfg.navMode!=NavCombatOnly&&(view.inHazard||view.needKite||view.combatStrafe)&&view.hasKiteAim;

            if(cfg.navMode==NavCombatOnly)input.releaseMove();
            if(cfg.inputMode==MoveWasd){
                if(shouldEvadeOrKite){
                    input.walkWasd(ox,oy,view.kiteAimX,view.kiteAimY,now,true,view.inHazard);
                }else{
                    input.releaseWasd();
                }

                if(handleBossRotation(liveSnap,now,true))return;
                if(cfg.continuousCast){
                    if(input.pulsedKey)return;
                    if(canCastSecondaryOnTarget(now)){
                        if(input.castSkill(liveSnap,view.aimX,view.aimY,'A'+cfg.secondary-1,cfg.castHoldMs,now,true)){
                            markSecondaryCastOn(view.aimId);
                            nextSecondaryAt=now+(cfg.secondaryRareBossOnly?600ULL:(U64)high(cfg.delay*3,1200));
                        }
                        return;
                    }
                    bool pReady=view.isSkillSlotReady(cfg.primarySlot);
                    bool sFallback=(!cfg.secondaryRareBossOnly&&cfg.secondary>0&&view.isSkillSlotReady(cfg.secondarySlot));
                    int holdKey=pReady?('A'+cfg.primary):(sFallback?('A'+cfg.secondary-1):0);
                    if(holdKey){
                        input.holdCastAt(liveSnap,view.aimX,view.aimY,holdKey,now);
                    }else{
                        input.releaseCast();
                    }
                    return;
                }

                input.releaseCast();
                if(now<nextCastAt)return;
                if(cfg.waitForCast&&view.playerUsingAbility&&now<nextCastAt+250)return;
                bool isSec=false;
                int castKey=chooseCastKey(now,isSec);
                if(!castKey)return;
                if(input.castSkill(liveSnap,view.aimX,view.aimY,castKey,cfg.castHoldMs,now,shouldEvadeOrKite)){
                    if(isSec){
                        markSecondaryCastOn(view.aimId);
                        nextSecondaryAt=now+(cfg.secondaryRareBossOnly?600ULL:(U64)high(cfg.delay*3,1200));
                    }
                    if(cfg.secondary>0&&!cfg.secondaryRareBossOnly)second=!second;
                    nextCastAt=now+(U64)cfg.delay;
                }
                return;
            }

            // One continuous retreat per close approach, never a move tap
            // between casts. Cap it so pursuing enemies cannot starve casting.
            input.releaseCast();
            if(view.needKite&&view.hasKiteAim&&!retreatStartedAt)retreatStartedAt=now;
            if(cfg.navMode!=NavCombatOnly&&view.hasKiteAim&&(view.inHazard||(view.needKite&&now-retreatStartedAt<750))){
                input.walkTo(view.guards,liveSnap,ox,oy,view.kiteAimX,view.kiteAimY,'A'+cfg.move,now);
                return;
            }
            input.releaseMove();
            if(handleBossRotation(liveSnap,now,false))return;
            if(now>=nextCastAt&&!(cfg.waitForCast&&view.playerUsingAbility&&now<nextCastAt+250)){
                bool isSec=false;
                int castKey=chooseCastKey(now,isSec);
                if(castKey&&input.castSkill(liveSnap,view.aimX,view.aimY,castKey,cfg.castHoldMs,now,false)){
                    if(isSec){
                        markSecondaryCastOn(view.aimId);
                        nextSecondaryAt=now+(cfg.secondaryRareBossOnly?600ULL:(U64)high(cfg.delay*3,1200));
                    }
                    if(cfg.secondary>0&&!cfg.secondaryRareBossOnly)second=!second;
                    nextCastAt=now+(U64)cfg.delay;
                    return;
                }
            }
            return;
        }

        // Left combat: release continuously held cast key immediately!
        input.releaseCast();

        if(cfg.navMode==NavCombatOnly){input.releaseMove();return;}

        // Never dispatch object inputs from an old scan after a toggle,
        // camera movement, or a stalled worker. Wait for a fresh decision.
        if((view.intent==3||view.intent==5)&&
           ((view.guards.suppressed&&!(view.intent==3&&view.guardedChest))||view.scannedAt<runStartedAt||now>view.scannedAt+100||
            liveSnap.screen_width!=view.snap.screen_width||liveSnap.screen_height!=view.snap.screen_height||
            fabsf(liveSnap.player.grid_x-view.player.x)>4.f||fabsf(liveSnap.player.grid_y-view.player.y)>4.f)){
            hoverId=0;
            input.releaseMove();
            expPlaceStage=0;
            return;
        }

        // --- Priority 3a: World Interactables & Endgame Mechanics ---
        if(view.intent==3){
            // A guarded chest must be in reach and independently confirmed after hover.
            ClickGuards clickGuards=view.guards;
            if(view.guardedChest&&view.interactKind==InteractChest&&view.targetKnown&&
               !view.guards.unmapped&&view.interactDistSq<=8*8)clickGuards.suppressed=false;
            progressAt=0;
            expPlaceStage=0;expApproachAt=0;

            // Breach and Delirium activation are timed in Logic after reaching the center.
            if(isWalkOverKind(view.interactKind)){
                if(view.interactKind!=InteractBreach&&view.interactKind!=InteractDelirium&&view.interactDistSq<=10*10){
                    input.releaseMove();
                    postInteractIgnore(view.interactId,now,15000);
                    interactApproachId=0;interactApproachAt=0;interactStartAt=0;
                    ++interactCount;
                    return;
                }
            }else{
                int attempts=view.interactAttemptsCur;
                bool precise=view.interactKind==InteractEssence||view.interactKind==InteractChest;
                int effClickDist=precise?(attempts>=4?10:14):(attempts>=2?10:Logic::kInteractClickDist);
                const int clickDistSq=effClickDist*effClickDist;
                if(view.interactHasDirectScreen&&view.interactDistSq<=clickDistSq&&!view.interactNeedsRoute){
                    interactApproachId=0;
                    interactApproachAt=0;
                    interactStartAt=0;
                    if(precise){
                        if(!clickTarget){clickTarget=view.interactId;clickTargetAt=now;}
                        // Also bound retries when projection jitter prevents a settled hover.
                        if(now-clickTargetAt>6500){
                            input.releaseMove();
                            hoverId=clickTarget=0;
                            postInteractIgnore(view.interactId,now,25000);
                            return;
                        }
                    }
                    if(now>=nextInteractAt&&!input.pulsedKey&&!input.pulsedMouseBtn){
                        if(precise){
                            input.releaseMove();
                            // Give the game time to highlight the object, then require a fresh scan.
                            if(!hoverId||fabsf(hoverX-view.aimX)>6.f||fabsf(hoverY-view.aimY)>6.f){
                                hoverId=0;
                                if(clickGuards.blocksInteraction(view.aimX,view.aimY))return;
                                RGInput mv{};
                                long dx=0,dy=0;
                                if(!InputDriver::toVirtualScreen(liveSnap,view.aimX,view.aimY,dx,dy))return;
                                mv.m.x=dx;mv.m.y=dy;
                                mv.m.flags=0xC001;
                                if(SendInput(1,&mv,sizeof(mv))!=1)return;
                                hoverId=view.interactId;hoverAt=now;
                                hoverX=view.aimX;hoverY=view.aimY;
                                return;
                            }
                            if(now<hoverAt+85||view.scannedAt<hoverAt+50)return;
                            if(!view.targetKnown||!view.targeted){
                                if(now<hoverAt+200)return;
                                // Probe another height without sending an unconfirmed click.
                                postInteractAttempt(view.interactId,now,view.interactHighValue);
                                hoverId=0;nextInteractAt=now+100;
                                return;
                            }
                            hoverId=0;
                        }
                        // Keep the click at the verified hover, even if the model drifted slightly.
                        if(input.interactAt(clickGuards,liveSnap,precise?hoverX:view.aimX,precise?hoverY:view.aimY,cfg.interactKey,high(precise?65:25,cfg.castHoldMs),now)){
                            postInteractAttempt(view.interactId,now,view.interactHighValue);
                            nextInteractAt=now+(view.interactKind==InteractEssence?550:400);
                            ++interactCount;
                        }
                    }else{
                        input.releaseMove();
                    }
                    return;
                }
            }

            hoverId=clickTarget=0;
            if(view.guardedChest){input.releaseMove();return;}
            // Progress-aware approach toward walkable edge / A* route waypoint:
            if(interactApproachId!=view.interactId){
                interactApproachId=view.interactId;
                interactAnchor=view.player;
                interactApproachAt=now;
                interactStartAt=now;
            }else{
                if(dist(interactAnchor,view.player)>6*6){
                    interactAnchor=view.player;
                    interactApproachAt=now;
                }
                if(now-interactApproachAt>=2000||now-interactStartAt>=25000){
                    input.releaseMove();
                    postInteractIgnore(view.interactId,now,view.interactHighValue?25000ULL:60000ULL);
                    interactApproachId=0;
                    interactApproachAt=0;
                    interactStartAt=0;
                    return;
                }
            }

            float moveX=view.hasInteractApproachScreen?view.interactApproachX:view.aimX;
            float moveY=view.hasInteractApproachScreen?view.interactApproachY:view.aimY;
            if(cfg.inputMode==MoveWasd){
                input.walkWasd(ox,oy,moveX,moveY,now);
                return;
            }
            input.walkTo(view.guards,liveSnap,ox,oy,moveX,moveY,'A'+cfg.move,now);
            return;
        }
        interactApproachId=0;
        interactApproachAt=0;
        interactStartAt=0;

        // --- Priority 3b: Expedition Optimal Explosive Placement & Detonation ---
        if(view.intent==5){
            progressAt=0;
            // Wait ~16ms if worker hasn't acknowledged our last placement/detonation command yet.
            if(workerRunning&&sentExpCmdSeq>view.cmdAckSeq){
                input.releaseMove();
                return;
            }
            if(view.expAction==1){
                if(view.expTargetDistSq>40*40){
                    expPlaceStage=0;
                    if(!expApproachAt||dist(expAnchor,view.player)>6*6){expAnchor=view.player;expApproachAt=now;}
                    else if(now-expApproachAt>=3000){
                        input.releaseMove();
                        postExpInput(-1,now);
                        expApproachAt=0;
                        return;
                    }
                    if(cfg.inputMode==MoveWasd){
                        input.walkWasd(ox,oy,view.aimX,view.aimY,now);
                        return;
                    }
                    input.walkTo(view.guards,liveSnap,ox,oy,view.aimX,view.aimY,'A'+cfg.move,now);
                    return;
                }
                expApproachAt=0;
                input.releaseMove();
                if(now<expNextActAt||input.pulsedKey||input.pulsedMouseBtn)return;
                if(expPlaceStage==0){
                    if(input.tapKey(cfg.expeditionKey,high(25,cfg.castHoldMs),now)){
                        expPlaceStage=1;
                        expNextActAt=now+180;
                    }
                }else{
                    if(input.interactAt(view.guards,liveSnap,view.aimX,view.aimY,0,high(25,cfg.castHoldMs),now)){
                        postExpInput(1,now);
                        ++interactCount;
                        expPlaceStage=0;
                        expNextActAt=now+350;
                    }
                }
                return;
            }
            if(view.expAction==2){
                expPlaceStage=0;
                if(view.expTargetDistSq>22*22){
                    if(!expApproachAt||dist(expAnchor,view.player)>6*6){expAnchor=view.player;expApproachAt=now;}
                    else if(now-expApproachAt>=3000){
                        input.releaseMove();
                        postExpInput(-1,now);
                        expApproachAt=0;
                        return;
                    }
                    if(cfg.inputMode==MoveWasd){
                        input.walkWasd(ox,oy,view.aimX,view.aimY,now);
                        return;
                    }
                    input.walkTo(view.guards,liveSnap,ox,oy,view.aimX,view.aimY,'A'+cfg.move,now);
                    return;
                }
                expApproachAt=0;
                input.releaseMove();
                if(now<expNextActAt||input.pulsedKey||input.pulsedMouseBtn)return;
                if(input.interactAt(view.guards,liveSnap,view.aimX,view.aimY,cfg.interactKey,high(25,cfg.castHoldMs),now)){
                    postExpInput(2,now);
                    ++interactCount;
                    expNextActAt=now+500;
                }
                return;
            }
            expApproachAt=0;
            input.releaseMove();
            return;
        }
        expPlaceStage=0;expApproachAt=0;

        // --- Priority 4: Walker Navigation & Ground Effect Evasion ---
        if(view.intent==2&&view.evading&&view.hasKiteAim){
            // A sidestep is not a stalled boss route. Bypass normal steering delay.
            progressAt=0;
            if(cfg.inputMode==MoveWasd)
                input.walkWasd(ox,oy,view.kiteAimX,view.kiteAimY,now,true,true);
            else input.walkTo(view.guards,liveSnap,ox,oy,view.kiteAimX,view.kiteAimY,'A'+cfg.move,now);
            return;
        }
        if(view.intent==2){
            U64 stallLimit=(cfg.inputMode==MoveWasd)?1400:1800;
            if(!progressAt||view.goalKind!=lastNavGoalKind||dist(anchor,view.player)>7*7){
                anchor=view.player;progressAt=now;lastNavGoalKind=view.goalKind;
            }else if(now-progressAt>=stallLimit){
                ++stallCount;
                input.releaseMove();
                postRecoverStall();
                progressAt=now;
                return;
            }
            if(cfg.inputMode==MoveWasd){
                input.walkWasd(ox,oy,view.aimX,view.aimY,now,false,view.inHazard);
                return;
            }
            input.walkTo(view.guards,liveSnap,ox,oy,view.aimX,view.aimY,'A'+cfg.move,now);
            return;
        }

        // Intent == 0 (arrived / planning / no target): release movement keys.
        input.releaseMove();
        progressAt=0;
    }

    void DrawUI()override{
        if(!live||!b.h||!gui)return;
        ImGui::SetCurrentContext(gui);
        overlayGui=gui;
        U64 now=GetTickCount64();
        SnapshotAbi liveSnap{};
        tick(now,liveSnap);

        bool separateMenu=(settingsGui!=nullptr&&overlayGui!=nullptr&&settingsGui!=overlayGui);
        bool inGameMenu=!separateMenu&&b.h->game.is_menu_visible()!=0;
        bool gameVisible=liveSnap.is_attached&&liveSnap.is_window_valid&&
                         (liveSnap.game_window_foreground!=0||inGameMenu);
        bool inWorld=gameVisible&&liveSnap.game_state==PSDK_GAME_STATE_IN_GAME&&
                     liveSnap.player.is_valid&&!liveSnap.is_skill_tree_visible;
        if(cfg.showRanges&&inWorld&&view.seq>0){
            drawRangeRings(view,b.h);
        }

        bool overlayMenuBlocking=!separateMenu&&(now<settingsUntil||inGameMenu);
        if(gameVisible&&view.inMap&&view.active()&&!overlayMenuBlocking){
            if(cfg.mapRoute)drawMapRoute(view,b.h);
            if(cfg.preview&&(view.intent||view.nHazard>0))drawWorldMarker(gui,view,b.h);
        }

        if(cfg.showHud&&gameVisible){
            char runLbl[16]={};
            const char* runTxt=Hotkeys::label(bind.run,runLbl);
            int oldX=cfg.hudX,oldY=cfg.hudY;
            const char* moveTag=(cfg.inputMode==MoveWasd)?InputDriver::wasdLabel(input.heldWasdMask):nullptr;
            bool recentDodge=(lastDodgeAt>0&&now>=lastDodgeAt&&now-lastDodgeAt<450);
            drawHudWindow(this,view,b.h,cfg,fallbackHudMoving,armed,runningNow,cfg.toggleMode,toggledOn,recentDodge,holdReason,runTxt,moveTag);
            if(!cfg.showHud||cfg.hudX!=oldX||cfg.hudY!=oldY)SaveSettings();
        }else{
            fallbackHudMoving=false;
        }
    }
};

#ifndef WALKER_HOST_TEST
inline void* operator new(size_t,void* p) noexcept{return p;}
#endif
#define EXPORT extern "C" __declspec(dllexport)

EXPORT const PluginInfoAbi* PluginSDK_GetInfo(){
    static const PluginInfoAbi info={
        sizeof(PluginInfoAbi),
        PLUGIN_INFO_ABI_VERSION,
        PLUGIN_SDK_VERSION,
        IMGUI_VERSION_NUM,
        "Walker",
        "Walker",
        version,
        "kokochan7",
        "SDK v6 WASD assistant: background scan worker, entity metadata cache, map content before bosses and Pick My Loot support."
    };
    return &info;
}

EXPORT PluginV6* CreatePlugin(){
    void* p=malloc(sizeof(Walker));
    return p?new(p)Walker():nullptr;
}

EXPORT void DestroyPlugin(PluginV6* p){delete p;}

EXPORT void PluginSDK_AttachHost(PluginV6* base,const HostAbi* h,const char* folder){
    auto* p=static_cast<Walker*>(base);
    if(!p)return;
    p->OnDisable();
    p->b.h=nullptr;
    p->gui=nullptr;
    if(!h||h->version!=PLUGIN_SDK_VERSION)return;
    if(h->size_bytes<offsetof(HostAbi,d3d_device)+sizeof(h->d3d_device))return;
    if(!h->game.get_snapshot||!h->game.is_menu_visible||!h->entities.enumerate||
       !h->memory.read_string||!h->terrain.get_walkable_grid||
       !h->terrain.enumerate_tgt_locations||!h->components.read_positioned||
       !h->components.read_targetable||!h->render.world_to_screen)return;
    p->gui=(ImGuiContext*)h->imgui_context;
    p->b.h=h;
    p->b.detectCapabilities();
    copyText(p->dir,sizeof(p->dir),folder?folder:"");
}

EXPORT void PluginSDK_BindImGui(PluginV6* base,void* ui){
    if(base)static_cast<Walker*>(base)->gui=(ImGuiContext*)ui;
    if(ui)ImGui::SetCurrentContext((ImGuiContext*)ui);
}

#ifndef WALKER_HOST_TEST
extern "C" int Entry(void*,DWORD reason,void*){
    if(reason==1)Initialize();
    return 1;
}
#endif
