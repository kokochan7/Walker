#pragma once
struct Cell {int x,y;};
static inline int ab(int a){return a<0?-a:a;}
static inline int sq(int a){return a*a;}
static inline int dist(Cell a,Cell b){return sq(a.x-b.x)+sq(a.y-b.y);}
static inline bool same(Cell a,Cell b){return a.x==b.x&&a.y==b.y;}
static inline int low(int a,int b){return a<b?a:b;}
static inline int high(int a,int b){return a>b?a:b;}
static inline float clampf(float v,float lo,float hi){return v<lo?lo:(v>hi?hi:v);}
static inline char fold(char c){return c>='A'&&c<='Z'?char(c+32):c=='\\'?'/':c;}

static inline bool glob(const char* p,const char* s){
    if(!p||!s)return false;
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

static inline bool containsCI(const char* hay,const char* needle){
    if(!hay||!needle||!*needle)return false;
    for(const char* h=hay;*h;++h){
        const char* a=h;const char* b=needle;
        while(*a&&*b&&fold(*a)==fold(*b)){++a;++b;}
        if(!*b)return true;
    }
    return false;
}

static inline const char* pathBasename(const char* path){
    if(!path)return "";
    const char* last=path;
    for(const char* p=path;*p;++p)if(*p=='/'||*p=='\\')last=p+1;
    return last;
}

static inline void copyText(char* out,int n,const char* in){
    if(!out||n<=0)return;
    if(!in){out[0]=0;return;}
    int k=0;while(k<n-1 && in[k]){out[k]=in[k];++k;}out[k]=0;
}

// AltRadar uses .tdtx:[] for tiles with no subcell override.
static inline void normalize(char* p){
    for(;*p;p++){if(*p==':'){*p=0;break;} *p=fold(*p);}
}

struct Rule {char area[96],path[320];};

struct Targets {
    Rule rules[256];
    int count=0;
    Rule roomRules[128];
    int roomCount=0;
    bool altRadarLoaded=false;

    // Parse flat arrays of objects in AltRadar's endgame.json (tile targets).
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

    // Parse optional host/AltRadar room_targets.json entries (RoomPattern / Pattern + Name/Label/Area).
    bool parseRooms(const char* p) {
        roomCount=0;int depth=0;
        char key[80]={},area[96]={},pat[320]={},name[80]={},word[512]={};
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
                if(!after) copyText(key,80,word);
                else if(!strcmp(key,"RoomPattern")||!strcmp(key,"Pattern")||!strcmp(key,"Path"))
                    copyText(pat,320,word);
                else if(!strcmp(key,"Area")||!strcmp(key,"AreaId")||!strcmp(key,"AreaPattern"))
                    copyText(area,96,word);
                else if(!strcmp(key,"Name")||!strcmp(key,"Label")||!strcmp(key,"Type"))
                    copyText(name,80,word);
            }else if(c=='{'){
                ++depth;enabled=true;after=false;pat[0]=name[0]=key[0]=0;copyText(area,96,"*");
            }else if(c=='}'){
                if(enabled&&pat[0]&&(glob("*boss*",name)||glob("*arena*",name)||glob("*boss*",pat)||glob("*arena*",pat))){
                    if(roomCount<128){
                        auto& r=roomRules[roomCount++];
                        copyText(r.area,96,area[0]?area:"*");
                        copyText(r.path,320,pat);
                    }
                }
                if(--depth<0)return false;
            }else if(c==':')after=true;
            else if(c==',')after=false;
            else if(c=='f'&&after&&!strcmp(key,"Enabled")&&!strncmp(p,"alse",4))enabled=false;
        }
        return roomCount>0;
    }

    static bool readFileUtf8(const wchar_t* file,char*& data,DWORD& len){
        data=nullptr;len=0;
        HANDLE f=CreateFileW(file,0x80000000,7,nullptr,3,0,nullptr);
        if(f==(HANDLE)(intptr_t)-1)return false;
        DWORD hi=0,read=0;len=GetFileSize(f,&hi);
        data=(!hi&&len>0&&len<=2097152)?(char*)malloc(len+1):nullptr;
        bool ok=data&&ReadFile(f,data,len,&read,nullptr)&&len==read;
        CloseHandle(f);
        if(ok)data[len]=0;
        else{free(data);data=nullptr;len=0;}
        return ok;
    }

    static bool buildRelativePath(const char* dir,const wchar_t* tail,size_t tailBytes,wchar_t (&file)[1024]){
        if(!dir||!*dir)return false;
        int n=MultiByteToWideChar(65001,0,dir,-1,file,900);
        if(n<2)return false;
        while(n>1&&(file[n-2]=='\\'||file[n-2]=='/'))--n;
        if((size_t)(n-1)*sizeof(wchar_t)+tailBytes>sizeof(file))return false;
        memcpy(file+n-1,tail,tailBytes);
        return true;
    }

    bool load(const char* dir){
        count=0;roomCount=0;altRadarLoaded=false;
        wchar_t file[1024];
        // 1. Load AltRadar endgame.json tile targets if available.
        const wchar_t tileTail[]=L"\\..\\AltRadar\\config\\targets\\endgame.json";
        if(buildRelativePath(dir,tileTail,sizeof(tileTail),file)){
            char* data=nullptr;DWORD len=0;
            if(readFileUtf8(file,data,len)){
                altRadarLoaded=parse(data);
                if(!altRadarLoaded)count=0;
                free(data);
            }
        }
        // 2. Try loading room_targets.json from host Resources or sibling Radar folders.
        const wchar_t roomTail1[]=L"\\..\\..\\Resources\\radar\\room_targets.json";
        const wchar_t roomTail2[]=L"\\..\\AltRadar\\config\\room_targets.json";
        char* rdata=nullptr;DWORD rlen=0;
        if(buildRelativePath(dir,roomTail1,sizeof(roomTail1),file)&&readFileUtf8(file,rdata,rlen)){
            parseRooms(rdata);free(rdata);
        }else if(buildRelativePath(dir,roomTail2,sizeof(roomTail2),file)&&readFileUtf8(file,rdata,rlen)){
            parseRooms(rdata);free(rdata);
        }
        return altRadarLoaded;
    }

    bool matches(char* name,const char* area) const {
        normalize(name);
        if(!strstr(name,".tdtx"))return false;
        for(int i=0;i<count;i++){
            const auto& r=rules[i];
            if((r.area[0]=='*'||glob(r.area,area))&&glob(r.path,name))return true;
        }
        // Built-in fallback when AltRadar endgame.json is not present.
        if(count==0){
            if(glob("*boss*",name)||glob("*arena*",name))return true;
        }
        return false;
    }

    // Match AreaGraph room resource paths (.arm) from HostAbi::enumerate_area_rooms.
    bool matchesRoom(const char* roomName,const char* area) const {
        if(!roomName||!*roomName)return false;
        for(int i=0;i<roomCount;i++){
            const auto& r=roomRules[i];
            if((r.area[0]=='*'||glob(r.area,area))&&glob(r.path,roomName))return true;
        }
        // Built-in PoE2 boss/arena room patterns.
        return glob("*boss*",roomName)||glob("*arena*",roomName)||glob("*pinnacle*",roomName);
    }
};
