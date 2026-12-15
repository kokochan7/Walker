#include "Win.h"
#include "Logic.h"
#include "Hotkeys.h"
#include "Marker.h"

static constexpr char version[]="2.9.2";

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
//   - Click-to-Move cursor + Move-only key hold/tap + stutter-step kiting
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
        U64 minChangeMs=(urgent||opposing)?0:120;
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
    bool interactAt(const SnapshotAbi& s,float aimX,float aimY,int interactKey,int holdMs,U64 now){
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
            if(dir)setWasdMask(dir);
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

    // Click-to-Move: continuously hold the Move key while steering cursor, or pulse-tap.
    bool walkTo(const SnapshotAbi& s,float aimX,float aimY,int moveKey,bool holdMode,int holdMs,U64 now){
        releaseCast();
        if(pulsedKey||pulsedMouseBtn)return true;
        releaseWasd();
        long dx=0,dy=0;
        if(!toVirtualScreen(s,aimX,aimY,dx,dy))return false;

        if(holdMode){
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
                if(SendInput(1,&mv,sizeof(RGInput))<1)return false;
                lastMouseAt=now;
                ++sentCount;
            }
            return true;
        }

        RGInput batch[2]={};
        batch[0].type=0;batch[0].m.x=dx;batch[0].m.y=dy;batch[0].m.flags=0xC001;
        batch[1].type=1;batch[1].k.key=(unsigned short)moveKey;batch[1].k.scan=scanOf(moveKey);
        if(SendInput(2,batch,sizeof(RGInput))<2)return false;
        pulsedKey=moveKey;
        pulseReleaseAt=now+(U64)high(24,holdMs);
        lastMouseAt=now;
        ++sentCount;
        return true;
    }
};

struct Walker final : PluginV6 {
    Logic b{};
    WalkerConfig cfg{};
    Hotkeys bind{};
    InputDriver input{};

    ImGuiContext* gui=nullptr;
    ImGuiContext* settingsGui=nullptr;
    ImGuiContext* overlayGui=nullptr;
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
    U64 nextCastAt=0,nextSecondaryAt=0,nextMoveAt=0,nextDodgeAt=0,lastDodgeAt=0;
    U64 nextInteractAt=0,interactApproachAt=0,interactStartAt=0;
    int expPlaceStage=0;
    U64 expNextActAt=0,expApproachAt=0;
    U64 lastLogicTick=0,progressAt=0,stamp=0,stampAt=0,settingsUntil=0;
    Cell anchor{},interactAnchor{},expAnchor{};
    unsigned interactApproachId=0;
    int lastNavGoalKind=GoalNone;
    static constexpr int kMaxSecTargets=32;
    unsigned secondaryCastIds[kMaxSecTargets]={};
    int secondaryCastHead=0;
    unsigned stallCount=0,dodgeCount=0,interactCount=0;

    void clearSecondaryHistory(){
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
        if(!b.isSkillSlotReady(cfg.secondarySlot))return false;
        if(now<nextSecondaryAt)return false;
        if(cfg.secondaryRareBossOnly){
            if(b.aimTier>1)return false; // Only Rare (1) or Unique/Boss (0) — never white/magic!
            if(!b.aimId||hasSecondaryCastOn(b.aimId))return false; // Cast once per target!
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

    void syncLogicConfig(){
        b.radius=cfg.radius;
        b.look=(cfg.inputMode==MoveWasd)?low(cfg.look,18):cfg.look;
        b.navMode=cfg.navMode;
        b.endgameOnly=cfg.endgameOnly;
        b.kiteEnabled=cfg.kiteEnabled;
        b.kiteAlwaysStrafe=cfg.kiteAlwaysStrafe;
        b.kiteRange=cfg.kiteRange;
        b.entangleLead=cfg.entangleLead;
        b.avoidGroundEffects=cfg.avoidGroundEffects;
        b.dodgeEnabled=cfg.dodgeEnabled;
        b.dodgeDamagePct=cfg.dodgeDamagePct;
        b.dodgeOnHazard=cfg.dodgeOnHazard;
        b.dodgeOnThreat=cfg.dodgeOnThreat;
        b.lootYieldEnabled=cfg.lootYieldEnabled;
        b.lootRange=cfg.lootRange;
        b.lootWaitMs=cfg.lootWaitMs;
        b.interactEnabled=cfg.interactEnabled;
        b.interactRange=cfg.interactRange;
        b.interactScreenRare=cfg.interactScreenRare;
        b.interactShrines=cfg.interactShrines;
        b.interactChests=cfg.interactChests;
        b.interactSpecial=cfg.interactSpecial;
        b.mechEssence=cfg.mechEssence;
        b.mechExpedition=cfg.mechExpedition;
        b.expeditionCharges=cfg.expeditionCharges;
        b.mechBreach=cfg.mechBreach;
        b.mechRitual=cfg.mechRitual;
        b.mechDelirium=cfg.mechDelirium;
        b.mechAbyss=cfg.mechAbyss;
        b.mechIncursion=cfg.mechIncursion;
    }

    void disarm(const char* why=nullptr){
        input.releaseAll();
        armed=false;toggledOn=false;runningNow=false;second=false;progressAt=0;
        interactApproachId=0;interactApproachAt=0;interactStartAt=0;
        expPlaceStage=0;expNextActAt=0;expApproachAt=0;
        clearSecondaryHistory();
        nextCastAt=nextSecondaryAt=nextMoveAt=nextInteractAt=0;
        holdReason=why;
    }

    void pauseTick(const char* why){
        input.releaseAll();
        runningNow=false;
        progressAt=0;
        interactApproachId=0;interactApproachAt=0;interactStartAt=0;
        expPlaceStage=0;expApproachAt=0;
        holdReason=why;
    }

    void reload(){
        input.releaseAll();
        b.reset();
        expPlaceStage=0;expNextActAt=0;expApproachAt=0;
        clearSecondaryHistory();
        syncLogicConfig();
        b.targets.load(dir);
        b.status=b.targets.altRadarLoaded?"Ready (AltRadar rules loaded)":"Ready (built-in & SDK room rules)";
    }

    static void onAreaChangeEvent(void* ud){
        auto* self=static_cast<Walker*>(ud);
        if(self)self->b.areaDirty=true;
    }
    static void onGameDetachedEvent(void* ud){
        auto* self=static_cast<Walker*>(ud);
        if(self)self->detachedFlag=1;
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
        if(!b.route)b.route=(Route*)calloc(1,sizeof(Route));
        if(!b.route){holdReason="Unable to reserve path memory";return;}
        b.detectCapabilities();
        bind.load(dir);
        cfg.load(dir);
        syncLogicConfig();
        capture=0;note=nullptr;holdReason=nullptr;
        armed=true;toggledOn=false;prevRunDown=false;released=true;runningNow=false;
        live=true;lastLogicTick=stamp=stampAt=nextDodgeAt=lastDodgeAt=0;
        nextCastAt=nextSecondaryAt=nextMoveAt=0;
        nextInteractAt=interactApproachAt=interactStartAt=0;interactApproachId=0;
        expPlaceStage=0;expNextActAt=0;expApproachAt=0;
        clearSecondaryHistory();
        detachedFlag=0;stallCount=dodgeCount=interactCount=0;
        subscribeEvents();
        reload();
        syncEntityScanFlags();
        b.logInfo("Walker 2.9.2 enabled");
    }

    void OnDisable()override{
        input.releaseAll();
        bool wasLive=live;
        live=false;toggledOn=false;runningNow=false;
        syncEntityScanFlags();
        unsubscribeEvents();
        if(wasLive)SaveSettings();
        b.reset();
        free(b.route);b.route=nullptr;
    }

    ~Walker()override{OnDisable();}
    bool WantsOverlay()const override{return true;}

    void SaveSettings()override{
        if(!dir[0])return;
        cfg.save(dir);
        bind.save(dir);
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
            b.areaName[0]?b.areaName:(b.area[0]?b.area:"Not in playable area"),
            b.area[0]?"  (":"", b.area[0]?b.area:"");
        if(b.area[0]){ImGui::SameLine(0.f,0.f);ImGui::TextUnformatted(")");}
        if(b.status)ImGui::Text("Status: %s",b.status);
        if(holdReason&&armed)ImGui::TextColored({1,.74f,.32f,1},"Paused: %s",holdReason);
        if(b.hasGoal)ImGui::Text("Goal: %s  (%d, %d)",b.goalLabel(),b.goal.x,b.goal.y);
        endCard();
        ImGui::Spacing();

        // --- Tier 1 & 4: Combat & Skills Card ---
        bool changed=false;
        beginCard("##walkerCombat");
        ImGui::TextColored({.38f,.91f,.75f,1},"Tier 1 & 4: Combat & Skills (Close <=38c / Boss first, Stragglers after Loot)");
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
        changed|=ImGui::Checkbox("Kite enemies while casting (create distance when close)###kite",&cfg.kiteEnabled);
        if(cfg.kiteEnabled){
            changed|=ImGui::SliderInt("Kiting spacing###kiteRange",&cfg.kiteRange,12,70,"%d cells");
            changed|=ImGui::Checkbox("Keep strafing/orbiting in combat (even at safe range)###alwaysStrafe",&cfg.kiteAlwaysStrafe);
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
            changed|=ImGui::Checkbox("Dodge incoming attacks / swarms###dodgeThr",&cfg.dodgeOnThreat);
        }
        endCard();
        ImGui::Spacing();

        // --- Tier 3: Looting (Pick My Loot) Card ---
        beginCard("##walkerLoot");
        ImGui::TextColored({.38f,.91f,.75f,1},"Tier 3: Looting (Pick My Loot — right after immediate pack dies)");
        ImGui::Separator();
        changed|=ImGui::Checkbox("Yield to Pick My Loot after immediate threats are cleared###lootYield",&cfg.lootYieldEnabled);
        if(cfg.lootYieldEnabled){
            changed|=ImGui::SliderInt("Loot detection range###lootRange",&cfg.lootRange,15,80,"%d cells");
            changed|=ImGui::SliderInt("Loot pickup wait window###lootWait",&cfg.lootWaitMs,200,2500,"%d ms");
            ImGui::TextDisabled("Auto-extends on each pickup; ignores untouched items once window expires.");
        }
        endCard();
        ImGui::Spacing();

        // --- Tier 2 & 5: Auto-Interact Card (Shrines, Supplies, Chests, Effigies) ---
        beginCard("##walkerInteract");
        ImGui::TextColored({.38f,.91f,.75f,1},"Tier 2 & 5: Auto-Interact (Shrines early <=35c; Supplies, Chests & Effigies safe)");
        ImGui::Separator();
        changed|=ImGui::Checkbox("Auto-interact with nearby objects when in range###interactOn",&cfg.interactEnabled);
        if(cfg.interactEnabled){
            changed|=ImGui::SliderInt("Interact range###interactRange",&cfg.interactRange,10,150,"%d cells");
            changed|=ImGui::Checkbox("Always open on-screen Magic/Rare Chests, Supplies & Shrines###intScreenRare",&cfg.interactScreenRare);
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
        ImGui::TextColored({.38f,.91f,.75f,1},"Tier 2 & 6: Endgame Mechanics (Delirium early; Breach/Abyss -> Essence -> Ritual -> Expedition)");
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
        changed|=ImGui::Checkbox("Breach (trigger hand & open Clasped Hands)###mechBreach",&cfg.mechBreach);
        ImGui::SameLine(0.f,16.f);
        changed|=ImGui::Checkbox("Ritual (activate Altars)###mechRitual",&cfg.mechRitual);
        changed|=ImGui::Checkbox("Delirium (walk through Mirrors)###mechDelirium",&cfg.mechDelirium);
        ImGui::SameLine(0.f,16.f);
        changed|=ImGui::Checkbox("Abyss (trigger cracks & Troves)###mechAbyss",&cfg.mechAbyss);
        changed|=ImGui::Checkbox("Incursion / Vaal Temple devices###mechIncursion",&cfg.mechIncursion);
        endCard();
        ImGui::Spacing();

        // --- Tier 7: Navigation & Exploration Card ---
        beginCard("##walkerNav");
        ImGui::TextColored({.38f,.91f,.75f,1},"Tier 7: Navigation & Exploration");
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
        const char* modes="Auto (Explore & Packs -> Boss, locks Boss at checkpoint)\0Boss Rush Only\0Clear Monsters & Explore\0Combat Assist Only\0";
        changed|=ImGui::Combo("Navigation mode###navMode",&cfg.navMode,modes);
        if(cfg.inputMode==MoveClickToMove){
            changed|=ImGui::Checkbox("Smooth continuous move-key hold###holdMove",&cfg.holdToMove);
            if(!cfg.holdToMove){
                changed|=ImGui::SliderInt("Walk tap interval###moveDelay",&cfg.moveDelay,80,600,"%d ms");
            }
        }
        changed|=ImGui::SliderInt("Path look ahead###look",&cfg.look,8,48,"%d cells");
        changed|=ImGui::Checkbox("Restrict to endgame maps only (Map*)###endgameOnly",&cfg.endgameOnly);
        if(ImGui::Button("Reload rules & reset route###reload")){reload();}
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
        endCard();
        ImGui::Spacing();

        // --- Diagnostics Card ---
        if(ImGui::CollapsingHeader("Diagnostics & SDK Telemetry###diag")){
            beginCard("##walkerDiag");
            char castCh=input.heldCastKey?(char)input.heldCastKey:'-';
            const char* tierTxt=(b.aimTier==0)?"Unique":(b.aimTier==1)?"Rare":(b.aimTier==2)?"Magic":"Normal";
            ImGui::Text("Mode: %s / %s  WASD=[%s]  heldCast=[%c]  sent=%u  dodges=%u  interacts=%u  stalls=%u",
                cfg.toggleMode?"Toggle":"Hold",
                cfg.inputMode==MoveWasd?"WASD":"Click-to-Move",
                input.heldWasdMask?InputDriver::wasdLabel(input.heldWasdMask):"-",
                castCh,input.sentCount,dodgeCount,interactCount,stallCount);
            ImGui::Text("Priority: focus=%s  loot=%d (picked=%u, yield=%s)  nearbyInt=%d  exp=%d/%d  bossLock=%s  densePack=%d",
                b.intent==1?tierTxt:"-",
                b.nearbyLootCount,b.lootPickedCount,b.lootWaitActive?"YES":"no",
                b.nInteract,b.expPlanPlaced,b.expPlanCount,b.bossCheckpointReached?"YES":"no",b.densePackCount);
            ImGui::Text("Evasion: hazards=%d (inHazard=%s)  kite=%s  threat=%s  burst=%d%%",
                b.nHazard,b.inHazard?"YES":"no",
                b.needKite?"RETREAT":(b.combatStrafe?"STRAFE":"no"),
                b.incomingThreat?"YES":"no",b.damageBurstPct);
            ImGui::Text("SDK v6 Services: Rooms=%s  GroundEffect=%s  ActorAction=%s  Pathfinding=%s  HeightGrid=%s",
                b.sdkHasRooms?"ON":"off",b.sdkHasGroundEffect?"ON":"off",
                b.sdkHasActorAction?"ON":"off",b.sdkHasPathfinding?"ON":"off",
                b.sdkHasHeightGrid?"ON":"off");
            ImGui::Text("SDK Guards: HostAuto=%s (%s)  UiFind=%s  InfoWindow=%s  WideScan=%s",
                b.sdkHasHostAuto?"ON":"off",b.hostAutoActive?"ACTIVE":"idle",
                b.sdkHasUiFind?"ON":"off",b.sdkHasInfoWindow?"ON":"off",
                (b.sdkHasOverlay||b.sdkHasEntityScanFlags)?"ON":"off");
            ImGui::Text("Rules: AltRadar=%d tiles  RoomRules=%d  |  AreaRooms=%d (%d boss)  Tiles=%d (%d boss)",
                b.targets.count,b.targets.roomCount,b.roomsTotal,b.roomsMatched,b.tiles,b.matched);
            ImGui::Text("Player: grid=(%d,%d)  anim=%d  casting=%s  moving=%s  pathNodes=%d  barSkills=%d",
                b.player.x,b.player.y,b.playerAnimId,
                b.playerUsingAbility?"yes":"no",b.playerMoving?"yes":"no",
                b.gamePathNodes,b.barSkillCount);
            ImGui::Text("Route: state=%d  mode=%s  nodes=%d",
                b.route?b.route->state:0,
                (b.route&&b.route->coarseMode)?"2x2-coarse":"1x1-fine",
                b.route?b.route->pathCount():0);
            if(b.nHazard>0){
                ImGui::Separator();
                ImGui::TextDisabled("Active Hazards:");
                for(int i=0;i<low(b.nHazard,6);++i){
                    ImGui::Text("  %s at (%d,%d) r=%.0f",b.hazards[i].type,
                        b.hazards[i].p.x,b.hazards[i].p.y,b.hazards[i].radius);
                }
            }
            if(b.barSkillCount>0){
                ImGui::Separator();
                ImGui::TextDisabled("Skill Bar Slots:");
                for(int i=0;i<16;++i){
                    if(!b.barSlots[i].valid)continue;
                    ImGui::Text("  Slot %d: %s  [%s]",i,
                        b.barSlots[i].name[0]?b.barSlots[i].name:"(unnamed)",
                        b.isSkillSlotReady(i)?"ready":"cooldown/unusable");
                }
            }
            if(b.nProbes>0){
                ImGui::Separator();
                ImGui::TextDisabled("Nearby Targetable / Icon Objects (<=55c):");
                for(int i=0;i<b.nProbes;++i){
                    const auto& pr=b.probes[i];
                    ImGui::Text("  %dc t=%d sub=%d st=%d r=%d [%s%s%s] %s%s%s",
                        pr.distCells,pr.type,pr.subtype,pr.state,pr.rarity,
                        pr.hasChest?"C":"",pr.hasIcon?"I":"",pr.hasTgt?"T":"",
                        pr.pathTail[0]?pr.pathTail:"(no path)",
                        pr.iconTail[0]?"  icon=":"",pr.iconTail[0]?pr.iconTail:"");
                }
            }
            endCard();
        }

        if(changed){
            cfg.clamp();
            syncLogicConfig();
            syncEntityScanFlags();
            SaveSettings();
        }
    }

    int chooseCastKey(U64 now,bool& isSecondaryOut){
        isSecondaryOut=false;
        bool pReady=b.isSkillSlotReady(cfg.primarySlot);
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

    void tick(U64 now){
        // Always service timed key releases first so no key is ever left stuck down!
        input.service(now);

        if(detachedFlag){
            detachedFlag=0;
            toggledOn=false;
            input.releaseAll();
            b.reset();
            expPlaceStage=0;expNextActAt=0;expApproachAt=0;
            clearSecondaryHistory();
            holdReason="Game detached";
            return;
        }

        if(armed&&keyDown(bind.halt)){
            disarm("Disarmed by emergency stop");
            return;
        }
        if(!b.h||!live)return;

        b.h->game.get_snapshot(&b.snap);

        // Area change: release held keys & reset route cleanly, NEVER disarm Walker!
        if(b.inMap&&(b.areaDirty||b.zone!=b.snap.area_change_counter)){
            input.releaseAll();
            b.reset();
            expPlaceStage=0;expNextActAt=0;expApproachAt=0;
            clearSecondaryHistory();
            progressAt=0;
            interactApproachId=0;interactApproachAt=0;interactStartAt=0;
        }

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
            if(armed&&focused(b.snap)&&runDown&&!prevRunDown){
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
            return;
        }

        if(!validKeys()){
            pauseTick(cfg.inputMode==MoveWasd?"Key conflicts with W/A/S/D or duplicate":"Duplicate key bindings");
            return;
        }

        if(stamp!=b.snap.last_update_time){stamp=b.snap.last_update_time;stampAt=now;}
        if(stamp&&now-stampAt>1500){
            pauseTick("Waiting for game snapshot");
            return;
        }

        bool wantRun=cfg.toggleMode?toggledOn:(runDown&&released);

        // Adaptive tick cadence: 24ms (~40Hz) while actively running, 100ms (~10Hz) when idle.
        U64 cadence=wantRun?24:100;
        if(!lastLogicTick||(now>=lastLogicTick&&now-lastLogicTick>=cadence)){
            lastLogicTick=now;
            b.update(now,wantRun);
        }

        // Auto-stop toggle safely on town/hideout or player death so it never runs unexpectedly!
        if(cfg.toggleMode&&toggledOn&&
           (b.snap.is_town||b.snap.is_hideout||b.snap.vitals.is_town_or_hideout||
            b.snap.vitals.current_hp<=0||b.deathScreenOpen)){
            toggledOn=false;
            wantRun=false;
            input.releaseAll();
        }

        if(b.hostAutoActive){
            pauseTick("POEFixer automation active");
            return;
        }
        if(!b.active()){
            pauseTick(b.status);
            return;
        }
        if(!focused(b.snap)){
            pauseTick("Game window not focused");
            return;
        }
        bool recentSynthLmb=(input.lastMouseReleaseAt>0&&now>=input.lastMouseReleaseAt&&now-input.lastMouseReleaseAt<35);
        if(userInputBusy(bind,cfg.dodgeEnabled?cfg.dodgeKey:0,cfg.interactEnabled?cfg.interactKey:0,input.pulsedMouseBtn,recentSynthLmb)){
            // If Pick My Loot (or the player) Left-Clicks while visible ground loot is nearby,
            // extend the Loot Yield window so Walker does not steal the mouse on the next frame!
            if(cfg.lootYieldEnabled&&b.nearbyLootCount>0&&input.pulsedMouseBtn==0&&!recentSynthLmb&&keyDown(0x01)){
                b.extendLootWindow(now);
            }
            pauseTick("User input / modifier held");
            return;
        }

        holdReason=nullptr;

        if(!wantRun){
            input.releaseCast();
            input.releaseMove();
            runningNow=false;
            return;
        }

        runningNow=true;
        float ox=b.hasPlayerScreen?b.playerScreenX:b.snap.screen_width*0.5f;
        float oy=b.hasPlayerScreen?b.playerScreenY:b.snap.screen_height*0.47f;

        // --- Safety Guard: Reactive Dodge Roll to avoid incoming damage / Ground Effects ---
        if(cfg.dodgeEnabled&&b.shouldDodge&&now>=nextDodgeAt){
            float escX=b.hasKiteAim?b.kiteAimX:(2.f*ox-b.aimX);
            float escY=b.hasKiteAim?b.kiteAimY:(2.f*oy-b.aimY);
            if(input.dodgeRoll(b.snap,cfg.inputMode,ox,oy,escX,escY,cfg.dodgeKey,now)){
                nextDodgeAt=now+(U64)cfg.dodgeCooldownMs;
                lastDodgeAt=now;
                ++dodgeCount;
                b.acknowledgeDodge(now);
                return;
            }
        }

        // --- Priority 1: Walker Combat (Attack nearby Monsters first, Entangle + Rare/Boss Thrashing Vines) ---
        if(b.intent==1){
            progressAt=0;
            interactApproachId=0;interactApproachAt=0;interactStartAt=0;
            expPlaceStage=0;expApproachAt=0;
            b.trackAttackProgress(now);
            bool shouldEvadeOrKite=(b.inHazard||b.needKite||b.combatStrafe)&&b.hasKiteAim;

            if(cfg.inputMode==MoveWasd){
                if(shouldEvadeOrKite){
                    input.walkWasd(ox,oy,b.kiteAimX,b.kiteAimY,now,true,b.inHazard);
                }else{
                    input.releaseWasd();
                }

                if(cfg.continuousCast){
                    if(input.pulsedKey)return;
                    if(canCastSecondaryOnTarget(now)){
                        if(input.castSkill(b.snap,b.aimX,b.aimY,'A'+cfg.secondary-1,cfg.castHoldMs,now,true)){
                            markSecondaryCastOn(b.aimId);
                            nextSecondaryAt=now+(cfg.secondaryRareBossOnly?600ULL:(U64)high(cfg.delay*3,1200));
                        }
                        return;
                    }
                    bool pReady=b.isSkillSlotReady(cfg.primarySlot);
                    bool sFallback=(!cfg.secondaryRareBossOnly&&cfg.secondary>0&&b.isSkillSlotReady(cfg.secondarySlot));
                    int holdKey=pReady?('A'+cfg.primary):(sFallback?('A'+cfg.secondary-1):0);
                    if(holdKey){
                        input.holdCastAt(b.snap,b.aimX,b.aimY,holdKey,now);
                    }else{
                        input.releaseCast();
                    }
                    return;
                }

                input.releaseCast();
                if(now<nextCastAt)return;
                if(cfg.waitForCast&&b.playerUsingAbility&&now<nextCastAt+250)return;
                bool isSec=false;
                int castKey=chooseCastKey(now,isSec);
                if(!castKey)return;
                if(input.castSkill(b.snap,b.aimX,b.aimY,castKey,cfg.castHoldMs,now,shouldEvadeOrKite)){
                    if(isSec){
                        markSecondaryCastOn(b.aimId);
                        nextSecondaryAt=now+(cfg.secondaryRareBossOnly?600ULL:(U64)high(cfg.delay*3,1200));
                    }
                    if(cfg.secondary>0&&!cfg.secondaryRareBossOnly)second=!second;
                    nextCastAt=now+(U64)cfg.delay;
                }
                return;
            }

            // Click-to-Move mode: cast when ready, stutter-step kite to safe point between casts!
            input.releaseCast();
            if(now>=nextCastAt&&!(cfg.waitForCast&&b.playerUsingAbility&&now<nextCastAt+250)){
                bool isSec=false;
                int castKey=chooseCastKey(now,isSec);
                if(castKey&&input.castSkill(b.snap,b.aimX,b.aimY,castKey,cfg.castHoldMs,now,false)){
                    if(isSec){
                        markSecondaryCastOn(b.aimId);
                        nextSecondaryAt=now+(cfg.secondaryRareBossOnly?600ULL:(U64)high(cfg.delay*3,1200));
                    }
                    if(cfg.secondary>0&&!cfg.secondaryRareBossOnly)second=!second;
                    nextCastAt=now+(U64)cfg.delay;
                    return;
                }
            }
            if(shouldEvadeOrKite&&!input.pulsedKey&&now>=nextMoveAt){
                int moveKey='A'+cfg.move;
                if(input.walkTo(b.snap,b.kiteAimX,b.kiteAimY,moveKey,false,high(35,cfg.castHoldMs),now)){
                    nextMoveAt=now+(U64)low(cfg.moveDelay,140);
                }
            }else if(!shouldEvadeOrKite){
                input.releaseMove();
            }
            return;
        }

        // Left combat: release continuously held cast key immediately!
        input.releaseCast();
        b.watchTargetId=0;

        // --- Priority 2: Looting (Pick My Loot) — hands off mouse & keyboard completely! ---
        if(b.intent==4){
            input.releaseMove();
            progressAt=0;
            interactApproachId=0;interactApproachAt=0;interactStartAt=0;
            expPlaceStage=0;expApproachAt=0;
            return;
        }

        // --- Priority 3a: World Interactables & Endgame Mechanics (Essence, Shrines, Chests/Supplies, Breach, Ritual, Delirium, Abyss, Incursion) ---
        if(b.intent==3){
            progressAt=0;
            expPlaceStage=0;expApproachAt=0;

            // Walk-over triggers (Delirium Mirror, Breach hand, Abyss crack): walk straight through them!
            if(isWalkOverKind(b.interactKind)){
                if(b.interactDistSq<=10*10){
                    input.releaseMove();
                    b.ignoreInteract(b.interactId,now,15000);
                    interactApproachId=0;interactApproachAt=0;interactStartAt=0;
                    ++interactCount;
                    return;
                }
            }else{
                int attempts=b.interactAttempts(b.interactId,now);
                int effClickDist=(attempts>=2)?10:Logic::kInteractClickDist;
                const int clickDistSq=effClickDist*effClickDist;
                if(b.interactHasDirectScreen&&b.interactDistSq<=clickDistSq&&!b.interactNeedsRoute){
                    interactApproachId=0;
                    interactApproachAt=0;
                    interactStartAt=0;
                    if(now>=nextInteractAt&&!input.pulsedKey&&!input.pulsedMouseBtn){
                        if(input.interactAt(b.snap,b.aimX,b.aimY,cfg.interactKey,high(25,cfg.castHoldMs),now)){
                            b.recordInteractAttempt(b.interactId,now,b.interactHighValue);
                            nextInteractAt=now+400;
                            ++interactCount;
                        }
                    }else{
                        input.releaseMove();
                    }
                    return;
                }
            }

            // Progress-aware approach toward walkable edge / A* route waypoint:
            // allows walking across the screen (up to 150c) to open a Rare Chest/Supplies/Essence while
            // still blacklisting in 2.0s if stuck with no movement progress (or >8s total).
            if(interactApproachId!=b.interactId){
                interactApproachId=b.interactId;
                interactAnchor=b.player;
                interactApproachAt=now;
                interactStartAt=now;
            }else{
                if(dist(interactAnchor,b.player)>6*6){
                    interactAnchor=b.player;
                    interactApproachAt=now;
                }
                if(now-interactApproachAt>=2000||now-interactStartAt>=8000){
                    input.releaseMove();
                    b.ignoreInteract(b.interactId,now,b.interactHighValue?25000ULL:60000ULL);
                    interactApproachId=0;
                    interactApproachAt=0;
                    interactStartAt=0;
                    return;
                }
            }

            float moveX=b.hasInteractApproachScreen?b.interactApproachX:b.aimX;
            float moveY=b.hasInteractApproachScreen?b.interactApproachY:b.aimY;
            if(cfg.inputMode==MoveWasd){
                input.walkWasd(ox,oy,moveX,moveY,now);
                return;
            }
            int moveKey='A'+cfg.move;
            if(!cfg.holdToMove&&now<nextMoveAt)return;
            if(input.walkTo(b.snap,moveX,moveY,moveKey,cfg.holdToMove,cfg.castHoldMs,now)){
                if(!cfg.holdToMove)nextMoveAt=now+(U64)cfg.moveDelay;
            }
            return;
        }
        interactApproachId=0;
        interactApproachAt=0;
        interactStartAt=0;

        // --- Priority 3b: Expedition Optimal Explosive Placement & Detonation ---
        if(b.intent==5){
            progressAt=0;
            if(b.expAction==1){
                // Place next planned explosive charge: walk within 40 cells if needed, then tap 'V' + Left Click.
                if(b.expTargetDistSq>40*40){
                    expPlaceStage=0;
                    if(!expApproachAt||dist(expAnchor,b.player)>6*6){expAnchor=b.player;expApproachAt=now;}
                    else if(now-expApproachAt>=3000){
                        input.releaseMove();
                        b.expPlanPlaced++;
                        expApproachAt=0;
                        return;
                    }
                    if(cfg.inputMode==MoveWasd){
                        input.walkWasd(ox,oy,b.aimX,b.aimY,now);
                        return;
                    }
                    int moveKey='A'+cfg.move;
                    if(!cfg.holdToMove&&now<nextMoveAt)return;
                    if(input.walkTo(b.snap,b.aimX,b.aimY,moveKey,cfg.holdToMove,cfg.castHoldMs,now)){
                        if(!cfg.holdToMove)nextMoveAt=now+(U64)cfg.moveDelay;
                    }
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
                    if(input.interactAt(b.snap,b.aimX,b.aimY,0,high(25,cfg.castHoldMs),now)){
                        b.expPlanPlaced++;
                        ++interactCount;
                        expPlaceStage=0;
                        expNextActAt=now+350;
                    }
                }
                return;
            }
            if(b.expAction==2){
                // All optimal charges placed: approach & Left Click the Detonator!
                expPlaceStage=0;
                if(b.expTargetDistSq>22*22){
                    if(!expApproachAt||dist(expAnchor,b.player)>6*6){expAnchor=b.player;expApproachAt=now;}
                    else if(now-expApproachAt>=3000){
                        input.releaseMove();
                        b.expDetonated=true;
                        expApproachAt=0;
                        return;
                    }
                    if(cfg.inputMode==MoveWasd){
                        input.walkWasd(ox,oy,b.aimX,b.aimY,now);
                        return;
                    }
                    int moveKey='A'+cfg.move;
                    if(!cfg.holdToMove&&now<nextMoveAt)return;
                    if(input.walkTo(b.snap,b.aimX,b.aimY,moveKey,cfg.holdToMove,cfg.castHoldMs,now)){
                        if(!cfg.holdToMove)nextMoveAt=now+(U64)cfg.moveDelay;
                    }
                    return;
                }
                expApproachAt=0;
                input.releaseMove();
                if(now<expNextActAt||input.pulsedKey||input.pulsedMouseBtn)return;
                if(input.interactAt(b.snap,b.aimX,b.aimY,cfg.interactKey,high(25,cfg.castHoldMs),now)){
                    b.expDetonated=true;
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

        // --- Priority 4: Walker Navigation, Exploration & Ground Effect Evasion ---
        if(b.intent==2){
            U64 stallLimit=(cfg.inputMode==MoveWasd)?1400:1800;
            if(!progressAt||b.goalKind!=lastNavGoalKind||dist(anchor,b.player)>7*7){
                anchor=b.player;progressAt=now;lastNavGoalKind=b.goalKind;
            }else if(now-progressAt>=stallLimit){
                ++stallCount;
                input.releaseMove();
                b.recoverFromStall();
                progressAt=now;
                return;
            }
            if(cfg.inputMode==MoveWasd){
                input.walkWasd(ox,oy,b.aimX,b.aimY,now,false,b.inHazard);
                return;
            }
            int moveKey='A'+cfg.move;
            if(!cfg.holdToMove&&now<nextMoveAt)return;
            if(input.walkTo(b.snap,b.aimX,b.aimY,moveKey,cfg.holdToMove,cfg.castHoldMs,now)){
                if(!cfg.holdToMove)nextMoveAt=now+(U64)cfg.moveDelay;
            }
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
        tick(now);

        bool inWorld=b.snap.is_attached&&b.snap.game_state==PSDK_GAME_STATE_IN_GAME&&
                     b.snap.is_window_valid&&b.snap.player.is_valid&&!b.snap.is_skill_tree_visible;
        if(cfg.showRanges&&inWorld){
            if(!(b.cachedScale>=1.f&&b.cachedScale<50.f))b.resolveScale();
            drawRangeRings(b);
        }

        bool separateMenu=(settingsGui!=nullptr&&overlayGui!=nullptr&&settingsGui!=overlayGui);
        bool overlayMenuBlocking=!separateMenu&&(now<settingsUntil||b.h->game.is_menu_visible()!=0);
        if(b.inMap&&b.active()&&!overlayMenuBlocking){
            if(cfg.mapRoute)drawMapRoute(b);
            if(cfg.preview&&(b.intent||b.nHazard>0))drawWorldMarker(gui,b);
        }

        if(cfg.showHud&&b.snap.is_attached){
            char runLbl[16]={};
            const char* runTxt=Hotkeys::label(bind.run,runLbl);
            bool prevHud=cfg.showHud;
            const char* moveTag=(cfg.inputMode==MoveWasd)?InputDriver::wasdLabel(input.heldWasdMask):nullptr;
            bool recentDodge=(lastDodgeAt>0&&now>=lastDodgeAt&&now-lastDodgeAt<450);
            drawHudWindow(this,b,&cfg.showHud,armed,runningNow,cfg.toggleMode,toggledOn,recentDodge,holdReason,runTxt,moveTag);
            if(prevHud&&!cfg.showHud)SaveSettings();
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
        "SDK v6 WASD assistant: 7-tier priority (Immediate Combat -> Shrines/Delirium -> Loot -> Stragglers -> Supplies/Chests -> Mechanics/Expedition -> Explore)."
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
