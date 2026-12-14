#pragma once
// A binding is one Windows virtual key. Never save the armed state.
extern "C" {
__declspec(dllimport) unsigned GetPrivateProfileIntW(const wchar_t*,const wchar_t*,int,const wchar_t*);
__declspec(dllimport) int WritePrivateProfileStringW(const wchar_t*,const wchar_t*,const wchar_t*,const wchar_t*);
}
struct Hotkeys {
    static constexpr int defaultRun=0x77,defaultStop=0x79;
    int run=defaultRun,halt=defaultStop;
    static bool supported(int k){
        return (k>=0x70&&k<=0x7b)||(k>='A'&&k<='Z')||(k>='0'&&k<='9')||
               (k>=0x60&&k<=0x69)||(k>=4&&k<=6);
    }
    bool valid(int a,int b,int move)const{
        return supported(run)&&supported(halt)&&run!=halt&&run!=a&&run!=b&&run!=move&&
            halt!=a&&halt!=b&&halt!=move&&a!=move&&(!b||(a!=b&&move!=b));
    }
    static const char* label(int k,char (&buf)[12]){
        if(k==4)return "Middle";
        if(k==5)return "Mouse 4";
        if(k==6)return "Mouse 5";
        int i=0;
        if(k>=0x70&&k<=0x7b){
            buf[i++]='F';int n=k-0x70+1;
            if(n>=10)buf[i++]='1';
            buf[i++]=char('0'+n%10);
        }else if(k>=0x60&&k<=0x69){
            buf[i++]='N';buf[i++]='u';buf[i++]='m';buf[i++]=char('0'+k-0x60);
        }else buf[i++]=char(k);
        buf[i]=0;return buf;
    }
    static ImGuiKey imkey(int k){
        if(k>=0x70&&k<=0x7b)return ImGuiKey(ImGuiKey_F1+k-0x70);
        if(k>='A'&&k<='Z')return ImGuiKey(ImGuiKey_A+k-'A');
        if(k>='0'&&k<='9')return ImGuiKey(ImGuiKey_0+k-'0');
        if(k>=0x60&&k<=0x69)return ImGuiKey(ImGuiKey_Keypad0+k-0x60);
        return ImGuiKey(ImGuiKey_MouseMiddle+k-4);
    }
    // Only examine binding candidates while the settings button is listening.
    static int pressed(){
        if(ImGui::IsKeyPressed(ImGuiKey_Escape,false))return -1;
        for(int k=4;k<=0x7b;k++)if(supported(k)&&ImGui::IsKeyPressed(imkey(k),false))return k;
        return 0;
    }
    static bool path(const char* dir,wchar_t* p){
        if(!dir||!*dir)return false;
        int n=MultiByteToWideChar(65001,0,dir,-1,p,990);
        if(n<2)return false;
        while(n>1&&(p[n-2]=='\\'||p[n-2]=='/'))--n;
        const wchar_t tail[]=L"\\WalkerHotkeys.ini";
        memcpy(p+n-1,tail,sizeof(tail));return true;
    }
    bool save(const char* dir)const{
        wchar_t file[1024];if(!path(dir,file))return false;
        // Store the pair in one write so that a partial edit cannot swap roles.
        int pair=(run<<8)|halt;wchar_t num[6]={};int i=5;
        do{num[--i]=wchar_t('0'+pair%10);pair/=10;}while(pair);
        return WritePrivateProfileStringW(L"Walker",L"Keys",num+i,file)!=0;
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

