#include "Win.h"
#include "Logic.h"
extern "C" __declspec(dllimport) HANDLE GetStdHandle(DWORD);
extern "C" __declspec(dllimport) int WriteFile(HANDLE,const void*,DWORD,DWORD*,void*);
extern "C" __declspec(dllimport) const char* GetCommandLineA();
struct HostPlugin {
    virtual ~HostPlugin()=default;
    virtual const char* GetName()const=0;
    virtual void OnEnable(bool)=0;
    virtual void OnDisable()=0;
    virtual void DrawSettings()=0;
    virtual void DrawUI()=0;
    virtual void SaveSettings()=0;
    virtual bool WantsOverlay()const=0;
};
extern "C" __declspec(dllimport) const PluginInfoAbi* PluginSDK_GetInfo();
extern "C" __declspec(dllimport) HostPlugin* CreatePlugin();
extern "C" __declspec(dllimport) void DestroyPlugin(HostPlugin*);
extern "C" __declspec(dllimport) void PluginSDK_AttachHost(HostPlugin*,const HostAbi*,const char*);
extern "C" __declspec(dllimport) void PluginSDK_BindImGui(HostPlugin*,void*);
void logline(const char* msg){DWORD written;WriteFile(GetStdHandle(-11),msg,(DWORD)strlen(msg),&written,nullptr);}
void check(bool ok,const char* msg){
    logline(ok?"PASS ":"FAIL ");logline(msg);logline("\r\n");if(!ok)ExitProcess(1);
}
static HostAbi h;
static Logic b;
static unsigned char cells[128*64];
static int ents,releaseCount,tiles=1;
static const char* area="MapBluff";
static void grid(WalkableGridHandleAbi* v){
    *v={cells,128,128,cells,[](void*){releaseCount++;}};
}
static void locations(PsdkTgtVisitorFn visit,void* ud){
    TgtLocationAbi a{4,1,0,0,(uintptr_t)"Metadata/Terrain/Maps/Bluff/Tiles/Feature/Beacon_01.tdtx"};
    if(tiles)visit(&a,ud);
    if(tiles==2){a.tile_x=1;visit(&a,ud);}
}
static void enemies(PsdkEntityVisitorFn visit,void* ud){
    ComponentAddressesAbi c{};c.positioned=c.targetable=1;
    EntityInfoAbi e{};e.entity_type=PSDK_ENTITY_TYPE_MONSTER;e.is_valid=1;e.hp_current=50;e.grid_y=34;e.world_y=340;
    if(ents==3){
        e.entity_type=PSDK_ENTITY_TYPE_OTHER_IMPORTANT;e.grid_x=98;
        e.path_addr=(uintptr_t)"Metadata/MiscellaneousObjects/Checkpoints/Checkpoint_Endgame_Boss";
        visit(&e,&c,ud);return;
    }
    if(!ents)return;
    e.id=1;e.grid_x=14;e.entity_state=PSDK_ENTITY_STATE_MONSTER_FRIENDLY;visit(&e,&c,ud);
    e.id=2;e.entity_state=0;e.is_sleeping=1;visit(&e,&c,ud);
    e.id=3;e.is_sleeping=0;e.hp_current=0;visit(&e,&c,ud);
    e.id=4;e.hp_current=78;c.positioned=2;visit(&e,&c,ud);
    e.id=5;c.positioned=1;c.targetable=2;visit(&e,&c,ud);
    if(ents==2)return;
    e.id=6;c.targetable=1;e.grid_x=36;e.world_x=360;visit(&e,&c,ud);
    e.id=7;e.grid_x=25;e.world_x=250;visit(&e,&c,ud);
}
static void setup(){
    h.size_bytes=sizeof(h);h.version=6;
    h.game.get_snapshot=[](SnapshotAbi* s){*s=SnapshotAbi{};};
    h.game.is_menu_visible=[](){return 0;};
    h.get_area_id=[](char* p,int n){copyText(p,n,area);return (int)strlen(p);};
    h.memory.read_string=[](uintptr_t p,char* out,size_t n){if(out)copyText(out,(int)n,(char*)p);return strlen((char*)p)+1;};
    h.terrain.enumerate_tgt_locations=locations;h.terrain.get_walkable_grid=grid;
    h.terrain.get_terrain_height=[](int,int){return 0.f;};
    h.entities.enumerate=enemies;
    h.components.read_positioned=[](uintptr_t p,PositionedAbi* out){out->valid=1;out->is_friendly=p==2;return 1;};
    h.components.read_targetable=[](uintptr_t p,TargetableAbi* out){out->valid=1;out->is_targetable=p==1;return 1;};
    h.render.world_to_screen=[](float x,float y,float,float* sx,float* sy){*sx=x+300;*sy=y+100;return 1;};
    memset(cells,0x11,sizeof(cells));b.h=&h;b.radius=60;b.look=20;
    b.route=(Route*)calloc(1,sizeof(Route));
    b.snap.world_to_grid_convertor=10;b.snap.game_state=4;b.snap.screen_width=1920;b.snap.screen_height=1080;
    b.snap.player.is_valid=b.snap.vitals.is_valid=b.snap.is_attached=b.snap.game_window_foreground=b.snap.is_window_valid=1;
    b.snap.vitals.current_hp=20;b.snap.player.grid_x=10;b.snap.player.grid_y=34;
    b.snap.player.world_x=100;b.snap.player.world_y=340;
}
extern "C" void StartChecks(){
    Initialize();setup();
    const char* token=strstr(GetCommandLineA(),"--folder=");
    check(token!=nullptr,"config path supplied");const char* path=token+9;
    check(b.targets.load(path)&&b.targets.count==86,"read all 86 enabled boss definitions");
    char wild[]="Metadata/Terrain/Woods/GrimTangle/feature/BossArena_501.tdtx";
    check(b.targets.matches(wild,area),"wildcard target");
    char one[]="Metadata/Terrain/forced_blank.tdtx";
    check(!b.targets.matches(one,area)&&b.targets.matches(one,"MapVaalCity"),"area-specific rule");
    b.update(100);
    check(b.hasGoal&&b.goal.x==103&&b.goal.y==34&&releaseCount==1,"map matching, native grid and handle release");
    check(b.intent==2&&b.aimX>400,"walk toward boss");
    b.snap.world_to_grid_convertor=0;b.update(150);check(b.intent==2,"grid conversion fallback");ents=1;b.update(200);check(b.intent==1&&b.aimId==7,"prioritize closest eligible enemy");
    ents=2;b.update(300);check(b.intent==2,"skip allies, hidden, sleeping and dead");
    b.snap.is_paused=1;b.update(400);check(!b.intent,"pause guard");b.snap.is_paused=0;
    b.snap.vitals.current_hp=0;b.update(500);check(!b.intent,"death guard");b.snap.vitals.current_hp=1;
    b.snap.game_window_foreground=0;b.update(550);check(!b.intent,"foreground guard");b.snap.game_window_foreground=1;
    b.snap.area_change_counter++;area="Campaign";b.update(600);check(!b.intent&&!b.hasGoal,"campaign and area-change reset");
    area="MapBluff";tiles=2;b.update(700);check(!b.intent&&b.ambiguous,"conflicting tiles stop movement");
    ents=3;b.update(800);check(b.checkpoint&&b.goal.x==98,"endgame checkpoint fallback");
    b.snap.player.grid_x=92;b.update(900);check(!b.intent,"arrival stops walking");
    b.snap.player.grid_x=10;ents=0;tiles=0;b.snap.area_change_counter++;b.update(1000);
    check(!b.intent&&!b.hasGoal,"unknown destination stops movement");
    for(int y=0;y<120;y++)b.grid.data[y*64+15]=0x10;
    check(!b.grid.walk({30,25})&&b.grid.walk({31,25}),"packed grid even and odd cells");
    b.route->begin({10,34},{103,34});
    for(int i=0;i<1000&&b.route->state==1;i++)b.route->advance(b.grid,100);
    Cell step{};check(b.route->step(b.grid,{10,34},24,step)&&step.x<30&&step.y>34,"A* detour and clear next waypoint");
    for(int y=120;y<128;y++)b.grid.data[y*64+15]=0x10;
    b.route->begin({10,34},{103,34});b.route->advance(b.grid,20000);
    check(b.route->state==-1,"blocked destination");
    b.reset();free(b.route);
    auto info=PluginSDK_GetInfo();
    check(info&&info->sdk_version==6&&info->imgui_version_num==19300&&!strcmp(info->id,"Walker")&&!strcmp(info->version,"1.0.1"),"DLL metadata");
    auto* plugin=CreatePlugin();check(plugin&&!strcmp(plugin->GetName(),"Walker")&&plugin->WantsOverlay(),"native factory and virtual dispatch");
    auto* ctx=ImGui::CreateContext();auto& io=ImGui::GetIO();io.IniFilename=nullptr;io.DisplaySize={1024,768};
    io.Fonts->AddFontDefault();io.Fonts->Build();
    h.imgui_context=ctx;PluginSDK_AttachHost(plugin,&h,path);PluginSDK_BindImGui(plugin,ctx);
    plugin->OnEnable(false);
    for(int i=0;i<2;i++){
        ImGui::NewFrame();ImGui::SetNextWindowSize({650,620});ImGui::Begin("Mock settings");
        plugin->DrawSettings();ImGui::End();plugin->DrawUI();ImGui::Render();
    }
    check(ImGui::GetDrawData()->TotalVtxCount>100,"plugin settings rendered in ImGui host");
    plugin->SaveSettings();plugin->OnDisable();DestroyPlugin(plugin);ImGui::DestroyContext(ctx);
    check(true,"native shutdown");ExitProcess(0);
}


