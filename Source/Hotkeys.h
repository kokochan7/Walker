#pragma once
// Hotkeys & persistent configuration for Walker.

struct Hotkeys {
    static constexpr int defaultRun=0x77,defaultStop=0x79; // F8, F10
    int run=defaultRun,halt=defaultStop;

    static bool supported(int k){
        return (k>=0x70&&k<=0x7b)||(k>='A'&&k<='Z')||(k>='0'&&k<='9')||
               (k>=0x60&&k<=0x69)||(k>=4&&k<=6)||k==0x20||k==0xC0||k==0x14;
    }

    bool valid(int a,int b,int move)const{
        return supported(run)&&supported(halt)&&run!=halt&&run!=a&&run!=b&&run!=move&&
            halt!=a&&halt!=b&&halt!=move&&a!=move&&(!b||(a!=b&&move!=b));
    }

    bool validWasd(int a,int b)const{
        auto isWasd=[](int k){return k=='W'||k=='A'||k=='S'||k=='D';};
        return supported(run)&&supported(halt)&&run!=halt&&
            !isWasd(run)&&!isWasd(halt)&&!isWasd(a)&&(!b||!isWasd(b))&&
            run!=a&&run!=b&&halt!=a&&halt!=b&&(!b||a!=b);
    }

    static const char* label(int k,char (&buf)[16]){
        if(k==4)return "Middle";
        if(k==5)return "Mouse 4";
        if(k==6)return "Mouse 5";
        if(k==0x20)return "Space";
        if(k==0xC0)return "` (Tilde)";
        if(k==0x14)return "CapsLock";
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
    int inputMode=MoveWasd; // 0=WASD (W/A/S/D), 1=Click to Move
    int primary=16;         // 'Q' (0..25 => A..Z)
    int secondary=0;        // 0=Off, 1..26 => A..Z
    int move=19;            // 'T' (used in Click to Move mode)
    int primarySlot=-1;     // -1=Auto/Unlinked, 0..15 => SkillBarSlot
    int secondarySlot=-1;   // -1=Auto/Unlinked, 0..15 => SkillBarSlot
    int radius=65;
    int delay=350;          // ms cast interval
    int moveDelay=180;      // ms move tap interval (when Click-to-Move + tap mode)
    int castHoldMs=35;      // ms real key-hold duration so PoE2 registers every cast
    int look=24;
    int navMode=0;          // NavAuto
    bool endgameOnly=false;
    bool holdToMove=true;   // smooth continuous move-key hold in Click-to-Move mode
    bool waitForCast=true;  // respect SDK ActorAction casting flag
    bool preview=true;
    bool mapRoute=true;
    bool showHud=true;

    void clamp(){
        inputMode=high(0,low(1,inputMode));
        primary=high(0,low(25,primary));
        secondary=high(0,low(26,secondary));
        move=high(0,low(25,move));
        primarySlot=high(-1,low(15,primarySlot));
        secondarySlot=high(-1,low(15,secondarySlot));
        radius=high(12,low(140,radius));
        delay=high(80,low(2500,delay));
        moveDelay=high(80,low(600,moveDelay));
        castHoldMs=high(16,low(120,castHoldMs));
        look=high(8,low(48,look));
        navMode=high(0,low(3,navMode));
    }

    bool save(const char* dir)const{
        wchar_t file[1024];
        const wchar_t tail[]=L"\\Walker.ini";
        if(!Hotkeys::makeIniPath(dir,tail,sizeof(tail),file))return false;
        bool ok=true;
        ok&=Hotkeys::writeInt(file,L"InputMode",inputMode);
        ok&=Hotkeys::writeInt(file,L"Primary",primary);
        ok&=Hotkeys::writeInt(file,L"Secondary",secondary);
        ok&=Hotkeys::writeInt(file,L"Move",move);
        ok&=Hotkeys::writeInt(file,L"PrimarySlot",primarySlot);
        ok&=Hotkeys::writeInt(file,L"SecondarySlot",secondarySlot);
        ok&=Hotkeys::writeInt(file,L"Radius",radius);
        ok&=Hotkeys::writeInt(file,L"Delay",delay);
        ok&=Hotkeys::writeInt(file,L"MoveDelay",moveDelay);
        ok&=Hotkeys::writeInt(file,L"CastHoldMs",castHoldMs);
        ok&=Hotkeys::writeInt(file,L"Look",look);
        ok&=Hotkeys::writeInt(file,L"NavMode",navMode);
        ok&=Hotkeys::writeInt(file,L"EndgameOnly",endgameOnly?1:0);
        ok&=Hotkeys::writeInt(file,L"HoldToMove",holdToMove?1:0);
        ok&=Hotkeys::writeInt(file,L"WaitForCast",waitForCast?1:0);
        ok&=Hotkeys::writeInt(file,L"Preview",preview?1:0);
        ok&=Hotkeys::writeInt(file,L"MapRoute",mapRoute?1:0);
        ok&=Hotkeys::writeInt(file,L"ShowHud",showHud?1:0);
        return ok;
    }

    void load(const char* dir){
        *this=WalkerConfig{};
        wchar_t file[1024];
        const wchar_t tail[]=L"\\Walker.ini";
        if(!Hotkeys::makeIniPath(dir,tail,sizeof(tail),file))return;
        inputMode    =(int)GetPrivateProfileIntW(L"Walker",L"InputMode",inputMode,file);
        primary      =(int)GetPrivateProfileIntW(L"Walker",L"Primary",primary,file);
        secondary    =(int)GetPrivateProfileIntW(L"Walker",L"Secondary",secondary,file);
        move         =(int)GetPrivateProfileIntW(L"Walker",L"Move",move,file);
        primarySlot  =(int)GetPrivateProfileIntW(L"Walker",L"PrimarySlot",primarySlot,file);
        secondarySlot=(int)GetPrivateProfileIntW(L"Walker",L"SecondarySlot",secondarySlot,file);
        radius       =(int)GetPrivateProfileIntW(L"Walker",L"Radius",radius,file);
        delay        =(int)GetPrivateProfileIntW(L"Walker",L"Delay",delay,file);
        moveDelay    =(int)GetPrivateProfileIntW(L"Walker",L"MoveDelay",moveDelay,file);
        castHoldMs   =(int)GetPrivateProfileIntW(L"Walker",L"CastHoldMs",castHoldMs,file);
        look         =(int)GetPrivateProfileIntW(L"Walker",L"Look",look,file);
        navMode      =(int)GetPrivateProfileIntW(L"Walker",L"NavMode",navMode,file);
        endgameOnly  =GetPrivateProfileIntW(L"Walker",L"EndgameOnly",endgameOnly?1:0,file)!=0;
        holdToMove   =GetPrivateProfileIntW(L"Walker",L"HoldToMove",holdToMove?1:0,file)!=0;
        waitForCast  =GetPrivateProfileIntW(L"Walker",L"WaitForCast",waitForCast?1:0,file)!=0;
        preview      =GetPrivateProfileIntW(L"Walker",L"Preview",preview?1:0,file)!=0;
        mapRoute     =GetPrivateProfileIntW(L"Walker",L"MapRoute",mapRoute?1:0,file)!=0;
        showHud      =GetPrivateProfileIntW(L"Walker",L"ShowHud",showHud?1:0,file)!=0;
        clamp();
    }
};
