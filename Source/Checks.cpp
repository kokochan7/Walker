#include "Win.h"
#include "PickMyLoot.h"
extern "C" __declspec(dllimport) HANDLE CreateFileMappingW(HANDLE,void*,DWORD,DWORD,DWORD,const wchar_t*);
#include "Logic.h"
#include "imgui_internal.h"
#include "Marker.h"
#include "Hotkeys.h"
#include "BossRotation.h"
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
        e.entity_type=PSDK_ENTITY_TYPE_OTHER_IMPORTANT;e.grid_x=98;e.id=83;e.rarity=2;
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
// Independent writer for the documented Pick My Loot PML1 protocol.
// Use a private test name so this never writes to a running picker's channel.
static void checkLootCursor(){
    LootCursor reader;
    wchar_t name[]=L"Local\\WalkerTest_Loot_0000000000000000";
    U64 nonce=GetTickCount64();
    for(int i=0;i<16;++i)name[sizeof(name)/sizeof(*name)-2-i]=L"0123456789abcdef"[(nonce>>(4*i))&15];
    check(!reader.shouldYield(1000,name)&&!reader.linked(),"no picker installed leaves input available");
    HANDLE map=CreateFileMappingW((HANDLE)(intptr_t)-1,nullptr,4,0,16,name);
    auto* data=map?(U64*)MapViewOfFile(map,2,0,0,16):nullptr;
    check(data!=nullptr,"create isolated pickup channel");
    data[0]=1;data[1]=2250;
    check(!reader.shouldYield(1500,name)&&!reader.linked(),"reject a foreign channel");
    data[0]=0x504D4C31;
    data[1]=9000;
    check(reader.linked()&&!reader.shouldYield(1510,name),"ignore invalid far-future deadline");
    data[1]=2270;
    check(reader.shouldYield(1520,name)&&data[1]==2270,"honor cursor ownership without writing to picker");
    data[1]=0;
    check(reader.shouldYield(2020,name),"bridge picker retry and cursor restore");
    data[1]=2800;
    check(reader.shouldYield(2050,name)&&reader.shouldYield(2750,name),"renew ownership beyond original loot timeout");
    check(!reader.shouldYield(3400,name),"expired picker deadline resumes input");
    reader.close();
    UnmapViewOfFile(data);CloseHandle(map);
}

enum Scenario { Boss=1, Close=2, Pack=4, Chest=8, Shrine=16, Loot=32, Enemy=64, Hidden=128, Ritual=256, DeadBoss=512, Phased=1024, NewPhase=2048, Breach=4096, Center=8192, Essence=16384, Blue=32768, Rare=65536, Box=131072, Opened=262144, Hand=524288, Imprisoned=1048576, Released=2097152,
    OtherUnique=4194304, Wave=8388608, ExtraDrop=16777216, Charge=33554432, Detonator=67108864, Side=134217728, Distant=268435456 };
static int scenario=0;
static bool besideRoute=false;
static const char* extraPath=nullptr;
static bool proximityOnly=false;
static void mapEntities(PsdkEntityVisitorFn visit,void* ud){
    auto emit=[&](int type,unsigned id,int x,int rarity,const char* path=nullptr){
        ComponentAddressesAbi c{};c.positioned=c.targetable=c.life=1;
        EntityInfoAbi e{};e.is_valid=1;e.entity_type=type;e.id=id;e.rarity=rarity;
        e.hp_current=e.hp_max=100;e.grid_x=x;e.world_x=x*10;e.grid_y=34;e.world_y=340;
        if((scenario&Side)&&(id==71||id==76||id==86)){e.grid_y=70;e.world_y=700;}
        if((scenario&Distant)&&id==71){e.grid_x=88;e.world_x=880;}
        if(besideRoute&&(id==71||id==79)){
            e.grid_x=10;e.world_x=100;
            e.grid_y=id==71?52:63;e.world_y=e.grid_y*10;
            if(id==71){
                e.rarity=1;path="Metadata/Chests/MapChest";c.chest=1;
                if(scenario&Hidden)c.targetable=0;
            }
        }
        if(id==90){
            e.grid_y=75;e.world_y=750;
            if(proximityOnly)c={};
        }
        if(id==50)e.entity_subtype=PSDK_ENTITY_SUBTYPE_PINNACLE_BOSS;
        if(id==76)c.targetable=0;
        if(id==86&&(scenario&Opened))c.targetable=2;
        if(id==81){c.buffs=1;if(scenario&Imprisoned)c.targetable=3;}
        if(id==78)e.entity_subtype=PSDK_ENTITY_SUBTYPE_LARGE_STRONGBOX;
        if(id==79)e.is_chest_opened=(scenario&Opened)!=0;
        if(id==80)e.entity_subtype=PSDK_ENTITY_SUBTYPE_BREACH_CHEST;
        if(id==50&&(scenario&NewPhase))e.id=51;
        if(id==50&&(scenario&DeadBoss))e.hp_current=0;
        if(id==50&&(scenario&Phased))e.entity_state=PSDK_ENTITY_STATE_PINNACLE_BOSS_HIDDEN;
        e.path_addr=(uintptr_t)path;
        if(type==PSDK_ENTITY_TYPE_ITEM&&(scenario&Hidden))c.targetable=2;
        visit(&e,&c,ud);
    };
    if(extraPath)emit(PSDK_ENTITY_TYPE_RENDERABLE,90,10,0,extraPath);
    if(scenario&OtherUnique)emit(PSDK_ENTITY_TYPE_MONSTER,82,24,3,"Metadata/Monsters/OtherUnique");
    if(scenario&Wave)emit(PSDK_ENTITY_TYPE_MONSTER,83,24,0,"Metadata/Monsters/Breach/Warrior");
    if(scenario&ExtraDrop)emit(PSDK_ENTITY_TYPE_ITEM,84,21,0);
    if(scenario&Charge)emit(PSDK_ENTITY_TYPE_RENDERABLE,85,21,0,"Metadata/Expedition/PlacedExplosive");
    if(scenario&Detonator)emit(PSDK_ENTITY_TYPE_OTHER_IMPORTANT,86,21,0,"Metadata/Expedition/Detonator");
    if((scenario&Detonator)&&(scenario&Side))emit(PSDK_ENTITY_TYPE_EXPEDITION_MARKER,87,35,0);
    if(scenario&(Imprisoned|Released))emit(PSDK_ENTITY_TYPE_MONSTER,81,19,2);
    if(scenario&Breach)emit(PSDK_ENTITY_TYPE_RENDERABLE,76,(scenario&Center)?12:19,0,"Metadata/Breach/BreachStarter");
    if(scenario&Essence)emit(PSDK_ENTITY_TYPE_OTHER_IMPORTANT,77,17,0,"Metadata/Essence/Monolith");
    if(scenario&Box)emit(PSDK_ENTITY_TYPE_OTHER_IMPORTANT,78,18,0);
    if(scenario&(Blue|Rare))emit(PSDK_ENTITY_TYPE_RENDERABLE,79,17,(scenario&Blue)?1:2,"Metadata/League/Supplies/Wagon");
    if(scenario&Hand)emit(PSDK_ENTITY_TYPE_CHEST,80,17,0,"Metadata/Breach/ClaspedHand");
    if(scenario&Boss)emit(PSDK_ENTITY_TYPE_MONSTER,50,(scenario&Close)?28:63,3);
    if(scenario&Pack)for(unsigned i=0;i<3;i++)emit(PSDK_ENTITY_TYPE_MONSTER,60+i,95+i,0);
    if(scenario&Chest)emit(PSDK_ENTITY_TYPE_CHEST,71,20,2,"Metadata/Chests/SupplyChest");
    if(scenario&Shrine)emit(PSDK_ENTITY_TYPE_SHRINE,72,21,0);
    if(scenario&Loot)emit(PSDK_ENTITY_TYPE_ITEM,73,18,0);
    if(scenario&Enemy)emit(PSDK_ENTITY_TYPE_MONSTER,74,22,0);
    if(scenario&Ritual)emit(PSDK_ENTITY_TYPE_OTHER_IMPORTANT,75,30,0,"Metadata/Ritual/Altar");
}

static void checkAuto(){
    h.entities.enumerate=mapEntities;
    b.navMode=NavAuto;
    b.radius=45;
    scenario=Boss|Pack;b.update(1190,true);
    check(b.goalKind==GoalMonster&&b.hasDensePack&&b.intent==2,
          "Auto clears loaded non-boss packs before heading to the boss");
    scenario=Boss;b.update(1195,true);
    check(b.goalKind==GoalFrontier&&b.intent==2&&b.outsideBossArea(b.goal),
          "Auto explores unexplored map outside the boss area before routing to the boss");
    // Mark map chunks visited to verify Auto transitions cleanly to the boss once map is explored.
    memset(b.grid.visited,1,(size_t)b.grid.vw*(size_t)b.grid.vh);
    scenario=Boss;b.update(1200,true);
    check(b.hasLiveBoss&&b.intent==2&&b.goalKind==GoalLiveBoss&&b.goal.x==63,
          "route to a visible out-of-range boss after map exploration finishes");
    scenario=Boss|Pack;b.update(1300,true);
    check(b.goalKind==GoalMonster&&b.intent==2,"clear remaining non-boss pack before engaging boss");
    scenario=Boss|Breach|Side;b.update(1300,true);
    check(b.nInteract&&b.interacts[0].directLos,"detect a reachable Breach 36 cells beside the path");
    check(b.intent==3&&b.interactKind==InteractBreach,"Auto takes the side Breach while a boss is known");
    besideRoute=true;
    scenario=Boss|Chest|Blue;b.update(1301,true);
    check(b.nInteract==2&&b.interacts[0].hasScreen&&b.interacts[1].hasScreen&&
          b.interacts[0].directLos&&b.interacts[1].directLos,"both side containers detected on screen and reachable");
    check(b.intent==3&&b.interactId==71,"select blue Chest 18 cells beside the boss route");
    scenario|=Hidden;b.update(1302,true);
    check(b.intent==3&&b.interactId==79&&b.nProbes==2&&b.probes[0].decision&&
          !strcmp(b.probes[0].decision,"No target data"),"unverifiable Chest does not block reachable Supplies");
    scenario=Boss|Blue;b.update(1303,true);
    check(b.intent==3&&b.interactId==79&&!b.interactNeedsRoute,
          "select blue Supplies 29 cells beside the route");
    auto& wall=b.grid.data[45*64+5];
    auto& wall2=b.grid.data[46*64+5];
    wall=wall2=0;b.approaches[79%32]={};
    b.update(1303,true);
    check(b.intent==3&&b.interactId==79&&b.interactNeedsRoute&&b.hasInteractApproachScreen&&
          b.route->state==2&&b.goalKind==GoalInteract,"route around an obstacle for side Supplies");
    unsigned generation=b.route->gen;
    b.update(1303,true);
    check(b.intent==3&&b.route->gen==generation,"boss scan preserves the existing encounter route");
    wall=wall2=0x11;b.approaches[79%32]={};
    b.interactChests=false;b.update(1304,true);
    check(b.intent==2&&!b.interactId,"respect disabled Chests, Strongboxes and Supplies");
    b.interactChests=true;b.interactScreenRare=false;b.interactRange=20;b.update(1305,true);
    check(b.intent==2&&!b.interactId,"interaction range applies in every direction");
    b.interactRange=45;b.interactScreenRare=true;
    scenario=Boss|Rare;b.update(1306,true);
    check(b.intent==3&&b.interactId==79,"rare Supplies beside the route");
    scenario|=Opened;b.update(1307,true);
    check(b.intent==2&&b.goalKind==GoalLiveBoss&&!b.interactId,"resume boss path after Supplies open");
    besideRoute=false;
    scenario=Boss|Chest|Breach|Side;b.update(1310,true);
    check(b.nInteract>=2&&b.intent==3&&b.interactKind==InteractBreach,"side Breach before nearby chest");
    b.guards.suppressInteractions(1310);
    b.update(1311,true);
    PublishedFrame skipped{};
    fillPublishedFrame(b,skipped,1,0,1311);
    check(skipped.intent==2&&skipped.contentSkip&&!strcmp(skipped.contentSkip,"Travel object nearby"),
          "travel protection blocks side content and publishes the HUD reason");
    b.guards.resumeAt=0;
    scenario=Boss|Detonator|Side|Chest|Distant;b.update(1315,true);
    check(b.intent==5&&b.expAction==1&&!b.contentSkip,"start side Expedition before a distant chest and clear old skip reason");
    scenario=Boss|Chest|Distant;b.update(1320,true);
    check(b.intent==3&&b.interactId==71,"distant detection reaches a valuable chest beyond 60 cells");
    scenario|=Ritual;b.update(1321,true);
    check(b.intent==3&&b.interactId==75,"nearby Ritual before a distant chest");
    b.interactScreenRare=false;
    scenario=Boss|Chest|Distant;b.update(1322,true);
    check(b.intent==2&&b.goalKind==GoalLiveBoss,"disabled distant detection respects interaction range");
    b.interactRange=90;b.update(1323,true);
    check(b.intent==3&&b.interactId==71,"configured range above 60 cells works without distant detection");
    b.interactRange=45;b.interactScreenRare=true;
    scenario=Boss|Chest|Side;b.update(1330,true);
    check(b.intent==3&&b.interactId==71,"side chest beyond the old 32-cell cutoff");
    scenario=Boss|Breach;b.update(1340,true);
    check(b.intent==3&&b.interactKind==InteractBreach,"approach Breach on the boss route");
    scenario=Boss;b.update(1350,true);
    check(b.intent==2&&b.goalKind==GoalLiveBoss&&b.route->state==2,"resume boss route after content");
    b.radius=60;
    scenario=Boss|Chest;b.update(1400,true);
    check(b.intent==3&&b.interactId==71,"chest before boss");
    scenario=Boss|Ritual;b.update(1500,true);
    check(b.intent==3&&b.interactId==75,"Ritual before boss");
    scenario=Boss|Enemy;b.update(1600,true);
    check(b.intent==1&&b.aimId==74,"close normal enemy before distant boss");
    scenario=Boss|Close|Chest;b.update(1700,true);
    check(b.intent==1&&b.aimId==50,"defend against a close boss");
    PublishedFrame bossFrame{};
    fillPublishedFrame(b,bossFrame,2,0,1700);
    check(bossFrame.aimTier==0&&bossFrame.targetX==b.hits[0].x&&bossFrame.targetY==b.hits[0].y,
          "publish boss location without projectile lead");
    scenario=Boss|Pack|Chest|Enemy;b.update(1720,true);
    check(b.intent==1&&b.aimId==50&&(!b.hasGoal||b.goalKind==GoalLiveBoss),"keep attacking after boss crosses 38 cells with adds and map content");
    scenario=Boss|Phased|Chest;b.update(1740,true);
    check(!b.intent&&!b.hasGoal,"hold pit while boss is hidden");
    scenario=Enemy|Chest;b.update(1750,true);
    check(b.intent==1&&b.aimId==74,"fight adds during boss transition");
    scenario=Boss|Ritual|NewPhase;b.update(1760,true);
    check(b.intent==1&&b.aimId==51,"resume boss before Ritual after transition");
    scenario=Boss|DeadBoss|Chest|NewPhase;b.update(1770,true);
    check(b.intent==4&&!b.engagedBossId,"wait for boss drops before chest");
    b.lootYieldEnabled=false;
    scenario=Boss;b.navMode=NavBossOnly;b.update(1800,true);
    check(b.intent==1&&b.aimId==50,"Boss Rush retains combat priority");
    b.navMode=NavAuto;
    b.update(1900,true);
    check(b.intent==1&&b.aimId==50,"engage visible boss without exploring");
    b.radius=45;b.update(2000,true);
    check(b.intent==2&&b.goalKind==GoalLiveBoss,"follow boss outside combat range");
    b.radius=60;
    scenario=Boss|DeadBoss;b.update(2050,true);
    b.lootYieldEnabled=true;
    scenario=Loot|Shrine;b.update(2100,false);b.update(3200,false);
    check(!b.lootWaitActive,"standby does not spend pickup window");
    scenario|=Enemy;b.update(3300,true);b.update(4400,true);
    check(b.intent==1&&!b.lootWaitActive,"fallback preserves immediate defense");
    scenario=Loot|Shrine;b.update(4500,true);
    check(b.intent==4&&b.lootWaitActive,"loot before shrine after combat");
    scenario=Shrine;b.update(4550,true);
    check(b.intent==3&&b.interactId==72,"resume shrine after pickup");
    scenario=Loot|Hidden;b.update(4600,true);
    check(!b.lootWaitActive,"hidden item does not pause");
    scenario=Loot;b.update(4650,true);
    check(b.lootWaitActive,"newly visible loot gets a bounded window");
    b.update(5400,true);b.update(6100,true);
    check(b.intent!=4&&!b.lootWaitActive,"ignored item does not stall Walker");
    b.lootYieldEnabled=false;scenario=Loot|Shrine;b.update(6200,true);
    check(b.intent==3&&!b.lootWaitActive,"disabled loot yield leaves shrine handling active");
    b.lootYieldEnabled=true;
    scenario=0;
    b.candCount=0;b.addCandidate({104,104},GoalAreaRoom);
    scenario=Pack;
    b.update(6300,true);
    check(b.goalKind==GoalMonster&&b.intent==2,"clear loaded pack outside boss room before heading to boss");
    scenario=0;
    struct Encounter {const char* path;int kind;const char* label;};
    Encounter stops[]={
        {"Metadata/Delirium/Mirror",InteractDelirium,"side Delirium mirror without Targetable"},
        {"Metadata/Abyss/Crack",InteractWalkOver,"side Abyss crack without Targetable"},
        {"Metadata/Breach/BreachStarter",InteractBreach,"side Breach without Targetable"},
        {"Metadata/Essence/Monolith",InteractEssence,"side Essence with boss room known"},
        {"Metadata/Ritual/Altar",InteractMechanic,"side Ritual with boss room known"},
        {"Metadata/Incursion/Device",InteractMechanic,"side Incursion with boss room known"},
        {"Metadata/League/Strongbox",InteractChest,"side Strongbox with boss room known"}
    };
    U64 t=6301;
    for(const auto& stop:stops){
        extraPath=stop.path;proximityOnly=isWalkOverKind(stop.kind);
        b.update(t++,true);
        check(b.intent==3&&b.interactKind==stop.kind&&b.interactId==90,stop.label);
    }
    extraPath=nullptr;proximityOnly=false;
    b.update(6340,true);
    check(b.goalKind==GoalAreaRoom&&b.intent==2,"resume the boss room route after side content");
    b.candCount=0;b.addCandidate({103,34},GoalTile);
    scenario=Ritual;b.update(6350,true);
    check(b.intent==3&&b.interactId==75,"visit content on a boss tile route");
    b.snap.player.grid_x=50;b.snap.player.world_x=500;
    b.update(6375,true);
    check(b.intent==3&&b.interactId==75,"a nearby unactivated Ritual is eligible behind the player");
    b.snap.player.grid_x=10;b.snap.player.world_x=100;
    scenario=0;b.update(6400,true);
    check(b.goalKind==GoalTile&&b.intent==2,"continue toward the boss tile after a stop");
    b.candCount=0;
    AreaRoomAbi pit{"Metadata/Terrain/Maps/Rooms/Endgame_Boss_01.arm",0,1,5,3,58.f,46.f,0,2};
    Logic::visitRoom(&pit,&b);
    scenario=Chest|Pack;b.update(6450,true);
    check(b.intent==2&&b.goalKind==GoalAreaRoom&&b.goal.x==58,"approach arena center at entry before boss spawns");
    scenario=Boss|Chest|Pack;b.update(6500,true);
    check(b.intent==1&&b.aimId==50&&b.insideBossArea,"fight from far edge of boss room with unexplored map");
    b.radius=45;b.update(6600,true);
    check(b.intent==2&&b.goalKind==GoalLiveBoss&&b.goal.x==63,"move toward out-of-range pit boss instead of exploring");
    b.radius=60;scenario=Chest;b.update(6700,true);
    check(!b.intent&&!b.hasGoal,"drop stale route on temporary boss loss");
    b.update(19000,true);
    check(b.intent==3&&!b.engagedBossId,"recover if boss disappears without death event");
    b.candCount=0;b.addCandidate({15,34},GoalTile);
    b.update(19100,true);
    check(!b.intent&&!b.hasGoal,"allow delayed spawn on boss tile");
    scenario=Boss|Chest;b.update(19200,true);
    check(b.intent==1&&b.aimId==50,"attack spawned boss on visited tile");
    b.snap.area_change_counter++;b.update(19300,true);
    check(b.intent==3&&!b.engagedBossId&&!b.insideBossArea,"discard boss focus on area change");
    scenario=Boss|Close;b.update(20000,true);
    scenario=Boss|DeadBoss|Chest;b.update(20100,true);
    scenario=Chest;b.update(24900,true);
    check(b.intent==4&&b.bossDropDeadline,"boss death animation holds navigation even without drops");
    scenario=Chest|Loot;b.update(25200,true);b.update(26700,true);
    check(b.intent==4&&b.bossPickupDeadline,"boss pickup survives ordinary loot window");
    scenario=Chest;b.update(26900,true);
    check(b.intent==4,"allow another batch after pickup");
    b.update(28400,true);
    check(b.intent==3&&b.interactId==71,"resume content after boss pickup settles");
    scenario=Boss|Close|Loot;b.update(29000,true);
    scenario=Boss|DeadBoss|Chest|Loot;b.update(29100,true);
    check(!b.bossPickupDeadline&&b.intent==4,"old ground items do not count as boss drops");
    scenario=Chest;b.update(39300,true);
    check(b.intent==3,"no visible boss drops cannot stall Walker");
    scenario=Breach|Chest;b.update(40000,true);
    check(b.intent==3&&b.interactKind==InteractBreach&&b.interactDistSq==81,"walk closer to non-targetable Breach at nine cells");
    scenario=Breach|Center;b.update(40100,true);
    check(!b.intent&&b.breachId==76,"stop on Breach center without clicking");
    scenario=Chest;b.update(41500,true);
    check(!b.intent&&b.breachId,"hold activation after starter disappears");
    scenario=Chest|Enemy;b.update(42500,true);
    check(b.intent==1&&b.aimId==74,"fight Breach wave");
    scenario=Chest;b.update(46800,true);
    check(!b.intent&&b.breachId,"keep local between waves");
    b.update(51000,true);
    check(!b.breachId&&b.intent==3,"resume chest after wave inactivity");
    scenario=Hand;b.update(51200,true);
    check(b.intent==3&&b.interactKind==InteractChest,"Clasped Hand is a reward chest");
    scenario=Blue;b.update(51400,true);
    check(b.intent==3&&b.interactId==79&&b.aimY<440,"blue Supplies wagon body aim");
    scenario=Rare;b.update(51600,true);
    check(b.intent==3&&b.interactId==79,"rare Supplies wagon");
    {
        auto savedW2S=h.render.world_to_screen;
        h.render.world_to_screen=[](float x,float y,float z,float* sx,float* sy){*sx=x+300;*sy=y+100+z;return 1;};
        b.localProjMode=0;
        EntityInfoAbi sup{};sup.is_valid=1;sup.id=790;sup.entity_type=PSDK_ENTITY_TYPE_RENDERABLE;
        sup.rarity=2;sup.grid_x=17;sup.grid_y=34;sup.world_x=170;sup.world_y=340;sup.model_bounds_z=60.f;
        sup.path_addr=(uintptr_t)"Metadata/League/Supplies/Wagon";
        ComponentAddressesAbi sc{};sc.targetable=1;
        float px[6]={},py[6]={};
        bool allDistinct=true;
        for(int a=0;a<6;++a){
            b.nInteract=0;b.scanNow=51610+a*10;
            b.tryAddInteract(&sup,&sc,{17,34},49,true,InteractChest,true,2);
            px[a]=b.interacts[0].x;py[a]=b.interacts[0].y;
            for(int j=0;j<a;++j)if(fabsf(px[a]-px[j])<1.f&&fabsf(py[a]-py[j])<1.f)allDistinct=false;
            if(a<5)b.recordInteractAttempt(790,51610+a*10,true);
        }
        check(py[0]<440.f&&py[1]<py[0]&&py[2]<py[1],"auto-detect screen-up Z direction for Supplies chest and label");
        check(allDistinct&&px[4]>px[0]&&px[5]<px[0],"probe six distinct body, label, base and lateral points on Supplies");
        h.render.world_to_screen=savedW2S;
    }
    scenario|=Opened;b.update(51700,true);
    check(b.intent!=3,"skip opened Supplies");
    scenario=Box;b.update(51800,true);
    check(b.intent==3&&b.interactId==78,"strongbox subtype without chest component or path");
    scenario=Essence;b.update(52000,true);
    check(b.intent==3&&b.interactKind==InteractEssence,"target Essence monolith");
    float initialY=b.aimY;
    b.recordInteractAttempt(77,52000,true);b.update(52600,true);
    check(b.intent==3&&b.aimY!=initialY,"adjust Essence aim after missed click");
    for(int i=1;i<6;++i)b.recordInteractAttempt(77,52000+i*650,true);
    b.update(56000,true);
    check(b.intent!=3,"stop retrying an unresponsive Essence");
    check(Logic::isEssenceBuffName("monster_essence_frozen")&&!Logic::isEssenceBuffName("essence_damage"),
          "distinguish imprisonment from active Essence monster bonuses");
    h.components.enumerate_buffs=[](uintptr_t,PsdkBuffVisitorFn visit,void* ud){
        BuffAbi buff{};buff.name_addr=(uintptr_t)((scenario&Imprisoned)?"monster_essence_frozen":"essence_damage");
        visit(&buff,ud);
    };
    scenario=Imprisoned;b.update(57000,true);
    check(b.intent==3&&b.interactId==81&&b.interactKind==InteractEssence,"highlightable imprisoned rare is clickable");
    scenario=Released;b.update(57700,true);
    check(b.intent==1&&b.aimId==81,"fight released Essence rare immediately");
    h.components.enumerate_buffs=nullptr;
    scenario=OtherUnique|Pack;b.update(58000,true);
    check(b.intent==1&&b.aimTier==1&&!b.hasLiveBoss&&!b.foughtBoss,"ordinary unique skips boss rotation and pit lock");
    check(b.nMobNodes>=3,"Auto collects non-boss packs for map clearing");
    scenario=Boss|Close;b.update(58100,true);
    scenario=Boss|DeadBoss|OtherUnique|Loot;b.update(58200,true);
    check(b.intent==1&&b.aimId==82&&b.bossDropDeadline,"defend during boss pickup without losing the wait");
    scenario=Loot|ExtraDrop;b.update(65500,true);
    check(b.intent==4&&b.bossPickupDeadline>70000,"extend pickup for a later batch");
    scenario=ExtraDrop;b.update(71500,true);
    check(b.intent==4&&b.bossPickupDeadline>78000,"extend pickup on progress");
    b.update(80000,true);
    check(!b.bossPickupDeadline&&b.intent!=4,"ignored drop cannot block navigation forever");
    b.navMode=NavCombatOnly;
    scenario=Chest|Ritual|Breach|Shrine|Essence;b.update(81000,true);
    check(!b.intent,"combat assist cannot approach or click map objects");
    b.navMode=NavAuto;
    b.snap.area_change_counter++;scenario=Breach|Center;b.update(82000,true);
    check(b.breachId&&!b.breachActive,"arrival alone does not verify activation");
    U64 deadline=b.breachUntil;
    scenario|=Enemy;b.update(84500,true);
    check(!b.breachActive&&b.breachUntil==deadline,"unrelated enemy cannot validate or extend Breach");
    b.snap.player.grid_x=5;b.snap.player.world_x=50;
    scenario=Breach|Center;b.update(85000,true);
    check(!b.breachId&&b.intent==3,"displacement before activation retries the starter");
    b.snap.player.grid_x=10;b.snap.player.world_x=100;
    scenario=Breach|Center;b.update(86000,true);
    scenario=Wave;b.update(87000,true);
    check(b.breachActive&&b.intent==1&&b.waveSeen,"recognize Breach monster and fight wave");
    scenario=Enemy;b.update(94000,true);
    check(b.breachUntil==95000,"other pack does not prolong an active Breach");
    // Delirium Mirror: walk onto center (<=4c), dwell >=1.2s, retry if displaced, or finish when mirror vanishes.
    b.snap.area_change_counter++;scenario=0;
    extraPath="Metadata/Delirium/Mirror";proximityOnly=true;
    b.snap.player.grid_x=10;b.snap.player.world_x=100;b.snap.player.grid_y=66;b.snap.player.world_y=660;
    b.update(95100,true);
    check(b.intent==3&&b.interactKind==InteractDelirium&&b.interactDistSq==81&&!b.deliriumId,
          "walk closer to Delirium Mirror at nine cells instead of ignoring early");
    b.snap.player.grid_y=74;b.snap.player.world_y=740;
    b.update(95200,true);
    check(!b.intent&&b.deliriumId==90,"stop on Delirium Mirror to activate");
    b.update(95800,true);
    check(!b.intent&&b.deliriumId==90,"hold position on Delirium Mirror during activation dwell");
    b.snap.player.grid_y=64;b.snap.player.world_y=640;
    b.update(95900,true);
    check(!b.deliriumId&&b.intent==3&&b.interactKind==InteractDelirium,"re-approach Delirium Mirror if displaced before activation");
    b.snap.player.grid_y=74;b.snap.player.world_y=740;
    b.update(96000,true);
    check(!b.intent&&b.deliriumId==90,"re-enter Delirium Mirror dwell");
    b.update(97300,true);
    check(!b.deliriumId&&b.isInteractIgnored(90,97300),"complete Delirium Mirror activation after 1.2s dwell");
    b.snap.area_change_counter++;
    b.update(97400,true);
    check(!b.intent&&b.deliriumId==90,"enter fresh Delirium Mirror dwell");
    extraPath=nullptr;proximityOnly=false;
    b.update(97500,true);
    check(!b.intent&&b.deliriumId==90,"brief mirror absence waits before finishing");
    b.update(97850,true);
    check(!b.deliriumId&&b.isInteractIgnored(90,97850),"finish Delirium dwell once mirror disappears");
    b.snap.player.grid_x=10;b.snap.player.world_x=100;b.snap.player.grid_y=34;b.snap.player.world_y=340;
    b.snap.area_change_counter++;scenario=Detonator;b.update(98000,true);
    b.expPlanReady=true;b.expPlanCount=1;b.expPlan[0]={21,34};
    b.update(98100,true);
    check(b.intent==5&&b.expAction==1,"Expedition placement planned");
    b.expeditionInput(1,98100);b.update(98600,true);
    check(!b.expPlanPlaced&&b.expPending,"placement waits for evidence");
    scenario|=Charge;b.update(98800,true);
    check(b.expPlanPlaced==1&&!b.expPending&&b.expAction==2,"verify new explosive at planned cell");
    b.expeditionInput(2,98800);b.update(99000,true);
    check(!b.expDetonated,"input alone does not confirm detonation");
    scenario|=Opened;b.update(99200,true);
    check(!b.expDetonated,"one inactive detonator sample is insufficient");
    b.update(99500,true);
    check(b.expDetonated,"verify sustained detonator state transition");
    b.snap.area_change_counter++;scenario=0;b.update(100000,true);
    b.expeditionInput(-1,100000);
    check(!b.expPlanPlaced&&!b.expDetonated&&b.expBlockedUntil>100000,"blocked Expedition defers without false success");
    scenario=Pack|Chest|Side;b.update(100100,true);
    check(b.intent==3&&b.interactId==71,"handle nearby content without a boss location");
    scenario=Pack;b.update(100150,true);
    check(b.goalKind==GoalMonster&&b.hasDensePack&&b.intent==2,"Auto clears packs after nearby content");
    scenario=0;b.update(100180,true);
    check(b.goalKind==GoalFrontier&&b.intent==2,"Auto explores remaining map chunks after packs");
    b.navMode=NavClear;
    scenario=Pack;b.update(100200,true);
    check(b.goalKind==GoalMonster&&b.hasDensePack&&b.intent==2,"Clear Monsters retains loaded pack navigation");
    scenario=0;b.update(100300,true);
    check(!b.intent&&!b.hasGoal&&!b.route->state,"Clear Monsters stops when no monster remains");
    b.setGoal({95,34},GoalMonster);b.recoverFromStall();
    check(!b.hasGoal&&b.grid.chunkAvoided({95,34}),"avoid stalled monster destination in Clear mode");
    b.navMode=NavAuto;
    h.entities.enumerate=enemies;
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
    h.components.read_targetable=[](uintptr_t p,TargetableAbi* out){out->valid=1;out->is_targetable=(p==1);out->is_highlightable=(p==1||p==3);return 1;};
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

static ActorActionAbi actions[3];
static bool secondCaster=false;
static void checkEvasion(){
    h.read_actor_action=[](uintptr_t actor,ActorActionAbi* out){
        if(actor<1||actor>2)return 0;
        *out=actions[actor];return 1;
    };
    h.entities.enumerate=[](PsdkEntityVisitorFn visit,void* ud){
        ComponentAddressesAbi c{};c.positioned=c.targetable=c.life=1;
        EntityInfoAbi e{};e.entity_type=PSDK_ENTITY_TYPE_MONSTER;e.is_valid=1;e.hp_current=e.hp_max=100;
        auto emit=[&](int id,int x,int y){
            c.actor=e.id=id;e.grid_x=x;e.grid_y=y;e.world_x=x*10;e.world_y=y*10;
            visit(&e,&c,ud);
        };
        emit(1,102,34);
        if(secondCaster)emit(2,40,87);
        e.id=88;e.entity_type=PSDK_ENTITY_TYPE_CHEST;e.rarity=2;
        e.grid_x=49;e.grid_y=34;e.world_x=490;e.world_y=340;
        visit(&e,&c,ud);
    };
    b.detectCapabilities();
    b.snap.area_change_counter++;
    b.snap.player.grid_x=40;b.snap.player.world_x=400;
    b.radius=30;
    actions[1]={1,0x800,40,34};
    b.update(100000,true);
    check(b.nHit==0&&b.incomingThreat&&b.evading&&b.shouldDodge&&b.intent==2&&!b.interactId,
          "ranged cast outside attack radius interrupts chest approach");
    check(b.hasKiteAim&&b.kiteCell.x==40&&ab(b.kiteCell.y-34)==14,"sidestep across a ranged cast");
    PublishedFrame frame{};fillPublishedFrame(b,frame,3,0,100000);
    check(frame.evading&&frame.hasKiteAim&&frame.incomingThreat,"publish immediate evasion direction");
    int side=b.kiteCell.y>34?1:-1;
    b.addHazard({40,34+side*7},1,0,0,0,"test");
    b.evaluateKiteAndDodge(false);
    check(b.hasKiteAim&&(b.kiteCell.y-34)*side<0,"avoid crossing a hazard even with clear landing cell");
    actions[1]={1,0x800,10,34};
    b.update(100100,true);
    check(b.incomingThreat&&b.intent==2,"detect an ability aimed past the player");
    actions[1]={1,0x800,75,34};
    b.update(100150,true);
    check(b.incomingThreat&&b.intent==2&&b.kiteCell.x<=40,"detect a projectile aimed short along the ray toward the player");
    secondCaster=true;actions[2]={1,0x800,40,34};
    b.update(100200,true);
    check(b.nAttacks==2&&ab(b.kiteCell.x-40)>=8&&ab(b.kiteCell.y-34)>=8,
          "take a diagonal escape between perpendicular attacks");
    secondCaster=false;actions[1]={1,0x800,80,70};b.update(100300,true);
    check(!b.incomingThreat&&!b.evading&&b.intent==3,"ignore a cast aimed away and resume the chest");
    actions[1]={1,0x80,40,34};b.update(100400,true);
    check(!b.incomingThreat,"movement alone is not an incoming ability");
    actions[1]={1,0x800,0,0};b.update(100500,true);
    check(!b.incomingThreat,"ignore missing destination on a distant caster");
    actions[1]={1,0x800,40,34};
    b.dodgeOnThreat=false;b.update(100600,true);
    check(!b.incomingThreat&&!b.shouldDodge,"respect disabled attack evasion");
    b.dodgeOnThreat=true;b.dodgeEnabled=false;b.update(100650,true);
    check(!b.evading&&!b.shouldDodge&&b.intent==3,"master dodge toggle disables attack prediction");
    b.dodgeEnabled=true;b.navMode=NavCombatOnly;b.update(100700,true);
    check(!b.intent&&!b.incomingThreat,"combat assist never moves in response to ranged casts");
    b.navMode=NavAuto;
    b.grid.data[34*64+31]=0;
    b.update(100750,true);
    check(!b.incomingThreat,"a solid wall screens the player from a distant cast");
    b.grid.data[34*64+31]=0x11;
    b.update(100800,true);
    b.addHazard({40,29},12.f,0,0,0,"test");
    b.addHazard({40,39},12.f,0,0,0,"test");
    b.evaluateKiteAndDodge(false);
    check(b.inHazard&&b.hasKiteAim&&b.kiteCell.y==34,"minimize exposure when one step cannot clear overlapping hazards");
    b.hazards[0].radius=b.hazards[1].radius=10.f;
    b.evaluateKiteAndDodge(false);
    check(b.hasKiteAim&&dist(b.kiteCell,b.hazards[0].p)>14*14&&dist(b.kiteCell,b.hazards[1].p)>14*14,
          "leave both ground effects when a clear exit exists");
    b.nHazard=0;
    b.nAttackers=0;
    for(int i=0;i<20;i++)b.watchAttacker(2,{45,34},25,false,false);
    b.watchAttacker(1,{58,34},18*18,true,true);
    check(b.nAttackers==Logic::kThreatChecks&&b.attackers[0].actor==1,"boss retains priority in a bounded crowd scan");
    actions[1]={1,0x800,0,0};actions[2]={};b.scanAttacks();
    b.evaluateKiteAndDodge(false);
    check(b.incomingThreat&&b.hasKiteAim&&b.kiteCell.x<40,"retreat from a close boss cast with no aim point");
    b.nAttackers=0;
    b.watchAttacker(1,{64,34},24*24,true,true);
    actions[1]={1,0x800,0,0};b.scanAttacks();
    b.evaluateKiteAndDodge(false);
    check(b.incomingThreat&&b.shouldDodge&&b.kiteCell.x<40,"evade a wide boss slam at 24 cells");
    b.nAttackers=0;
    b.watchAttacker(1,{50,34},10*10,false,false);
    actions[1]={1,0x800,0,0};b.scanAttacks();
    b.evaluateKiteAndDodge(false);
    check(b.incomingThreat&&b.shouldDodge&&b.kiteCell.x<40,"evade a close non-elite monster attack");
    b.nAttackers=0;b.scanAttacks();
    b.snap.vitals.max_hp=100;b.peakPool=100;b.peakPoolAt=100810;
    b.snap.vitals.current_hp=80;b.trackDamageBurst(100850);
    b.evaluateKiteAndDodge(false);
    check(b.tookDamageBurst&&!b.shouldDodge,"do not roll in an arbitrary direction without a threat or hazard");
    b.snap.vitals.current_hp=35;b.trackDamageBurst(100880);
    b.closestEnemyDistSq=18*18;b.nHit=1;b.hits[0].p={58,34};b.hits[0].tier=2;
    b.evaluateKiteAndDodge(true);
    check(b.lowVital&&b.evading&&b.shouldDodge&&b.kiteCell.x<40,"evade and retreat when low HP+ES with nearby enemy");
    b.nHit=0;b.closestEnemyDistSq=0x3fffffff;
    b.snap.vitals.current_hp=20;b.snap.vitals.max_hp=0;
    actions[1]={1,0x800,40,34};b.update(100900,true);
    memset(b.grid.data,0,128*64);
    for(int y=24;y<=44;++y)b.grid.data[y*64+20]=1;
    b.evaluateKiteAndDodge(false);
    check(b.hasKiteAim&&b.shouldDodge&&ab(b.kiteCell.y-34)==9,"allow dodge roll in a medium corridor");
    memset(b.grid.data,0,128*64);
    for(int y=28;y<=40;++y)b.grid.data[y*64+20]=1;
    b.evaluateKiteAndDodge(false);
    check(b.hasKiteAim&&!b.shouldDodge&&ab(b.kiteCell.y-34)==5,"walk instead of rolling into a short gap");
    memset(b.grid.data,0,128*64);
    b.evaluateKiteAndDodge(false);
    check(!b.hasKiteAim&&!b.shouldDodge,"no blind roll with every direction blocked");
    memcpy(b.grid.data,cells,sizeof(cells));
    h.read_actor_action=nullptr;h.entities.enumerate=enemies;b.detectCapabilities();
    b.radius=60;
}

static ImGuiContext* newContext(){
    auto* ctx=ImGui::CreateContext();
    ImGui::SetCurrentContext(ctx);
    auto& io=ImGui::GetIO();io.IniFilename=nullptr;io.DisplaySize={1024,768};
    io.Fonts->AddFontDefault();io.Fonts->Build();return ctx;
}

static void checkHudDrag(const char* path){
    auto* ctx=newContext();
    WalkerConfig cfg{};
    bool moving=false,locked=false;
    PublishedFrame frame{};
    HostAbi host{};
    auto render=[&](){
        ImGui::GetIO().ConfigWindowsMoveFromTitleBarOnly=true;
        ImGui::NewFrame();
        drawHudWindow(&locked,frame,&host,cfg,moving,true,false,true,false,false,nullptr,"F8");
        ImGui::Render();
    };
    auto drag=[&](ImGuiWindow* win,float offset){
        auto& io=ImGui::GetIO();
        float x=win->DC.CursorStartPos.x+offset,y=win->DC.CursorStartPos.y+5;
        io.AddMousePosEvent(x,y);render();
        io.AddMouseButtonEvent(0,true);render();
        io.AddMousePosEvent(x+123,y+56);render();
        bool grabbed=ctx->MovingWindow==win;
        io.AddMouseButtonEvent(0,false);render();
        return grabbed;
    };
    render();render();render();
    auto* win=ImGui::FindWindowByName("Walker###Walker.hud");
    check(win&&cfg.hudX==-1&&cfg.hudY==-1,"fallback HUD starts without a saved position");
    ImVec2 start=win->Pos;
    check(drag(win,2)&&win->Pos.x==start.x+123&&win->Pos.y==start.y+56,
          "drag the HUD grip with title-bar-only movement enabled");
    check(!moving&&cfg.hudX==win->Pos.x&&cfg.hudY==win->Pos.y&&cfg.save(path),
          "fallback HUD records its position on release");
    ImVec2 saved=win->Pos;
    ImGui::DestroyContext(ctx);
    ctx=newContext();
    cfg=WalkerConfig{};cfg.load(path);
    render();render();
    win=ImGui::FindWindowByName("Walker###Walker.hud");
    check(win&&win->Pos.x==saved.x&&win->Pos.y==saved.y,"restore HUD position in a fresh context");

    host.size_bytes=sizeof(host);
    host.info_window_begin=[](void* token,const InfoWindowDescAbi* desc,uint8_t*,InfoWindowFrameAbi* out)->int32_t{
        bool lock=*(bool*)token;
        out->interactive=!lock;
        out->visible=ImGui::Begin("Native HUD",nullptr,desc->imgui_flags|(lock?ImGuiWindowFlags_NoMove:0));
        return 1;
    };
    host.info_window_end=[](void*){ImGui::End();};
    locked=true;
    render();render();render();
    win=ImGui::FindWindowByName("Native HUD");
    check(win&&!drag(win,24),"locked host HUD ignores status text drags");
    locked=false;render();
    start=win->Pos;
    check(drag(win,24)&&win->Pos.x==start.x+123&&win->Pos.y==start.y+56&&
          cfg.hudX==saved.x&&cfg.hudY==saved.y,"drag status text and leave host position storage to POEFixer");
    ImGui::DestroyContext(ctx);
}

extern "C" void StartChecks(){
    Initialize();setup();checkLootCursor();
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
    Cell tileGoal=b.goal;
    ents=3;b.update(800,true);
    check(b.goalKind==GoalTile&&same(b.goal,tileGoal)&&b.intent==2&&!b.nInteract,"ignore boss checkpoint and keep tile route");
    b.snap.player.grid_x=92;b.snap.player.world_x=920;b.update(900,true);
    check(b.intent==2&&b.goalKind==GoalTile&&same(b.goal,tileGoal)&&b.guards.suppressed,"navigate past checkpoint toward unvisited boss tile");
    b.candCount=0;b.selectBossGoal();
    check(!b.hasGoal,"boss checkpoint alone cannot create a destination");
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
    prop.kind=InteractChest;prop.hasScreen=prop.directLos=true;prop.targetable=1;
    prop.p={90,34};
    prop.id=501;prop.x=950;prop.y=410;b.interacts[0]=prop;
    prop.id=502;prop.x=1400;b.interacts[1]=prop;
    check(!b.chooseInteract(900)&&frame.guards.blocksInteraction(1400,440),"suppress even shifted labels near travel objects");
    b.guards.beginScan(1000,1080);
    check(b.guards.suppressed,"missing scan does not re-enable clicks");
    b.guards.beginScan(1300,1080);b.nTravelObjects=0;b.scanNow=1300;
    portal.grid_x=12;
    Logic::visitEntity(&portal,nullptr,&b);
    check(b.chooseInteract(1300)&&b.interactId==502,"skip overlapping chest and select clear alternative");
    float mx=930,my=440;
    check(frame.guards.steer(400,440,mx,my,1920,1080)&&mx>400&&!frame.guards.blocks(mx,my),"movement clears overlapping guards without reversing");
    portal.entity_type=PSDK_ENTITY_TYPE_AREA_TRANSITION;portal.path_addr=0;portal.world_x=1200;
    Logic::visitEntity(&portal,nullptr,&b);
    check(b.guards.blocks(1500,440),"unnamed area transition protected");
    b.nInteract=0;
    ComponentAddressesAbi propComponents{};
    propComponents.targetable=1;propComponents.minimap_icon=1;
    portal.id=123;portal.entity_type=PSDK_ENTITY_TYPE_OTHER_IMPORTANT;portal.rarity=2;
    portal.grid_x=94;portal.path_addr=(uintptr_t)"Metadata/MiscellaneousObjects/Unknown";
    Logic::visitEntity(&portal,&propComponents,&b);
    check(b.nInteract==0,"unknown rare minimap object is not a supply chest");
    portal.tgt_path_addr=(uintptr_t)"Metadata/Terrain/Map/Shoreline_Hideout.tgt";
    portal.path_addr=(uintptr_t)"Metadata/Chests/SupplyChest";
    propComponents.chest=1;
    Logic::visitEntity(&portal,&propComponents,&b);
    check(!b.nInteract&&b.guards.suppressed,"travel terrain overrides apparent chest");
    portal.tgt_path_addr=0;portal.id++;
    Logic::visitEntity(&portal,&propComponents,&b);
    check(b.nInteract==1&&!b.chooseInteract(1300),"real chest deferred while close to portal");
    b.guards.beginScan(1750,1080);
    check(!b.chooseInteract(1750),"avoid approaching a chest beside a travel object");
    auto savedRead=h.components.read_chest;
    auto savedTarget=h.components.read_targetable;
    h.components.read_chest=[](uintptr_t,ChestAbi* out){out->valid=1;return 1;};
    h.components.read_targetable=[](uintptr_t,TargetableAbi* out){
        out->valid=out->is_targetable=out->is_targeted_by_player=1;return 1;
    };
    b.guards.count=1;b.guards.marks[0]={400,440};
    check(b.chooseInteract(1750)&&b.guardedChest&&b.targeted,"confirmed reachable chest clear of travel labels");
    b.guards.unmapped=true;
    check(!b.chooseInteract(1750),"unmapped travel object blocks guarded chest");
    b.guards.unmapped=false;b.guards.marks[0]={b.aimX,b.aimY};
    check(!b.chooseInteract(1750),"targeted chest cannot override overlapping travel label");
    b.guards.count=0;
    h.components.read_chest=savedRead;h.components.read_targetable=savedTarget;
    b.nTravelObjects=0;
    check(b.chooseInteract(1750)&&b.interactId==portal.id,"real chest eligible after leaving portal");
    h.components.read_minimap_icon=[](uintptr_t,MinimapIconAbi* icon){
        icon->valid=1;icon->dat_row_addr=(uintptr_t)"Check_Point";return 1;
    };
    portal.id++;b.nInteract=0;
    Logic::visitEntity(&portal,&propComponents,&b);
    check(!b.nInteract&&b.guards.suppressed,"checkpoint icon overrides chest path");
    b.kiteEnabled=true;b.kiteRange=32;
    b.closestEnemyDistSq=31*31;b.evaluateKiteAndDodge(true);
    check(b.needKite,"start retreat inside spacing threshold");
    b.closestEnemyDistSq=33*33;b.evaluateKiteAndDodge(true);
    check(b.needKite,"keep retreat steady across threshold jitter");
    b.closestEnemyDistSq=39*39;b.evaluateKiteAndDodge(true);
    check(!b.needKite,"end retreat after safe clearance");
    b.snap.player.grid_x=10;b.snap.player.world_x=100;ents=0;tiles=0;roomsMode=1;roomRev=2;b.snap.area_change_counter++;b.update(1000,true);
    check(b.hasGoal&&b.goalKind==GoalAreaRoom&&b.intent==2,"AreaGraph boss room navigation");
    roomsMode=0;b.navMode=NavAuto;b.snap.area_change_counter++;roomRev=3;b.update(1100,true);
    check(b.hasGoal&&b.goalKind==GoalFrontier&&b.intent==2,"explore map frontier when no boss is known");
    checkAuto();
    checkEvasion();
    BossRotation rotation{};
    bool sequence=true;
    for(const char* k="ERQQQRQQQR";*k;++k){
        sequence&=rotation.keyFor(50,'Q')==*k;
        rotation.sent(50);
    }
    check(sequence,"one Vulnerability then repeat one Vines per three Entangles");
    check(rotation.keyFor(51,'Q')=='E'&&rotation.keyFor(51,'Q')=='E',"new boss waits for successful opener");
    rotation.sent(51);
    check(rotation.keyFor(50,'F')=='F'&&rotation.keyFor(51,'F')=='R',"per-boss progress and custom Entangle key");
    rotation={};
    check(rotation.keyFor(50,'Q')=='E',"fresh boss opener after area reset");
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
    check(info&&info->sdk_version==6&&info->imgui_version_num==19300&&!strcmp(info->id,"Walker")&&!strcmp(info->version,"4.0.8"),"DLL metadata 4.0.8");
    auto* plugin=CreatePlugin();check(plugin&&!strcmp(plugin->GetName(),"Walker")&&plugin->WantsOverlay(),"native factory and virtual dispatch");
    auto* ctx=newContext();auto* overlay=newContext();
    ImGui::SetCurrentContext(ctx);
    h.imgui_context=ctx;PluginSDK_AttachHost(plugin,&h,path);PluginSDK_BindImGui(plugin,ctx);
    plugin->OnEnable(false);
    ImGui::NewFrame();ImGui::Begin("Mock");plugin->DrawSettings();ImGui::End();ImGui::Render();
    ImGui::SetCurrentContext(overlay);PluginSDK_BindImGui(plugin,overlay);
    static SnapshotAbi uiSnap{};
    h.game.get_snapshot=[](SnapshotAbi* s){*s=uiSnap;};
    uiSnap={};uiSnap.is_attached=1;uiSnap.is_window_valid=1;uiSnap.game_window_foreground=1;
    ImGui::NewFrame();plugin->DrawUI();
    auto* hudWin=ImGui::FindWindowByName("Walker###Walker.hud");
    check(hudWin&&hudWin->Active,"show HUD while game window is in foreground");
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
    uiSnap.game_window_foreground=0;
    ImGui::NewFrame();plugin->DrawUI();
    hudWin=ImGui::FindWindowByName("Walker###Walker.hud");
    check(hudWin&&!hudWin->Active,"hide HUD when alt-tabbed out of game");
    ImGui::Render();
    uiSnap.game_window_foreground=1;uiSnap.is_window_valid=0;
    ImGui::NewFrame();plugin->DrawUI();
    hudWin=ImGui::FindWindowByName("Walker###Walker.hud");
    check(hudWin&&!hudWin->Active,"hide HUD when game window is minimized");
    ImGui::Render();
    uiSnap.is_window_valid=1;
    ImGui::NewFrame();plugin->DrawUI();
    hudWin=ImGui::FindWindowByName("Walker###Walker.hud");
    check(hudWin&&hudWin->Active,"restore HUD when returning to game");
    ImGui::Render();
    ImGui::SetCurrentContext(ctx);
    plugin->SaveSettings();plugin->OnDisable();DestroyPlugin(plugin);
    ImGui::DestroyContext(overlay);ImGui::DestroyContext(ctx);
    check(true,"native shutdown");
    checkHudDrag(path);ExitProcess(0);
}
