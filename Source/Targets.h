#pragma once
struct Cell {int x,y;};
static int ab(int a){return a<0?-a:a;}
static int sq(int a){return a*a;}
static int dist(Cell a,Cell b){return sq(a.x-b.x)+sq(a.y-b.y);}
static bool same(Cell a,Cell b){return a.x==b.x&&a.y==b.y;}
static int low(int a,int b){return a<b?a:b;}
static int high(int a,int b){return a>b?a:b;}
static char fold(char c){return c>='A'&&c<='Z'?char(c+32):c=='\\'?'/':c;}
static bool glob(const char* p,const char* s){
    const char *star=nullptr,*retry=nullptr;
    while(*s){
        if(*p=='*'){star=++p;retry=s;}
        else if(*p=='?'||fold(*p)==fold(*s)){++p;++s;}
        else if(star){p=star;s=++retry;}
        else return false;
    }
    while(*p=='*')++p;
    return !*p;
}
static void copyText(char* out,int n,const char* in){
    int k=0;while(k<n-1 && in[k]){out[k]=in[k];++k;}out[k]=0;
}
// AltRadar uses .tdtx:[] for tiles with no subcell override.
static void normalize(char* p){
    for(;*p;p++){if(*p==':'){*p=0;break;} *p=fold(*p);}
}
struct Rule {char area[96],path[320];};
struct Targets {
    Rule rules[256];int count;
    // Parse the flat arrays of objects in AltRadar's endgame.json.
    // Separators inside JSON strings are ignored. Reject malformed or oversized input.
    bool parse(const char* p) {
        count=0;int depth=0,arrays=0;
        char group[96]={},key[80]={},name[80]={},path[320]={},word[512]={};
        bool enabled=true,after=false;
        while(*p){
            char c=*p++;
            if(c=='"'){
                int i=0;
                while(*p&&*p!='"'){
                    if(*p=='\\'){++p;if(!*p)return false;}
                    if(i<511)word[i++]=*p;
                    ++p;
                }
                if(!*p)return false;
                ++p;word[i]=0;
                if(depth==1&&!arrays)copyText(group,96,word);
                if(depth==2&&arrays==1){
                    if(!after) copyText(key,80,word);
                    else if(!strcmp(key,"Name"))copyText(name,80,word);
                    else if(!strcmp(key,"Path")&&i<320)copyText(path,320,word);
                }
            }else if(c=='{'){
                if(++depth==2){enabled=true;after=false;path[0]=name[0]=key[0]=0;}
            }else if(c=='}'){
                if(depth==2&&arrays==1&&enabled&&group[0]&&path[0]&&!strcmp(name,"Boss")){
                    if(count>=256)return false;
                    normalize(path);auto& r=rules[count++];
                    copyText(r.area,96,group);copyText(r.path,320,path);
                }
                if(--depth<0)return false;
            }else if(c=='[')++arrays;
            else if(c==']'){if(--arrays<0)return false;}
            else if(c==':')after=true;
            else if(c==',')after=false;
            else if(c=='f'&&after&&!strcmp(key,"Enabled")&&!strncmp(p,"alse",4))enabled=false;
        }
        return count>0&&!arrays&&!depth;
    }
    bool load(const char* dir){
        count=0; wchar_t file[1024];if(!dir||!*dir)return false;
        int n=MultiByteToWideChar(65001,0,dir,-1,file,930);
        if(n<2)return false;
        while(n>1&&(file[n-2]=='\\'||file[n-2]=='/'))--n;
        const wchar_t tail[]=L"\\..\\AltRadar\\config\\targets\\endgame.json";
        memcpy(file+n-1,tail,sizeof(tail));
        HANDLE f=CreateFileW(file,0x80000000,7,nullptr,3,0,nullptr);
        if(f==(HANDLE)(intptr_t)-1)return false;
        DWORD hi=0,len=GetFileSize(f,&hi),read=0;
        char* data=(!hi&&len>0&&len<=2097152)?(char*)malloc(len+1):nullptr;
        bool ok=data&&ReadFile(f,data,len,&read,nullptr)&&len==read;CloseHandle(f);
        if(ok){data[len]=0;ok=parse(data);}
        free(data);if(!ok)count=0;
        return ok;
    }
    bool matches(char* name,const char* area) const {
        normalize(name);
        if(!strstr(name,".tdtx"))return false;
        for(int i=0;i<count;i++){
            const auto& r=rules[i];
            if((r.area[0]=='*'||glob(r.area,area))&&glob(r.path,name))return true;
        }
        return false;
    }
};

