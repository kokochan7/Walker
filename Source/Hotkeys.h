#pragma once
// Hotkeys & persistent configuration for Walker.

struct Hotkeys {
    static constexpr int defaultRun=0x77,defaultStop=0x79; // F8, F10
    int run=defaultRun,halt=defaultStop;

    static bool supported(int k){
        return (k>=0x70&&k<=0x7b)||(k>='A'&&k<='Z')||(k>='0'&&k<='9')||
               (k>=0x60&&k<=0x69)||(k>=4&&k<=6)||k==0x20||k==0xC0||k==0x14||k==0x10;
    }

    bool valid(int a,int b,int move,int dodge=0,int interact=0)const{
        bool ok=supported(run)&&supported(halt)&&run!=halt&&run!=a&&run!=b&&run!=move&&
            halt!=a&&halt!=b&&halt!=move&&a!=move&&(!b||(a!=b&&move!=b));
        if(ok&&dodge){
            ok=supported(dodge)&&dodge!=run&&dodge!=halt&&dodge!=a&&dodge!=b&&dodge!=move;
        }
        if(ok&&interact){
            ok=supported(interact)&&interact!=run&&interact!=halt&&interact!=a&&interact!=b&&interact!=move&&(!dodge||interact!=dodge);
        }
        return ok;
    }

    bool validWasd(int a,int b,int dodge=0,int interact=0)const{
        auto isWasd=[](int k){return k=='W'||k=='A'||k=='S'||k=='D';};
        bool ok=supported(run)&&supported(halt)&&run!=halt&&
            !isWasd(run)&&!isWasd(halt)&&!isWasd(a)&&(!b||!isWasd(b))&&
            run!=a&&run!=b&&halt!=a&&halt!=b&&(!b||a!=b);
        if(ok&&dodge){
            ok=supported(dodge)&&!isWasd(dodge)&&dodge!=run&&dodge!=halt&&dodge!=a&&dodge!=b;
        }
        if(ok&&interact){
            ok=supported(interact)&&!isWasd(interact)&&interact!=run&&interact!=halt&&interact!=a&&interact!=b&&(!dodge||interact!=dodge);
        }
        return ok;
    }

    static const char* label(int k,char (&buf)[16]){
        if(k==0){copyText(buf,16,"Left Click");return buf;}
        if(k==4){copyText(buf,16,"Middle");return buf;}
        if(k==5){copyText(buf,16,"Mouse 4");return buf;}
        if(k==6){copyText(buf,16,"Mouse 5");return buf;}
        if(k==0x20){copyText(buf,16,"Space");return buf;}
        if(k==0x10){copyText(buf,16,"Shift");return buf;}
        if(k==0xC0){copyText(buf,16,"` (Tilde)");return buf;}
        if(k==0x14){copyText(buf,16,"CapsLock");return buf;}
        int i=0;
        if(k>=0x70&&k<=0x7b){
            buf[i++]='F';int n=k-0x70+1;
            if(n>=10)buf[i++]='1';
            buf[i++]=char('0'+n%10);
        }else if(k>=0x60&&k<=0x69){
            buf[i++]='N';buf[i++]='u';buf[i++]='m';buf[i++]=char('0'+k-0x60);
        }else if((k>='A'&&k<='Z')||(k>='0'&&k<='9')){
            buf[i++]=char(k);
        }else{
            buf[i++]='?';
        }
        buf[i]=0;return buf;
    }

    static ImGuiKey imkey(int k){
        if(k>=0x70&&k<=0x7b)return ImGuiKey(ImGuiKey_F1+k-0x70);
        if(k>='A'&&k<='Z')return ImGuiKey(ImGuiKey_A+k-'A');
        if(k>='0'&&k<='9')return ImGuiKey(ImGuiKey_0+k-'0');
        if(k>=0x60&&k<=0x69)return ImGuiKey(ImGuiKey_Keypad0+k-0x60);
        if(k==0x20)return ImGuiKey_Space;
        if(k==0x10)return ImGuiKey_LeftShift;
        if(k==0xC0)return ImGuiKey_GraveAccent;
        if(k==0x14)return ImGuiKey_CapsLock;
        return ImGuiKey(ImGuiKey_MouseMiddle+k-4);
    }

    // Only examine binding candidates while the settings button is listening.
    static int pressed(){
        if(ImGui::IsKeyPressed(ImGuiKey_Escape,false))return -1;
        if(ImGui::IsMouseClicked(ImGuiMouseButton_Middle)||ImGui::IsKeyPressed(ImGuiKey_MouseMiddle,false))return 4;
        if(ImGui::IsMouseClicked(3)||ImGui::IsKeyPressed(ImGuiKey_MouseX1,false))return 5;
        if(ImGui::IsMouseClicked(4)||ImGui::IsKeyPressed(ImGuiKey_MouseX2,false))return 6;
        if(ImGui::IsKeyPressed(ImGuiKey_Space,false))return 0x20;
        if(ImGui::IsKeyPressed(ImGuiKey_LeftShift,false)||ImGui::IsKeyPressed(ImGuiKey_RightShift,false))return 0x10;
        if(ImGui::IsKeyPressed(ImGuiKey_GraveAccent,false))return 0xC0;
        if(ImGui::IsKeyPressed(ImGuiKey_CapsLock,false))return 0x14;
        for(int k='0';k<='9';++k)if(ImGui::IsKeyPressed(imkey(k),false))return k;
        for(int k='A';k<='Z';++k)if(ImGui::IsKeyPressed(imkey(k),false))return k;
        for(int k=0x60;k<=0x69;++k)if(ImGui::IsKeyPressed(imkey(k),false))return k;
        for(int k=0x70;k<=0x7b;++k)if(ImGui::IsKeyPressed(imkey(k),false))return k;
        return 0;
    }

    static bool makeIniPath(const char* dir,const wchar_t* name,size_t nameBytes,wchar_t (&p)[1024]){
        if(!dir||!*dir)return false;
        int n=MultiByteToWideChar(65001,0,dir,-1,p,960);
        if(n<2)return false;
        while(n>1&&(p[n-2]=='\\'||p[n-2]=='/'))--n;
        if((size_t)(n-1)*sizeof(wchar_t)+nameBytes>sizeof(p))return false;
        memcpy(p+n-1,name,nameBytes);
        return true;
    }

    static bool path(const char* dir,wchar_t (&p)[1024]){
        const wchar_t tail[]=L"\\WalkerHotkeys.ini";
        return makeIniPath(dir,tail,sizeof(tail),p);
    }

    static bool writeInt(const wchar_t* file,const wchar_t* key,int val){
        wchar_t num[16]={};
        int i=15;
        bool neg=val<0;
        unsigned v=neg?(unsigned)(-val):(unsigned)val;
        do{num[--i]=wchar_t('0'+v%10);v/=10;}while(v);
        if(neg)num[--i]=L'-';
        return WritePrivateProfileStringW(L"Walker",key,num+i,file)!=0;
    }

    bool save(const char* dir)const{
        wchar_t file[1024];if(!path(dir,file))return false;
        int pair=(run<<8)|halt;
        return writeInt(file,L"Keys",pair);
    }

    void load(const char* dir){
        wchar_t file[1024];*this=Hotkeys{};
        if(!path(dir,file))return;
        unsigned pair=GetPrivateProfileIntW(L"Walker",L"Keys",0,file);
        if(pair>65535)return;
        Hotkeys saved{int(pair>>8),int(pair&255)};
        if(supported(saved.run)&&supported(saved.halt)&&saved.run!=saved.halt)*this=saved;
    }
};

enum MoveInputMode : int {
    MoveWasd = 0,
    MoveClickToMove = 1,
};

struct WalkerConfig {
    int inputMode=MoveWasd;   // 0=WASD (W/A/S/D), 1=Click to Move
    bool toggleMode=true;     // true=Toggle to run (default), false=Hold to run
    int primary=16;           // 'Q' (0..25 => A..Z)
    int secondary=0;          // 0=Off, 1..26 => A..Z
    bool bossRotation=true;
    bool secondaryRareBossOnly=true; // cast secondary (e.g. Thrashing Vines) only once on Rare / Unique / Boss
    int move=19;              // 'T' (used in Click to Move mode)
    int primarySlot=-1;       // -1=Auto/Unlinked, 0..15 => SkillBarSlot
    int secondarySlot=-1;     // -1=Auto/Unlinked, 0..15 => SkillBarSlot
    int radius=65;
    int delay=350;            // ms cast interval
    int castHoldMs=35;        // ms real key-hold duration so PoE2 registers every cast
    int look=24;
    int navMode=0;            // NavAuto

    // Kiting, Entangle & Ground Effect avoidance
    bool kiteEnabled=true;          // move away from close enemies / hazards while casting
    bool kiteAlwaysStrafe=false;    // optional: keep orbiting even at safe range (off by default to avoid unnecessary strafing)
    int kiteRange=32;               // desired safe spacing from enemies in grid cells
    bool continuousCast=true;       // hold Primary skill key while moving with WASD (simultaneous move+cast)
    bool entangleLead=true;         // predict moving enemies slightly for Entangle / ground AoE placement
    bool avoidGroundEffects=true;   // evade SDK GroundEffect & DeliriumBomb hazards

    // Dodge Roll avoidance
    bool dodgeEnabled=true;         // auto Dodge Roll to evade incoming damage/hazards
    int dodgeKey=0x20;              // default Space (0x20)
    int dodgeCooldownMs=1500;       // minimum cooldown between dodge rolls
    int dodgeDamagePct=12;          // HP+ES burst loss % threshold to trigger Dodge Roll
    bool dodgeOnHazard=true;        // dodge roll out of damaging ground effects
    bool dodgeOnThreat=true;        // dodge roll when boss/enemy telegraphs attack or crowds player

    // Looting priority (yields highest priority to Pick My Loot / external auto-looters)
    bool lootYieldEnabled=true;     // pause Walker so Pick My Loot grabs filter-visible drops first
    int lootRange=40;               // ground item detection radius in grid cells
    int lootWaitMs=650;             // wait window per loot drop / pickup event (ms)

    // Auto-interact with nearby Chests, Shrines, Effigies, Supplies (Pots/Urns/Breakables removed)
    bool interactEnabled=true;      // master switch for nearby world interactables
    int interactRange=45;           // detection/approach range in grid cells (up to 150)
    bool interactScreenRare=true;   // automatically walk to & open any on-screen Magic/Rare Chest, Supplies, or Shrine
    int interactKey=0;              // 0=Left Click (default), or VK code for Interact keybind
    bool interactShrines=true;      // click unused Shrines
    bool interactChests=true;       // click unopened Chests, Strongboxes, Caches, Supplies
    bool interactSpecial=true;      // click Effigies, Reliquaries, Azmeri Wisps

    // Endgame Mechanics (Essence, Expedition, Breach, Ritual, Delirium, Abyss, Incursion)
    bool mechEssence=true;          // click imprisoned Essence monsters / monoliths to release & kill
    bool mechExpedition=true;       // compute optimal explosive chain, place charges & detonate
    int expeditionCharges=5;        // number of Expedition explosive charges (default 5)
    int expeditionKey='V';          // PoE2 League Mechanic / Place Explosive hotkey (default V)
    bool mechBreach=true;           // open Breach hands & Clasped Hands
    bool mechRitual=true;           // activate Ritual Altars after clearing nearby monsters
    bool mechDelirium=true;         // walk through Delirium Mirrors
    bool mechAbyss=true;            // trigger Abyss cracks, follow pit, open Abyssal Troves
    bool mechIncursion=true;        // interact with Incursion / Vaal Temple devices & caches

    bool endgameOnly=false;
    bool backgroundWorker=true;     // offload entity scanning & A* pathfinding to background worker thread
    bool waitForCast=true;          // respect SDK ActorAction casting flag (tap-cast mode)
    bool preview=true;
    bool showRanges=true;           // toggleable world-space Combat / Kite / Interact cell radius rings
    bool mapRoute=true;
    bool showHud=true;
    int hudX=-1,hudY=-1; // fallback overlay pixels. POEFixer InfoWindow owns its own position.

    void clamp(){
        inputMode=high(0,low(1,inputMode));
        primary=high(0,low(25,primary));
        secondary=high(0,low(26,secondary));
        move=high(0,low(25,move));
        primarySlot=high(-1,low(15,primarySlot));
        secondarySlot=high(-1,low(15,secondarySlot));
        radius=high(12,low(140,radius));
        delay=high(80,low(2500,delay));
        castHoldMs=high(16,low(120,castHoldMs));
        look=high(8,low(48,look));
        navMode=high(0,low(3,navMode));
        kiteRange=high(12,low(70,kiteRange));
        if(!Hotkeys::supported(dodgeKey))dodgeKey=0x20;
        dodgeCooldownMs=high(500,low(5000,dodgeCooldownMs));
        dodgeDamagePct=high(3,low(50,dodgeDamagePct));
        lootRange=high(15,low(80,lootRange));
        lootWaitMs=high(200,low(2500,lootWaitMs));
        interactRange=high(10,low(150,interactRange));
        if(interactKey!=0&&!Hotkeys::supported(interactKey))interactKey=0;
        expeditionCharges=high(1,low(10,expeditionCharges));
        if(!Hotkeys::supported(expeditionKey))expeditionKey='V';
    }

    bool save(const char* dir)const{
        wchar_t file[1024];
        const wchar_t tail[]=L"\\Walker.ini";
        if(!Hotkeys::makeIniPath(dir,tail,sizeof(tail),file))return false;
        bool ok=true;
        ok&=Hotkeys::writeInt(file,L"InputMode",inputMode);
        ok&=Hotkeys::writeInt(file,L"ToggleMode",toggleMode?1:0);
        ok&=Hotkeys::writeInt(file,L"Primary",primary);
        ok&=Hotkeys::writeInt(file,L"Secondary",secondary);
        ok&=Hotkeys::writeInt(file,L"BossRotation",bossRotation?1:0);
        ok&=Hotkeys::writeInt(file,L"SecondaryRareBossOnly",secondaryRareBossOnly?1:0);
        ok&=Hotkeys::writeInt(file,L"Move",move);
        ok&=Hotkeys::writeInt(file,L"PrimarySlot",primarySlot);
        ok&=Hotkeys::writeInt(file,L"SecondarySlot",secondarySlot);
        ok&=Hotkeys::writeInt(file,L"Radius",radius);
        ok&=Hotkeys::writeInt(file,L"Delay",delay);
        ok&=Hotkeys::writeInt(file,L"CastHoldMs",castHoldMs);
        ok&=Hotkeys::writeInt(file,L"Look",look);
        ok&=Hotkeys::writeInt(file,L"NavMode",navMode);
        ok&=Hotkeys::writeInt(file,L"KiteEnabled",kiteEnabled?1:0);
        ok&=Hotkeys::writeInt(file,L"KiteAlwaysStrafe",kiteAlwaysStrafe?1:0);
        ok&=Hotkeys::writeInt(file,L"KiteRange",kiteRange);
        ok&=Hotkeys::writeInt(file,L"ContinuousCast",continuousCast?1:0);
        ok&=Hotkeys::writeInt(file,L"EntangleLead",entangleLead?1:0);
        ok&=Hotkeys::writeInt(file,L"AvoidGroundEffects",avoidGroundEffects?1:0);
        ok&=Hotkeys::writeInt(file,L"DodgeEnabled",dodgeEnabled?1:0);
        ok&=Hotkeys::writeInt(file,L"DodgeKey",dodgeKey);
        ok&=Hotkeys::writeInt(file,L"DodgeCooldownMs",dodgeCooldownMs);
        ok&=Hotkeys::writeInt(file,L"DodgeDamagePct",dodgeDamagePct);
        ok&=Hotkeys::writeInt(file,L"DodgeOnHazard",dodgeOnHazard?1:0);
        ok&=Hotkeys::writeInt(file,L"DodgeOnThreat",dodgeOnThreat?1:0);
        ok&=Hotkeys::writeInt(file,L"LootYieldEnabled",lootYieldEnabled?1:0);
        ok&=Hotkeys::writeInt(file,L"LootRange",lootRange);
        ok&=Hotkeys::writeInt(file,L"LootWaitMs",lootWaitMs);
        ok&=Hotkeys::writeInt(file,L"InteractEnabled",interactEnabled?1:0);
        ok&=Hotkeys::writeInt(file,L"InteractRange",interactRange);
        ok&=Hotkeys::writeInt(file,L"InteractScreenRare",interactScreenRare?1:0);
        ok&=Hotkeys::writeInt(file,L"InteractKey",interactKey);
        ok&=Hotkeys::writeInt(file,L"InteractShrines",interactShrines?1:0);
        ok&=Hotkeys::writeInt(file,L"InteractChests",interactChests?1:0);
        ok&=Hotkeys::writeInt(file,L"InteractSpecial",interactSpecial?1:0);
        ok&=Hotkeys::writeInt(file,L"MechEssence",mechEssence?1:0);
        ok&=Hotkeys::writeInt(file,L"MechExpedition",mechExpedition?1:0);
        ok&=Hotkeys::writeInt(file,L"ExpeditionCharges",expeditionCharges);
        ok&=Hotkeys::writeInt(file,L"ExpeditionKey",expeditionKey);
        ok&=Hotkeys::writeInt(file,L"MechBreach",mechBreach?1:0);
        ok&=Hotkeys::writeInt(file,L"MechRitual",mechRitual?1:0);
        ok&=Hotkeys::writeInt(file,L"MechDelirium",mechDelirium?1:0);
        ok&=Hotkeys::writeInt(file,L"MechAbyss",mechAbyss?1:0);
        ok&=Hotkeys::writeInt(file,L"MechIncursion",mechIncursion?1:0);
        ok&=Hotkeys::writeInt(file,L"EndgameOnly",endgameOnly?1:0);
        ok&=Hotkeys::writeInt(file,L"BackgroundWorker",backgroundWorker?1:0);
        ok&=Hotkeys::writeInt(file,L"WaitForCast",waitForCast?1:0);
        ok&=Hotkeys::writeInt(file,L"Preview",preview?1:0);
        ok&=Hotkeys::writeInt(file,L"ShowRanges",showRanges?1:0);
        ok&=Hotkeys::writeInt(file,L"MapRoute",mapRoute?1:0);
        ok&=Hotkeys::writeInt(file,L"ShowHud",showHud?1:0);
        ok&=Hotkeys::writeInt(file,L"HudX",hudX);
        ok&=Hotkeys::writeInt(file,L"HudY",hudY);
        return ok;
    }

    void load(const char* dir){
        *this=WalkerConfig{};
        wchar_t file[1024];
        const wchar_t tail[]=L"\\Walker.ini";
        if(!Hotkeys::makeIniPath(dir,tail,sizeof(tail),file))return;
        inputMode         =(int)GetPrivateProfileIntW(L"Walker",L"InputMode",inputMode,file);
        toggleMode        =GetPrivateProfileIntW(L"Walker",L"ToggleMode",toggleMode?1:0,file)!=0;
        primary           =(int)GetPrivateProfileIntW(L"Walker",L"Primary",primary,file);
        secondary         =(int)GetPrivateProfileIntW(L"Walker",L"Secondary",secondary,file);
        bossRotation=GetPrivateProfileIntW(L"Walker",L"BossRotation",bossRotation?1:0,file)!=0;
        secondaryRareBossOnly=GetPrivateProfileIntW(L"Walker",L"SecondaryRareBossOnly",secondaryRareBossOnly?1:0,file)!=0;
        move              =(int)GetPrivateProfileIntW(L"Walker",L"Move",move,file);
        primarySlot       =(int)GetPrivateProfileIntW(L"Walker",L"PrimarySlot",primarySlot,file);
        secondarySlot     =(int)GetPrivateProfileIntW(L"Walker",L"SecondarySlot",secondarySlot,file);
        radius            =(int)GetPrivateProfileIntW(L"Walker",L"Radius",radius,file);
        delay             =(int)GetPrivateProfileIntW(L"Walker",L"Delay",delay,file);
        castHoldMs        =(int)GetPrivateProfileIntW(L"Walker",L"CastHoldMs",castHoldMs,file);
        look              =(int)GetPrivateProfileIntW(L"Walker",L"Look",look,file);
        navMode           =(int)GetPrivateProfileIntW(L"Walker",L"NavMode",navMode,file);
        kiteEnabled       =GetPrivateProfileIntW(L"Walker",L"KiteEnabled",kiteEnabled?1:0,file)!=0;
        kiteAlwaysStrafe  =GetPrivateProfileIntW(L"Walker",L"KiteAlwaysStrafe",kiteAlwaysStrafe?1:0,file)!=0;
        kiteRange         =(int)GetPrivateProfileIntW(L"Walker",L"KiteRange",kiteRange,file);
        continuousCast    =GetPrivateProfileIntW(L"Walker",L"ContinuousCast",continuousCast?1:0,file)!=0;
        entangleLead      =GetPrivateProfileIntW(L"Walker",L"EntangleLead",entangleLead?1:0,file)!=0;
        avoidGroundEffects=GetPrivateProfileIntW(L"Walker",L"AvoidGroundEffects",avoidGroundEffects?1:0,file)!=0;
        dodgeEnabled      =GetPrivateProfileIntW(L"Walker",L"DodgeEnabled",dodgeEnabled?1:0,file)!=0;
        dodgeKey          =(int)GetPrivateProfileIntW(L"Walker",L"DodgeKey",dodgeKey,file);
        dodgeCooldownMs   =(int)GetPrivateProfileIntW(L"Walker",L"DodgeCooldownMs",dodgeCooldownMs,file);
        dodgeDamagePct    =(int)GetPrivateProfileIntW(L"Walker",L"DodgeDamagePct",dodgeDamagePct,file);
        dodgeOnHazard     =GetPrivateProfileIntW(L"Walker",L"DodgeOnHazard",dodgeOnHazard?1:0,file)!=0;
        dodgeOnThreat     =GetPrivateProfileIntW(L"Walker",L"DodgeOnThreat",dodgeOnThreat?1:0,file)!=0;
        lootYieldEnabled  =GetPrivateProfileIntW(L"Walker",L"LootYieldEnabled",lootYieldEnabled?1:0,file)!=0;
        lootRange         =(int)GetPrivateProfileIntW(L"Walker",L"LootRange",lootRange,file);
        lootWaitMs        =(int)GetPrivateProfileIntW(L"Walker",L"LootWaitMs",lootWaitMs,file);
        interactEnabled   =GetPrivateProfileIntW(L"Walker",L"InteractEnabled",interactEnabled?1:0,file)!=0;
        interactRange     =(int)GetPrivateProfileIntW(L"Walker",L"InteractRange",interactRange,file);
        interactScreenRare=GetPrivateProfileIntW(L"Walker",L"InteractScreenRare",interactScreenRare?1:0,file)!=0;
        interactKey       =(int)GetPrivateProfileIntW(L"Walker",L"InteractKey",interactKey,file);
        interactShrines   =GetPrivateProfileIntW(L"Walker",L"InteractShrines",interactShrines?1:0,file)!=0;
        interactChests    =GetPrivateProfileIntW(L"Walker",L"InteractChests",interactChests?1:0,file)!=0;
        interactSpecial   =GetPrivateProfileIntW(L"Walker",L"InteractSpecial",interactSpecial?1:0,file)!=0;
        mechEssence       =GetPrivateProfileIntW(L"Walker",L"MechEssence",mechEssence?1:0,file)!=0;
        mechExpedition    =GetPrivateProfileIntW(L"Walker",L"MechExpedition",mechExpedition?1:0,file)!=0;
        expeditionCharges =(int)GetPrivateProfileIntW(L"Walker",L"ExpeditionCharges",expeditionCharges,file);
        expeditionKey     =(int)GetPrivateProfileIntW(L"Walker",L"ExpeditionKey",expeditionKey,file);
        mechBreach        =GetPrivateProfileIntW(L"Walker",L"MechBreach",mechBreach?1:0,file)!=0;
        mechRitual        =GetPrivateProfileIntW(L"Walker",L"MechRitual",mechRitual?1:0,file)!=0;
        mechDelirium      =GetPrivateProfileIntW(L"Walker",L"MechDelirium",mechDelirium?1:0,file)!=0;
        mechAbyss         =GetPrivateProfileIntW(L"Walker",L"MechAbyss",mechAbyss?1:0,file)!=0;
        mechIncursion     =GetPrivateProfileIntW(L"Walker",L"MechIncursion",mechIncursion?1:0,file)!=0;
        endgameOnly       =GetPrivateProfileIntW(L"Walker",L"EndgameOnly",endgameOnly?1:0,file)!=0;
        backgroundWorker  =GetPrivateProfileIntW(L"Walker",L"BackgroundWorker",backgroundWorker?1:0,file)!=0;
        waitForCast       =GetPrivateProfileIntW(L"Walker",L"WaitForCast",waitForCast?1:0,file)!=0;
        preview           =GetPrivateProfileIntW(L"Walker",L"Preview",preview?1:0,file)!=0;
        showRanges        =GetPrivateProfileIntW(L"Walker",L"ShowRanges",showRanges?1:0,file)!=0;
        mapRoute          =GetPrivateProfileIntW(L"Walker",L"MapRoute",mapRoute?1:0,file)!=0;
        showHud           =GetPrivateProfileIntW(L"Walker",L"ShowHud",showHud?1:0,file)!=0;
        hudX=(int)GetPrivateProfileIntW(L"Walker",L"HudX",-1,file);
        hudY=(int)GetPrivateProfileIntW(L"Walker",L"HudY",-1,file);
        if(hudX<0||hudY<0)hudX=hudY=-1;
        clamp();
    }
};
