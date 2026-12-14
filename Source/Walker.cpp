#include "Win.h"
#include "Logic.h"
#include "Hotkeys.h"
#include "Marker.h"
static constexpr char version[]="1.0.3";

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
static bool down(int k){return (GetAsyncKeyState(k)&0x8000)!=0;}
static bool blocked(int halt){
    return down(halt)||down(0x1b)||down(13)||down(9)||down(16)||down(17)||down(18)||
           down(0x5b)||down(0x5c)||down(1)||down(2);
}
static bool focused(const SnapshotAbi& s){
    DWORD pid=0;
    return s.game_window&&s.game_window==GetForegroundWindow()&&
        GetWindowThreadProcessId(s.game_window,&pid)&&pid==s.process_id&&pid;
}
static bool packet(const Logic& b,int key,const Hotkeys& bind){
    const auto& s=b.snap;
    RGRect rect{};RGPoint offset{};
    if(!focused(s)||!GetClientRect(s.game_window,&rect)||!ClientToScreen(s.game_window,&offset)
        ||rect.r!=s.screen_width||rect.b!=s.screen_height||!b.safePoint(b.aimX,b.aimY))return false;
    int w=GetSystemMetrics(78),h=GetSystemMetrics(79);
    int x=offset.x+int(b.aimX)-GetSystemMetrics(76),y=offset.y+int(b.aimY)-GetSystemMetrics(77);
    if(x<0||y<0||x>=w||y>=h)return false;
    RGInput input[3]={};
    input[0].m.x=long((65536LL*x+32768)/w);input[0].m.y=long((65536LL*y+32768)/h);
    input[0].m.flags=0xC001;
    input[1].type=input[2].type=1;
    input[1].k.key=input[2].k.key=(unsigned short)key;input[2].k.flags=2;
    if(blocked(bind.halt)||down(key)||!down(bind.run)||b.h->game.is_menu_visible()||!focused(s))return false;
    unsigned sent=SendInput(3,input,sizeof(RGInput));
    if(sent==2)SendInput(1,&input[2],sizeof(RGInput));
    return sent==3;
}
struct Walker final:PluginV6 {
    Logic b{};
    ImGuiContext* gui=nullptr;
    char dir[1400]={};
    int primary=16,secondary=0,move=19,delay=450,moveDelay=220;
    Hotkeys bind{};
    int capture=0;
    const char* note=nullptr;
    bool armed=false,preview=true,released=false,second=false,live=false;
    U64 next=0,lastFrame=0,lastTick=0,progressAt=0,stamp=0,stampAt=0,settingsUntil=0;
    Cell anchor{};
    int lastIntent=0;unsigned lastId=0;
    const char* fault=nullptr;
    const char* GetName()const override {return "Walker";}
    void stop(const char* why=nullptr){
        armed=released=second=false;lastIntent=0;lastId=0;progressAt=0;next=0;fault=why;
    }
    void reload(){
        stop();b.reset();
        b.status=b.targets.load(dir)?"Waiting for map":"AltRadar configuration unavailable";
    }
    void OnEnable(bool)override{
        if(gui)ImGui::SetCurrentContext(gui);
        if(!b.h)return;
        if(!b.route)b.route=(Route*)calloc(1,sizeof(Route));
        if(!b.route){fault="Unable to reserve path memory";return;}
        bind.load(dir);capture=0;note=nullptr;
        b.radius=65;b.look=24;live=true;lastFrame=lastTick=stamp=stampAt=0;reload();
    }
    void OnDisable()override{
        stop();b.reset();free(b.route);b.route=nullptr;live=false;
    }
    ~Walker()override{OnDisable();}
    bool WantsOverlay()const override{return true;}
    void SaveSettings()override{} // Session-only. Never persist an armed state.
    bool validKeys()const{return bind.valid('A'+primary,secondary?'A'+secondary-1:0,'A'+move);}
    void hotkeyPanel(){
        if(capture){
            int k=Hotkeys::pressed();
            if(k){
                if(k>0){
                    Hotkeys old=bind;
                    if(capture==1)bind.run=k;else bind.halt=k;
                    if(!validKeys()){
                        bind=old;note="Key already used. Choose a different key.";
                    }else note="Keys changed. Use Save hotkeys to keep them.";
                }else note="Binding cancelled.";
                capture=0;stop();
            }
        }
        char a[12],bkey[12];
        if(ImGui::Button("Hold to run")){stop();capture=1;note=nullptr;}
        ImGui::SameLine();ImGui::TextUnformatted(capture==1?"Press key...":Hotkeys::label(bind.run,a));
        ImGui::SameLine();
        if(ImGui::Button("Emergency stop")){stop();capture=2;note=nullptr;}
        ImGui::SameLine();ImGui::TextUnformatted(capture==2?"Press key...":Hotkeys::label(bind.halt,bkey));
        if(ImGui::Button("Reset hotkeys")){stop();capture=0;bind=Hotkeys{};note="Defaults restored for this session.";}
        ImGui::SameLine();
        if(ImGui::Button("Save hotkeys")){
            stop();capture=0;
            note=!validKeys()?"Resolve duplicate bindings first.":
                (bind.save(dir)?"Saved run and stop keys.":"Could not save WalkerHotkeys.ini.");
        }
        if(capture)ImGui::TextUnformatted("F1-F12, A-Z, digits, numpad or mouse 3-5. Esc cancels.");
        else if(note)ImGui::TextUnformatted(note);
    }
    void DrawSettings()override{
        if(!gui)return;
        ImGui::SetCurrentContext(gui);
        settingsUntil=GetTickCount64()+200;
        ImGui::TextColored({.38f,.91f,.75f,1},"WALKER %s    /    ENDGAME",version);
        if(!b.h){ImGui::TextUnformatted("Incompatible host. SDK v6 with area IDs required.");return;}
        if(!live){ImGui::TextUnformatted("Enable the plugin first.");return;}
        ImGui::Text("AltRadar    %d boss rules    |    %s",b.targets.count,b.area[0]?b.area:"No active map");
        ImGui::Text("Terrain    %d locations   /   %d matches",b.tiles,b.matched);
        if(b.hasGoal)ImGui::Text("%s    %d, %d",b.checkpoint?"Checkpoint":"Boss tile",b.goal.x,b.goal.y);
        if(ImGui::Button("Reload AltRadar rules"))reload();
        ImGui::SameLine();ImGui::Checkbox("Preview marker",&preview);
        ImGui::Separator();
        const char* keys="A\0B\0C\0D\0E\0F\0G\0H\0I\0J\0K\0L\0M\0N\0O\0P\0Q\0R\0S\0T\0U\0V\0W\0X\0Y\0Z\0";
        bool change=ImGui::Combo("Primary spell",&primary,keys);
        change|=ImGui::Combo("Second spell",&secondary,"Off\0A\0B\0C\0D\0E\0F\0G\0H\0I\0J\0K\0L\0M\0N\0O\0P\0Q\0R\0S\0T\0U\0V\0W\0X\0Y\0Z\0");
        change|=ImGui::Combo("Move only",&move,keys);
        change|=ImGui::SliderInt("Range in grid cells",&b.radius,12,125);
        change|=ImGui::SliderInt("Cast interval",&delay,150,2500,"%d ms");
        change|=ImGui::SliderInt("Walk interval",&moveDelay,150,600,"%d ms");
        change|=ImGui::SliderInt("Look ahead",&b.look,8,42,"%d cells");
        if(change){b.radius=high(12,low(125,b.radius));b.look=high(8,low(42,b.look));delay=high(150,low(2500,delay));moveDelay=high(150,low(600,moveDelay));stop();}
        ImGui::Separator();
        hotkeyPanel();
        if(capture)return;
        if(!validKeys())ImGui::TextUnformatted("Choose distinct keys.");
        else if(b.targets.count>0){
            if(ImGui::Checkbox("Enable input for this session",&armed)){
                bool want=armed;stop();armed=want;
            }
        }else ImGui::TextUnformatted("Check the sibling AltRadar folder, then reload.");
        char a[12],z[12];
        ImGui::Text("Close menu. Hold %s to run. %s disarms.",Hotkeys::label(bind.run,a),Hotkeys::label(bind.halt,z));
        ImGui::TextUnformatted("Release the run key before chat or panels.");
        if(b.status)ImGui::Text("Last status    %s",b.status);
        ImGui::TextUnformatted("Requires prior approval from Grinding Gear Games.");
        if(fault)ImGui::TextColored({1,.69f,.34f,1},"%s",fault);
    }
    void tick(U64 now){
        if(armed&&down(bind.halt))stop("Emergency stop");
        if(!b.h||!live||!b.targets.count)return;
        b.h->game.get_snapshot(&b.snap);
        if(b.inMap&&b.zone!=b.snap.area_change_counter){b.reset();stop("Changed area");}
        bool hold=down(bind.run);
        if(!hold){released=true;second=false;progressAt=0;}
        if(now<settingsUntil||b.h->game.is_menu_visible()){
            released=false;b.intent=lastIntent=0;progressAt=0;return;
        }
        capture=0;
        if(!b.active()||!focused(b.snap)||blocked(bind.halt)){
            if(armed)stop("Paused or focus changed");
            b.intent=lastIntent=0;return;
        }
        if(stamp!=b.snap.last_update_time){stamp=b.snap.last_update_time;stampAt=now;}
        if(stamp&&now-stampAt>500){
            if(armed)stop("Snapshot stopped updating");
            b.status="Waiting for fresh data";b.intent=lastIntent=0;return;
        }
        if(lastFrame&&now-lastFrame>350){lastIntent=0;released=!hold;progressAt=0;}
        lastFrame=now;
        if(now-lastTick<38)return;
        lastTick=now;
        b.update(now);
        bool stable=b.intent&&b.intent==lastIntent&&lastId==b.aimId;
        lastId=b.aimId;lastIntent=b.intent;
        if(b.intent!=2)progressAt=0;
        if(!armed||!released||!hold||!stable||now<next||!validKeys())return;
        if(GetTickCount64()-now>75){stop("Slow frame");return;}
        if(b.intent==2){
            if(!progressAt||dist(anchor,b.player)>9){anchor=b.player;progressAt=now;}
            else if(now-progressAt>=2300){stop("Movement stalled");b.route->reset();return;}
        }
        int key='A'+(b.intent==2?move:(second&&secondary?secondary-1:primary));
        if(!packet(b,key,bind)){stop("Input paused. Check bindings and game focus.");return;}
        if(b.intent==1)second=!second;
        next=now+(b.intent==2?moveDelay:delay);
    }
    void DrawUI()override{
        if(!live||!b.h||!gui)return;
        ImGui::SetCurrentContext(gui);
        tick(GetTickCount64());
        if(GetTickCount64()<settingsUntil||!preview||!b.intent||!b.active()||!b.inMap||b.h->game.is_menu_visible())return;
        marker(gui,b.aimX,b.aimY,b.intent==1?IM_COL32(255,152,89,255):IM_COL32(98,231,203,255));
    }
};
inline void* operator new(size_t,void* p) noexcept{return p;}
#define EXPORT extern "C" __declspec(dllexport)
EXPORT const PluginInfoAbi* PluginSDK_GetInfo(){
    static const PluginInfoAbi info={sizeof(PluginInfoAbi),PLUGIN_INFO_ABI_VERSION,PLUGIN_SDK_VERSION,
        IMGUI_VERSION_NUM,"Walker","Walker",version,"kokochan7",
        "Uses AltRadar's endgame targets and the host terrain grid for hold-to-run casting and movement."};
    return &info;
}
EXPORT PluginV6* CreatePlugin(){
    void* p=malloc(sizeof(Walker));return p?new(p)Walker():nullptr;
}
EXPORT void DestroyPlugin(PluginV6* p){delete p;}
EXPORT void PluginSDK_AttachHost(PluginV6* base,const HostAbi* h,const char* folder){
    auto* p=static_cast<Walker*>(base);if(!p)return;
    p->OnDisable();p->b.h=nullptr;p->gui=nullptr;
    if(!h||h->version!=PLUGIN_SDK_VERSION||h->size_bytes<offsetof(HostAbi,get_area_id)+sizeof(h->get_area_id))return;
    if(!h->game.get_snapshot||!h->game.is_menu_visible||!h->entities.enumerate||!h->get_area_id||
        !h->memory.read_string||!h->terrain.get_walkable_grid||!h->terrain.get_terrain_height||
        !h->terrain.enumerate_tgt_locations||!h->components.read_positioned||!h->components.read_targetable||
        !h->render.world_to_screen)return;
    p->gui=(ImGuiContext*)h->imgui_context;p->b.h=h;
    copyText(p->dir,sizeof(p->dir),folder?folder:"");
}
EXPORT void PluginSDK_BindImGui(PluginV6* base,void* ui){
    if(base)static_cast<Walker*>(base)->gui=(ImGuiContext*)ui;
    if(ui)ImGui::SetCurrentContext((ImGuiContext*)ui);
}
extern "C" int Entry(void*,DWORD reason,void*){if(reason==1)Initialize();return 1;}



