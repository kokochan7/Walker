#include "Win.h"
#include "Logic.h"
#include "imgui_internal.h"
#include "Marker.h"
#include "Hotkeys.h"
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
static float heights[128*128];
static int ents,releaseCount,heightReleaseCount,tiles=1,roomsMode=0;
static uint64_t roomRev=1;
static const char* area="MapBluff";
static void grid(WalkableGridHandleAbi* v){
    *v={cells,128,128,cells,[](void*){releaseCount++;}};
}
static void hgrid(HeightGridHandleAbi* v){
    *v={heights,128,128,heights,[](void*){heightReleaseCount++;}};
}
static void locations(PsdkTgtVisitorFn visit,void* ud){
    TgtLocationAbi a{4,1,0,0,(uintptr_t)"Metadata/Terrain/Maps/Bluff/Tiles/Feature/Beacon_01.tdtx"};
    if(tiles)visit(&a,ud);
    if(tiles==2){a.tile_x=1;visit(&a,ud);}
}
static int32_t areaRooms(PsdkAreaRoomVisitorFn visit,void* ud,uint64_t* rev){
    if(rev)*rev=roomRev;
    if(!visit)return 1;
    if(roomsMode){
        AreaRoomAbi r{"Metadata/Terrain/Maps/Rooms/Endgame_Boss_01.arm",3,1,4,2,96.f,34.f,0,1};
        visit(&r,ud);
    }
    return 1;
}
static void enemies(PsdkEntityVisitorFn visit,void* ud){
    ComponentAddressesAbi c{};c.positioned=c.targetable=c.life=1;
    EntityInfoAbi e{};e.entity_type=PSDK_ENTITY_TYPE_MONSTER;e.is_valid=1;e.hp_current=50;e.hp_max=100;e.grid_y=34;e.world_y=340;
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
    memset(&h,0,sizeof(h));
    h.size_bytes=sizeof(h);h.version=6;
    h.game.get_snapshot=[](SnapshotAbi* s){*s=SnapshotAbi{};};
    h.game.is_menu_visible=[](){return 0;};
    h.get_area_id=[](char* p,int n){copyText(p,n,area);return (int)strlen(p);};
    h.get_host_automation_active=[](){return 0;};
    h.memory.read_string=[](uintptr_t p,char* out,size_t n){if(out)copyText(out,(int)n,(char*)p);return strlen((char*)p)+1;};
    h.terrain.enumerate_tgt_locations=locations;h.terrain.get_walkable_grid=grid;h.terrain.get_height_grid=hgrid;
    h.terrain.get_terrain_height=[](int,int){return 0.f;};
    h.terrain.get_world_to_grid_convertor=[](){return 10.f;};
    h.enumerate_area_rooms=areaRooms;
    h.entities.enumerate=enemies;
    h.components.read_positioned=[](uintptr_t p,PositionedAbi* out){out->valid=1;out->is_friendly=p==2;return 1;};
    h.components.read_targetable=[](uintptr_t p,TargetableAbi* out){out->valid=1;out->is_targetable=(p==1);out->is_highlightable=(p==1);return 1;};
    h.components.read_life=[](uintptr_t,LifeAbi* out){out->valid=1;out->health.valid=1;out->health.current=50;out->health.total=100;return 1;};
    h.render.world_to_screen=[](float x,float y,float,float* sx,float* sy){*sx=x+300;*sy=y+100;return 1;};
    memset(cells,0x11,sizeof(cells));memset(heights,0,sizeof(heights));
    b.h=&h;b.detectCapabilities();b.radius=60;b.look=20;b.navMode=NavBossOnly;b.endgameOnly=true;
    b.route=(Route*)calloc(1,sizeof(Route));
    b.snap.world_to_grid_convertor=10;b.snap.game_state=4;b.snap.screen_width=1920;b.snap.screen_height=1080;
    b.snap.player.is_valid=b.snap.vitals.is_valid=b.snap.is_attached=b.snap.game_window_foreground=b.snap.is_window_valid=1;
    b.snap.vitals.current_hp=20;b.snap.player.grid_x=10;b.snap.player.grid_y=34;
    b.snap.player.world_x=100;b.snap.player.world_y=340;
}

static ImGuiContext* newContext(){
    auto* ctx=ImGui::CreateContext();
    ImGui::SetCurrentContext(ctx);
    auto& io=ImGui::GetIO();io.IniFilename=nullptr;io.DisplaySize={1024,768};
    io.Fonts->AddFontDefault();io.Fonts->Build();return ctx;
}

extern "C" void StartChecks(){
    Initialize();setup();
    const char* token=strstr(GetCommandLineA(),"--folder=");
    check(token!=nullptr,"config path supplied");const char* path=token+9;
    char cleanPath[1300];copyText(cleanPath,sizeof(cleanPath),path);
    size_t len=strlen(cleanPath);if(len&&cleanPath[len-1]=='"')cleanPath[len-1]=0;
    path=cleanPath;
    check(strstr(path,"WalkerTest-")!=nullptr,"require isolated hotkey test folder");
    check(b.targets.load(path)&&b.targets.count==86,"read all 86 enabled boss definitions");
    char wild[]="Metadata/Terrain/Woods/GrimTangle/feature/BossArena_501.tdtx";
    check(b.targets.matches(wild,area),"wildcard target");
    char one[]="Metadata/Terrain/forced_blank.tdtx";
    check(!b.targets.matches(one,area)&&b.targets.matches(one,"MapVaalCity"),"area-specific rule");
    b.update(100,true);
    check(b.hasGoal&&b.goal.x==103&&b.goal.y==34&&releaseCount==1&&heightReleaseCount==1,"map matching, native walkable+height grids and handle release");
    check(b.intent==2&&b.aimX>400,"walk toward boss");
    b.snap.world_to_grid_convertor=0;b.update(150,true);check(b.intent==2,"grid conversion fallback");
    ents=1;b.update(200,true);check(b.intent==1&&b.aimId==7,"prioritize closest eligible enemy");
    ents=2;b.update(300,true);check(b.intent==2,"skip allies, hidden, sleeping and dead");
    b.snap.is_paused=1;b.update(400,true);check(!b.intent,"pause guard");b.snap.is_paused=0;
    b.snap.vitals.current_hp=0;b.update(500,true);check(!b.intent,"death guard");b.snap.vitals.current_hp=1;
    b.snap.area_change_counter++;area="Campaign";b.update(600,true);check(!b.intent&&!b.hasGoal,"endgame-only campaign guard");
    area="MapBluff";tiles=2;b.update(700,true);check(b.intent==2&&b.candCount==2,"multiple boss tiles pick nearest candidate instead of freezing");
    ents=3;b.update(800,true);check(b.checkpoint&&b.goal.x==98,"endgame checkpoint priority");
    b.snap.player.grid_x=92;b.update(900,true);check(!b.intent,"arrival stops walking");
    check(b.guards.blocks(300,440),"checkpoint protected on arrival");
    EntityInfoAbi portal{};portal.is_valid=1;portal.grid_x=93;portal.grid_y=34;
    portal.entity_type=PSDK_ENTITY_TYPE_RENDERABLE;portal.world_x=600;portal.world_y=340;
    portal.path_addr=(uintptr_t)"Metadata/MiscellaneousObjects/TownPortal";
    Logic::visitEntity(&portal,nullptr,&b);
    check(b.guards.blocks(900,440)&&b.guards.blocks(990,320),"town portal and destination label protected");
    portal.world_x=670;portal.path_addr=(uintptr_t)"Shoreline Hideout";
    Logic::visitEntity(&portal,nullptr,&b);
    PublishedFrame frame{};fillPublishedFrame(b,frame,1,0,900);
    check(frame.guards.blocks(1070,400)&&!frame.guards.blocks(1400,440),"hideout guard published with clear space outside");
    b.nInteract=2;
    InteractCand prop{};
    prop.kind=InteractChest;prop.hasScreen=prop.directLos=true;
    prop.id=501;prop.x=950;prop.y=410;b.interacts[0]=prop;
    prop.id=502;prop.x=1400;b.interacts[1]=prop;
    check(b.chooseInteract(900)&&b.interactId==502,"skip overlapping chest and select clear alternative");
    float mx=930,my=440;b.deflectMovement(mx,my);
    check(!frame.guards.blocks(mx,my),"movement clears overlapping guards");
    portal.entity_type=PSDK_ENTITY_TYPE_AREA_TRANSITION;portal.path_addr=0;portal.world_x=1200;
    Logic::visitEntity(&portal,nullptr,&b);
    check(b.guards.blocks(1500,440),"unnamed area transition protected");
    b.snap.player.grid_x=10;ents=0;tiles=0;roomsMode=1;roomRev=2;b.snap.area_change_counter++;b.update(1000,true);
    check(b.hasGoal&&b.goalKind==GoalAreaRoom&&b.intent==2,"AreaGraph boss room navigation");
    roomsMode=0;b.navMode=NavAuto;b.snap.area_change_counter++;roomRev=3;b.update(1100,true);
    check(b.hasGoal&&b.goalKind==GoalFrontier&&b.intent==2,"frontier exploration fallback when no boss known");
    for(int y=0;y<120;y++)b.grid.data[y*64+15]=0x10;
    b.grid.buildCoarse();
    check(!b.grid.walk({30,25})&&b.grid.walk({31,25}),"packed grid even and odd cells");
    b.route->begin({10,34},{103,34});
    for(int i=0;i<1000&&b.route->state==1;i++)b.route->advance(b.grid,100);
    Cell step{};check(b.route->step(b.grid,{10,34},24,step)&&step.x<30&&step.y>34,"A* detour and clear next waypoint");
    for(int y=120;y<128;y++)b.grid.data[y*64+15]=0x10;
    b.grid.buildCoarse();
    b.route->begin(b.grid,{10,34},{103,34});b.route->advance(b.grid,20000);
    check(b.route->state==-1,"blocked destination");
    b.reset();b.freeMetaCache();free(b.route);
    char lblBuf[16]={};
    Hotkeys::label(5,lblBuf);
    check(!strcmp(lblBuf,"Mouse 4"),"Hotkeys::label writes Mouse 4 into caller buffer");
    auto info=PluginSDK_GetInfo();
    check(info&&info->sdk_version==6&&info->imgui_version_num==19300&&!strcmp(info->id,"Walker")&&!strcmp(info->version,"3.0.1"),"DLL metadata 3.0.1");
    auto* plugin=CreatePlugin();check(plugin&&!strcmp(plugin->GetName(),"Walker")&&plugin->WantsOverlay(),"native factory and virtual dispatch");
    auto* ctx=newContext();auto* overlay=newContext();
    ImGui::SetCurrentContext(ctx);
    h.imgui_context=ctx;PluginSDK_AttachHost(plugin,&h,path);PluginSDK_BindImGui(plugin,ctx);
    plugin->OnEnable(false);
    ImGui::NewFrame();ImGui::Begin("Mock");plugin->DrawSettings();ImGui::End();ImGui::Render();
    ImGui::SetCurrentContext(overlay);PluginSDK_BindImGui(plugin,overlay);
    ImGui::NewFrame();plugin->DrawUI();
    check(!marker(overlay,120,120,IM_COL32_WHITE),"inactive foreground layer left alone");
    auto* dl=ImGui::GetForegroundDrawList();
    dl->VtxBuffer.reserve(4);dl->IdxBuffer.reserve(6);
    dl->AddRectFilled({10,10},{20,20},IM_COL32_WHITE);
    auto* v=dl->VtxBuffer.Data;auto* ind=dl->IdxBuffer.Data;
    check(!marker(overlay,120,120,IM_COL32_WHITE)&&v==dl->VtxBuffer.Data&&ind==dl->IdxBuffer.Data,"no growth of full foreground buffers");
    dl->VtxBuffer.reserve(20);dl->IdxBuffer.reserve(30);
    v=dl->VtxBuffer.Data;ind=dl->IdxBuffer.Data;
    check(marker(overlay,120,120,IM_COL32_WHITE)&&v==dl->VtxBuffer.Data&&ind==dl->IdxBuffer.Data&&dl->VtxBuffer.Size==20&&dl->IdxBuffer.Size==30,"bounded marker uses only existing capacity");
    ImGui::Render();
    ImGui::SetCurrentContext(ctx);
    plugin->SaveSettings();plugin->OnDisable();DestroyPlugin(plugin);
    ImGui::DestroyContext(overlay);ImGui::DestroyContext(ctx);
    check(true,"native shutdown");ExitProcess(0);
}
