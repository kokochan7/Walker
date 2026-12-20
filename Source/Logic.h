#pragma once
#include "Route.h"

struct Hit {
    unsigned id;
    int d;
    int score; // lower is higher priority, with distant bosses last in Auto
    int tier;  // 0=Boss, 1=Rare or other unique, 2=Magic, 3=Normal
    int rarity;
    int subtype;
    int hpPool; // current HP + ES for zero-damage invulnerable-prop watchdog
    Cell p;
    float x,y;
    float wx,wy,wz;
    uintptr_t pos,target,actor,life,buffs;
};

struct IgnoredEnemy {
    unsigned id;
    U64 ignoreUntil;
};

struct Hazard {
    Cell p;
    float radius;   // grid cells
    float wx,wy,wz; // world coords for visual warning ring
    char type[32];
};

enum InteractKind : int {
    InteractNone     = 0,
    InteractShrine   = 1, // Tier 2 (<=35c) / Tier 5 (>35c): Shrines
    InteractChest    = 2, // Tier 5: Chests, Strongboxes, Supplies, Caches, Breach Hands, Abyssal Troves
    InteractEssence  = 3, // Tier 6: Imprisoned Essence monsters / Essence Monoliths
    InteractSpecial  = 4, // Tier 5: Effigies, Reliquaries, Azmeri Wisps
    InteractMechanic = 5, // Tier 6: Click-to-activate wave mechanics (Ritual Altar, Incursion devices)
    InteractWalkOver = 6, // Abyss crack
    InteractBreach   = 8, // Enter and hold the start point
    InteractDelirium = 7, // Tier 2 (<=35c) / Tier 6 (>35c): Delirium Mirror walk-through trigger
};
static inline bool isWalkOverKind(int k){return k==InteractBreach||k==InteractWalkOver||k==InteractDelirium;}

struct ExpNode {
    Cell p;
    int weight; // Runic monster / buried chest = 3, Remnant = 2, normal marker = 1
    bool isRemnant;
};

struct InteractCand {
    unsigned id;
    int d;          // squared grid distance from player to prop center
    int approachD;  // squared grid distance from player to nearest walkable stand-point
    int score;      // lower is higher priority
    int kind;       // InteractKind
    int rarity;     // effective entity/mods rarity (0=normal, 1=magic, 2=rare, 3=unique)
    Cell p;
    Cell approach;  // nearest walkable floor cell adjacent to prop (for wagons/Supplies/chests)
    float x,y;
    bool hasScreen;
    bool highValue; // Shrine, Essence, Magic/Rare Chest/Supplies, Strongbox, Endgame Mechanic
    bool directLos; // true if clearInteractLine succeeded; false means A* detour needed
    uintptr_t chest,shrine,targetable,transitionable;
};

struct MobNode {
    Cell p;
    int d;
    int weight; // Normal=1, Magic=2, Rare=4
};

struct LootCand {
    unsigned id;
    int d;
    uintptr_t targetable;
};

struct InteractRecord {
    unsigned id;
    int tries;
    U64 lastTryAt;
    U64 ignoreUntil;
};

struct GoalCand {
    Cell p;
    int kind; // GoalAreaRoom / GoalTile
    bool visited;
    Cell roomMin{},roomMax{};
    bool spawnChecked=false;
    bool contains(Cell player)const{
        return roomMax.x>roomMin.x&&roomMax.y>roomMin.y&&
               player.x>=roomMin.x&&player.x<=roomMax.x&&player.y>=roomMin.y&&player.y<=roomMax.y;
    }
};

struct SkillBarSlot {
    bool valid;
    bool canBeUsed;
    int maxUses;
    int activeCooldowns;
    int cooldownMs;
    char name[64];
};

enum NavMode : int {
    NavAuto = 0,         // Full map content, packs and exploration before boss
    NavBossOnly = 1,     // Boss/Room/Tile only
    NavClear = 2,        // Clear loaded monsters
    NavCombatOnly = 3,   // Combat casting only (no walking)
};

enum GoalKind : int {
    GoalNone = 0,
    GoalLiveBoss = 1,
    GoalAreaRoom = 3,
    GoalTile = 4,
    GoalMonster = 5,
    GoalFrontier = 6,
    GoalInteract = 7,
};

enum EntityMetaFlags : uint32_t {
    MetaPathChecked               = 1u << 0,
    MetaHasPath                   = 1u << 1,
    MetaIconChecked               = 1u << 2,
    MetaHasIconPath               = 1u << 3,
    MetaModsChecked               = 1u << 4,
    MetaGroundChecked             = 1u << 5,
    MetaExpChecked                = 1u << 6,
    MetaMonsterPathChecked        = 1u << 7,
    MetaNonCombatMonster          = 1u << 8,
    MetaCheckpoint                = 1u << 9,
    MetaExpDetonator              = 1u << 11,
    MetaHardBreakable             = 1u << 12,
    MetaSoftContainer             = 1u << 13,
    MetaLeagueSupply              = 1u << 14,
    MetaKnownNormalChest          = 1u << 15,
    MetaExcludedBase              = 1u << 16,
    MetaExcludedIconHard          = 1u << 17,
    MetaExcludedMinimapIcon       = 1u << 18,
    MetaExcludedMinimapFallback   = 1u << 19,
    MetaEssence                   = 1u << 20,
    MetaDeliriumMirror            = 1u << 21,
    MetaBreachWalk                = 1u << 22,
    MetaAbyssWalk                 = 1u << 23,
    MetaAbyssChest                = 1u << 24,
    MetaRitual                    = 1u << 25,
    MetaIncursion                 = 1u << 26,
    MetaSpecialInteract           = 1u << 27,
    MetaGroundEffectPath          = 1u << 28,
    MetaStrongbox                 = 1u << 29,
    MetaPortal                    = 1u << 30,
    MetaSupplyContainer           = 1u << 31,
};

struct EntityMeta {
    uint32_t gen;
    uint32_t id;
    uintptr_t addr;
    uintptr_t pathAddr;
    uintptr_t iconAddr;
    uintptr_t modsAddr;
    uintptr_t terrainPathAddr;
    bool travelTerrain;
    bool containerTerrain;
    bool mapBoss,breachMob,placedExplosive;
    uintptr_t buffSource;
    U64 buffReadAt;
    bool blockedBuff,essenceBuff;
    uint32_t flags;
    uint8_t modsRarity;
    uint8_t expWeight;
    uint8_t hazardSkip;
    uint8_t hasHazard;
    float hazardWorldRadius;
    char hazardType[32];
    char pathTail[44];
    char iconTail[24];
};

// Fixed-size, zero-allocation, generation-stamped open-addressed entity metadata cache.
// Eliminates redundant cross-ABI read_string / read_minimap_icon / read_mods / read_ground_effect
// calls for static entities across 60Hz scans (especially with wide sleeping-entity scanning).
struct EntityMetaCache {
    static constexpr uint32_t kSize = 1024;
    static constexpr uint32_t kMask = kSize - 1;
    EntityMeta slots[kSize];
    uint32_t gen = 1;

    void clear(){
        if(++gen==0){
            memset(slots,0,sizeof(slots));
            gen=1;
        }
    }

    EntityMeta* getOrCreate(uint32_t id,uintptr_t addr,uintptr_t pathAddr,uintptr_t iconAddr,uintptr_t modsAddr){
        if(!id)return nullptr;
        uint32_t h=((id*2654435761u)^((uint32_t)(addr>>4)*1597334677u))&kMask;
        uint32_t firstFree=kSize;
        for(uint32_t probe=0;probe<8;++probe){
            uint32_t idx=(h+probe)&kMask;
            EntityMeta& e=slots[idx];
            if(e.gen==gen&&e.id==id){
                if(e.addr==addr&&e.pathAddr==pathAddr&&e.iconAddr==iconAddr&&e.modsAddr==modsAddr){
                    return &e;
                }
                // Same entity ID with updated pointers/components: reset entry in place.
                memset(&e,0,sizeof(e));
                e.gen=gen;e.id=id;e.addr=addr;e.pathAddr=pathAddr;e.iconAddr=iconAddr;e.modsAddr=modsAddr;
                return &e;
            }
            if(e.gen!=gen&&firstFree==kSize)firstFree=idx;
        }
        uint32_t target=(firstFree<kSize)?firstFree:h;
        EntityMeta& e=slots[target];
        memset(&e,0,sizeof(e));
        e.gen=gen;e.id=id;e.addr=addr;e.pathAddr=pathAddr;e.iconAddr=iconAddr;e.modsAddr=modsAddr;
        return &e;
    }
};

// Cover both the object and the floating destination label above it.
struct ClickGuards {
    struct Mark { float sx,sy; };
    Mark marks[32]{};
    int count=0;
    float scale=1.f;
    U64 resumeAt=0;
    bool suppressed=false,unmapped=false;

    void beginScan(U64 now,int height){
        count=0;
        scale=clampf(height/1080.f,1.f,3.f);
        unmapped=false;
        suppressed=now<resumeAt;
    }
    void suppressInteractions(U64 now){
        suppressed=true;
        resumeAt=now+350; // bridge brief losses of the entity during scans
    }
    bool blocksInteraction(float x,float y)const{
        return suppressed||blocks(x,y);
    }
    // Slide the move-only cursor along the intended heading before trying
    // sideways offsets. Never reverse the player to dodge a floating label.
    bool steer(float ox,float oy,float& x,float& y,int width,int height)const{
        if(!blocks(x,y))return true;
        float dx=x-ox,dy=y-oy;
        float len=sqrtf(dx*dx+dy*dy);
        if(len<1.f)return false;
        dx/=len;dy/=len;
        for(int i=1;i<=12;++i){
            float offset=i*32.f*scale;
            float cx[]={x+dx*offset,x-dx*offset,x-dy*offset,x+dy*offset};
            float cy[]={y+dy*offset,y-dy*offset,y+dx*offset,y-dx*offset};
            for(int k=0;k<4;++k){
                if(k==1&&len-offset<40.f)continue;
                if(cx[k]<=width*.06f||cx[k]>=width*.94f||cy[k]<=height*.08f||cy[k]>=height*.82f)continue;
                if(blocks(cx[k],cy[k]))continue;
                x=cx[k];y=cy[k];return true;
            }
        }
        return false;
    }
    bool blocks(float x,float y)const{
        for(int i=0;i<count;++i){
            float dx=x-marks[i].sx,dy=y-marks[i].sy;
            if(fabsf(dx)<=155.f*scale&&dy>=-195.f*scale&&dy<=85.f*scale)return true;
        }
        return false;
    }
};

struct Logic {
    ClickGuards guards{};
    // Do not approach a prop beside a travel object only to turn back when
    // the player reaches the no-interaction radius.
    Cell travelObjects[32]{};
    int nTravelObjects=0;
    bool nearTravelObject(Cell p)const{
        for(int i=0;i<nTravelObjects;++i){
            if(dist(travelObjects[i],p)<=32*32)return true;
        }
        return false;
    }
    const HostAbi* h=nullptr;
    Targets targets{};
    Grid grid{};
    Route* route=nullptr;
    EntityMetaCache* metaCache=nullptr;
    SnapshotAbi snap{};

    char area[128]={};
    char areaName[128]={};
    U64 zone=0,lastScan=0,gridRetry=0,skillScanAt=0,uiScanAt=0;
    U64 roomRevision=0;
    bool inMap=false,hasGoal=false,ambiguous=false;
    bool areaDirty=false; // set by EventsService AREA_CHANGE callback
    bool endgameOnly=false;
    int navMode=NavAuto;

    // Kiting, Entangle, Ground Effect & Dodge Roll configuration synced from WalkerConfig
    bool kiteEnabled=true;
    bool kiteAlwaysStrafe=false;
    int kiteRange=32;
    bool entangleLead=true;
    bool avoidGroundEffects=true;
    bool dodgeEnabled=true;
    int dodgeDamagePct=12;
    bool dodgeOnHazard=true;
    bool dodgeOnThreat=true;

    // Looting priority configuration (Pick My Loot / external auto-looter yield)
    bool lootYieldEnabled=true;
    int lootRange=40;
    int lootWaitMs=650;

    // Auto-interact configuration synced from WalkerConfig (Pots/Urns/Breakables removed)
    bool interactEnabled=true;
    int interactRange=45;
    bool interactScreenRare=true;
    bool interactShrines=true;
    bool interactChests=true;
    bool interactSpecial=true;

    // Endgame Mechanics configuration synced from WalkerConfig
    bool mechEssence=true;
    bool mechExpedition=true;
    int expeditionCharges=5;
    bool mechBreach=true;
    bool mechRitual=true;
    bool mechDelirium=true;
    bool mechAbyss=true;
    bool mechIncursion=true;

    // SDK feature availability flags (detected cleanly via HostAbi::size_bytes)
    bool sdkHasAreaId=false;
    bool sdkHasRooms=false;
    bool sdkHasActorAction=false;
    bool sdkHasPathfinding=false;
    bool sdkHasHostAuto=false;
    bool sdkHasUiFind=false;
    bool sdkHasInfoWindow=false;
    bool sdkHasHeightGrid=false;
    bool sdkHasGroundEffect=false;
    bool sdkHasOverlay=false;
    bool sdkHasEntityScanFlags=false;

    // Live player action / UI / skill state from SDK v6
    bool playerUsingAbility=false;
    bool actionValid=false;
    U64 lastAbilityStart=0;
    bool playerMoving=false;
    bool deathScreenOpen=false;
    bool hostAutoActive=false;
    int playerAnimId=0;
    int gamePathNodes=0;
    SkillBarSlot barSlots[16]={};
    int barSkillCount=0;

    // Ground Effect hazards & incoming threat telemetry
    static constexpr int kMaxHazards=12;
    Hazard hazards[kMaxHazards]={};
    int nHazard=0;
    bool inHazard=false;
    bool incomingThreat=false;
    // Check hostile actions independently of cast range and attack target selection.
    static constexpr int kThreatChecks=16,kWatchRange=80;
    struct Attacker {uintptr_t actor;Cell pos;int rank;bool boss;bool elite;};
    struct Attack {Cell source,impact;bool directional;float dangerRadius;bool elite;};
    Attacker attackers[kThreatChecks]={};
    Attack attacks[kThreatChecks]={};
    int nAttackers=0,nAttacks=0;
    bool evading=false;
    bool tookDamageBurst=false;
    bool lowVital=false;
    bool needKite=false;
    bool combatStrafe=false;
    bool shouldDodge=false;
    const char* dodgeReason=nullptr;
    int closestEnemyDistSq=0x3fffffff;
    int closeEnemyCount=0;
    bool closestEnemyIsBoss=false;
    int peakPool=0,damageBurstPct=0;
    U64 peakPoolAt=0;

    // Kiting / Evasion output (screen coordinates to move/dodge toward)
    bool hasKiteAim=false;
    Cell kiteCell{};
    float kiteAimX=0,kiteAimY=0;
    float prevKiteDx=0,prevKiteDy=0;
    int orbitSign=1; // +1 or -1 for fluid tangential orbital kiting

    // Bounded ground loot wait in addition to the direct Pick My Loot signal
    static constexpr int kMaxLoot=64;
    static constexpr int kMaxSeenLoot=128;
    LootCand curLoot[kMaxLoot]={};
    int nCurLoot=0;
    unsigned prevLootIds[kMaxLoot]={};
    int nPrevLoot=0;
    unsigned pendingLootIds[kMaxLoot]={};
    int nPendingLoot=0;
    unsigned seenLootIds[kMaxSeenLoot]={};
    int seenLootHead=0;
    int nearbyLootCount=0;
    unsigned lootPickedCount=0;
    U64 lootWaitUntil=0;
    bool lootWaitActive=false;

    // 7-Tier Priority constants & world interactables state
    static constexpr int kImmediateCombatRange=38; // Tier 1 Immediate Combat radius (cells)
    static constexpr int kTier2Range=35;           // Tier 2 Instant Buffs (Shrines & Delirium Mirrors) radius
    static constexpr int kMaxInteract=24;
    static constexpr int kMaxInteractRec=64;
    static constexpr int kInteractClickDist=20;    // cells from prop/walkable edge within which clicking works
    bool hasImmediateEnemy=false;
    struct NearbyProbe {
        unsigned id;
        int type,subtype,state,rarity,distCells;
        bool hasChest,hasIcon,hasTgt;
        char pathTail[44];
        char iconTail[24];
        const char* decision=nullptr; // Static strings only, shared with the diagnostics panel.
    };
    static constexpr int kMaxProbes=6;
    NearbyProbe probes[kMaxProbes]={};
    int nProbes=0;

    void noteProbe(unsigned id,const char* decision){
        for(int i=0;i<nProbes;++i){
            if(probes[i].id==id){probes[i].decision=decision;return;}
        }
    }

    void skipContent(unsigned id,const char* reason){
        if(!contentSkip)contentSkip=reason;
        noteProbe(id,reason);
    }

    // Cache terrain geometry only. Projection, travel guards, target and
    // chest state are refreshed on every scan.
    struct Approach {
        unsigned id;
        Cell from,to,edge;
        bool direct,reachable;
    };
    Approach approaches[32]{};
    InteractCand interacts[kMaxInteract]={};
    int nInteract=0;
    const char* contentSkip=nullptr;
    InteractRecord interactRecs[kMaxInteractRec]={};
    U64 scanNow=0;
    unsigned interactId=0;
    int interactKind=InteractNone;
    int interactDistSq=0;
    Cell interactCell{};
    Cell interactApproach{};
    float interactApproachX=0,interactApproachY=0;
    bool hasInteractApproachScreen=false;
    bool interactNeedsRoute=false;
    bool interactHasDirectScreen=false;
    bool interactHighValue=false;
    bool targetKnown=false,targeted=false,guardedChest=false;

    // Expedition optimal explosive chain planner & state machine (intent == 5)
    static constexpr int kMaxExpNodes=64;
    static constexpr int kMaxExpCharges=10;
    static constexpr int kExpReach=84; // safe margin under PoE2's 90-cell tether reach
    static constexpr int kExpBlast=30; // PoE2 standard 30-cell blast radius
    ExpNode expNodes[kMaxExpNodes]={};
    int nExpNodes=0;
    bool hasExpDetonator=false;
    unsigned expDetonatorId=0;
    Cell expDetonatorPos{};
    float expDetonatorX=0,expDetonatorY=0;
    bool expDetonatorHasScreen=false;
    Cell expPlan[kMaxExpCharges]={};
    int expPlanCount=0;
    int expPlanPlaced=0;
    int expPlanScore=0;
    int expPlanNodeCount=0;
    int expPending=0,expRetries=0;
    U64 expIssuedAt=0,expBlockedUntil=0,expPlanRetryAt=0,detonatorOffAt=0;
    bool detonatorInactive=false;
    unsigned charges[16]{},previousCharges[16]{};
    int chargeCount=0,previousCount=0;
    bool newCharge=false;
    bool expPlanReady=false;
    bool expDetonated=false;
    int expAction=0; // 0=none, 1=place charge at expTargetCell, 2=click Detonator
    Cell expTargetCell{};
    int expTargetDistSq=0;

    // Goal tracking, travel momentum (anti-backtrack), mob density clusters,
    static constexpr int kMaxCands=8;
    static constexpr int kMaxMobNodes=48;
    GoalCand cands[kMaxCands]={};
    int candCount=0;
    int goalKind=GoalNone;
    Cell player{},goal{},rawGoal{};
    Cell failedGoal{};
    U64 failedGoalUntil=0;
    Cell prevTrackPos{};
    bool hasTrackPos=false;
    float headX=0.f,headY=0.f;
    Cell liveBossPos{},nearestMonsterPos{},densePackPos{};
    unsigned liveBossId=0,engagedBossId=0;
    U64 bossHoldUntil=0;
    unsigned foughtBoss=0;
    U64 lastFoughtAt=0;
    unsigned beforeDeath[kMaxLoot]{};
    int beforeDeathCount=0;
    bool freshBossLoot=false;
    unsigned lastDropIds[kMaxLoot]{};
    int lastDropCount=0;
    Cell dropOrigin{};
    U64 bossDropDeadline=0,bossPickupDeadline=0,lastBossLootAt=0;
    unsigned breachId=0;
    Cell breachCenter{};
    U64 breachEntered=0,breachUntil=0,starterMissingAt=0;
    bool starterVisible=false,breachActive=false,waveSeen=false;
    unsigned deliriumId=0;
    Cell deliriumCenter{};
    U64 deliriumEntered=0,deliriumMissingAt=0;
    bool deliriumVisible=false;
    Cell waveTarget{};
    int waveDistance=0;
    bool insideBossArea=false;
    Cell lastBossPos{},spawnPoint{};
    bool hasLiveBoss=false,hasNearestMonster=false,hasDensePack=false;
    int nearestMonsterDist=0x3fffffff;
    int densePackWeight=0,densePackCount=0;
    MobNode mobNodes[kMaxMobNodes]={};
    int nMobNodes=0;
    int roomsTotal=0,roomsMatched=0;

    // Combat candidates, zero-damage prop watchdog, & predictive target-lead telemetry
    static constexpr int kMaxHits=16;
    static constexpr int kMaxIgnoredEnemies=16;
    Hit hits[kMaxHits]={};
    IgnoredEnemy ignoredEnemies[kMaxIgnoredEnemies]={};
    unsigned watchTargetId=0;
    int watchTargetPool=0;
    U64 watchTargetAt=0;
    int aimHpPool=0;
    int nHit=0,tiles=0,matched=0;
    int radius=65,look=24;
    const char* status="Idle";
    float aimX=0,aimY=0;
    float targetX=0,targetY=0; // monster position before projectile lead
    Cell aimCell{};
    float playerScreenX=0,playerScreenY=0;
    bool hasPlayerScreen=false;
    unsigned aimId=0,stickyId=0;
    int aimRarity=0,aimTier=3;
    unsigned prevAimId=0;
    float prevAimWx=0,prevAimWy=0;
    float aimVelX=0,aimVelY=0;
    U64 prevAimAt=0;
    bool aimLeadApplied=false;
    // 0 idle, 1 combat, 2 navigation/evasion, 3 interact/mechanic, 4 looting (Pick My Loot), 5 expedition
    int intent=0;
    float cachedScale=0;

    // Self-calibrated local world_to_screen_matrix projection & entity-cache telemetry
    int localProjMode=0; // 0=ABI fallback, 1=DirectX row-vec (v*M), 2=col-vec (M*v)
    U64 lastProjCalibAt=0;
    unsigned metaCacheHits=0,metaCacheMisses=0;
    mutable unsigned localProjCalls=0,abiProjCalls=0;

    void ensureMetaCache(){
        if(!metaCache)metaCache=(EntityMetaCache*)calloc(1,sizeof(EntityMetaCache));
        if(metaCache&&metaCache->gen==0)metaCache->gen=1;
    }

    void freeMetaCache(){
        free(metaCache);
        metaCache=nullptr;
    }

    EntityMeta* getOrCreateMeta(uint32_t id,uintptr_t addr,uintptr_t pathAddr,uintptr_t iconAddr,uintptr_t modsAddr){
        if(!id)return nullptr;
        ensureMetaCache();
        if(!metaCache)return nullptr;
        return metaCache->getOrCreate(id,addr,pathAddr,iconAddr,modsAddr);
    }

    static bool projectMatrix(const SnapshotAbi& s,int mode,float wx,float wy,float wz,float& sx,float& sy){
        if(s.screen_width<=0||s.screen_height<=0)return false;
        const float* m=s.world_to_screen_matrix;
        float x=0.f,y=0.f,w=0.f;
        if(mode==1){
            // DirectX row-major matrix with row-vector [wx, wy, wz, 1] * M
            x=wx*m[0]+wy*m[4]+wz*m[8]+m[12];
            y=wx*m[1]+wy*m[5]+wz*m[9]+m[13];
            w=wx*m[3]+wy*m[7]+wz*m[11]+m[15];
        }else if(mode==2){
            // Row-major matrix with column-vector M * [wx, wy, wz, 1]^T
            x=m[0]*wx+m[1]*wy+m[2]*wz+m[3];
            y=m[4]*wx+m[5]*wy+m[6]*wz+m[7];
            w=m[12]*wx+m[13]*wy+m[14]*wz+m[15];
        }else return false;
        if(!(w>0.0001f))return false;
        float invW=1.f/w;
        sx=(x*invW+1.f)*0.5f*(float)s.screen_width;
        sy=(1.f-y*invW)*0.5f*(float)s.screen_height;
        return true;
    }

    void calibrateLocalProjection(U64 now){
        hasPlayerScreen=false;
        if(!h||!h->render.world_to_screen||!snap.player.is_valid){localProjMode=0;return;}
        hasPlayerScreen=h->render.world_to_screen(
            snap.player.world_x,snap.player.world_y,snap.player.world_z,
            &playerScreenX,&playerScreenY)!=0;
        ++abiProjCalls;
        if(!hasPlayerScreen||snap.screen_width<=0||snap.screen_height<=0){localProjMode=0;return;}

        bool hasMat=false;
        for(int i=0;i<16;++i){if(snap.world_to_screen_matrix[i]!=0.f){hasMat=true;break;}}
        if(!hasMat){localProjMode=0;return;}

        if(localProjMode==1||localProjMode==2){
            float tx=0.f,ty=0.f;
            if(projectMatrix(snap,localProjMode,snap.player.world_x,snap.player.world_y,snap.player.world_z,tx,ty)&&
               fabsf(tx-playerScreenX)<1.5f&&fabsf(ty-playerScreenY)<1.5f){
                return;
            }
            localProjMode=0;
            lastProjCalibAt=0;
        }

        if(lastProjCalibAt&&now>=lastProjCalibAt&&now-lastProjCalibAt<500)return;
        lastProjCalibAt=now;

        float ox=snap.player.world_x+120.f,oy=snap.player.world_y+70.f,oz=snap.player.world_z;
        float refX=0.f,refY=0.f;
        bool hasRef=h->render.world_to_screen(ox,oy,oz,&refX,&refY)!=0;
        ++abiProjCalls;
        if(!hasRef)return;

        for(int mode=1;mode<=2;++mode){
            float p1x=0.f,p1y=0.f,p2x=0.f,p2y=0.f;
            if(projectMatrix(snap,mode,snap.player.world_x,snap.player.world_y,snap.player.world_z,p1x,p1y)&&
               projectMatrix(snap,mode,ox,oy,oz,p2x,p2y)&&
               fabsf(p1x-playerScreenX)<1.5f&&fabsf(p1y-playerScreenY)<1.5f&&
               fabsf(p2x-refX)<1.5f&&fabsf(p2y-refY)<1.5f){
                localProjMode=mode;
                return;
            }
        }
    }

    bool worldToScreenFast(float wx,float wy,float wz,float& sx,float& sy)const{
        if(localProjMode!=0){
            ++localProjCalls;
            return projectMatrix(snap,localProjMode,wx,wy,wz,sx,sy);
        }
        if(!h||!h->render.world_to_screen)return false;
        ++abiProjCalls;
        return h->render.world_to_screen(wx,wy,wz,&sx,&sy)!=0;
    }

    void detectCapabilities(){
        sdkHasAreaId          = HAS_HOST_TAIL(h, get_area_id);
        sdkHasRooms           = HAS_HOST_TAIL(h, enumerate_area_rooms);
        sdkHasActorAction     = HAS_HOST_TAIL(h, read_actor_action);
        sdkHasPathfinding     = HAS_HOST_TAIL(h, read_pathfinding);
        sdkHasHostAuto        = HAS_HOST_TAIL(h, get_host_automation_active);
        sdkHasUiFind          = HAS_HOST_TAIL(h, ui_find_elements);
        sdkHasInfoWindow      = HAS_HOST_TAIL(h, info_window_begin) && HAS_HOST_TAIL(h, info_window_end);
        sdkHasHeightGrid      = h && h->terrain.get_height_grid != nullptr;
        sdkHasGroundEffect    = HAS_HOST_TAIL(h, read_ground_effect);
        sdkHasOverlay         = h && h->size_bytes >= offsetof(HostAbi, overlay) + sizeof(h->overlay) &&
                                h->overlay.set_include_sleeping_entities != nullptr;
        sdkHasEntityScanFlags = HAS_HOST_TAIL(h, set_entity_scan_flags);
    }

    void logInfo(const char* msg)const{
        if(h&&h->log.log&&msg)h->log.log("Info",msg);
    }
    void logWarn(const char* msg)const{
        if(h&&h->log.log&&msg)h->log.log("Warning",msg);
    }

    void reset(){
        grid.clear();
        if(route)route->reset();
        if(metaCache)metaCache->clear();
        area[0]=0;areaName[0]=0;
        hasGoal=ambiguous=inMap=false;
        hasLiveBoss=hasNearestMonster=hasDensePack=false;
        liveBossId=engagedBossId=0;bossHoldUntil=0;insideBossArea=false;
        lastDropCount=0;foughtBoss=0;lastFoughtAt=0;beforeDeathCount=0;freshBossLoot=false;
        bossDropDeadline=bossPickupDeadline=lastBossLootAt=0;
        breachId=0;breachEntered=breachUntil=starterMissingAt=0;
        breachActive=starterVisible=waveSeen=false;
        deliriumId=0;deliriumEntered=deliriumMissingAt=0;
        deliriumVisible=false;
        nearestMonsterDist=0x3fffffff;
        densePackWeight=densePackCount=nMobNodes=0;
        hasTrackPos=false;headX=headY=0.f;
        candCount=0;goalKind=GoalNone;
        roomsTotal=roomsMatched=0;roomRevision=0;
        guards=ClickGuards{};
        for(auto& a:approaches)a={};
        failedGoalUntil=0;
        nTravelObjects=0;
        nHit=nHazard=nInteract=nProbes=nCurLoot=nPrevLoot=nPendingLoot=matched=tiles=intent=0;
        nExpNodes=0;hasExpDetonator=false;expDetonatorId=0;expDetonatorHasScreen=false;
        expPending=expRetries=chargeCount=previousCount=0;
        expIssuedAt=expBlockedUntil=expPlanRetryAt=detonatorOffAt=0;
        expPlanCount=expPlanPlaced=expPlanScore=expPlanNodeCount=0;expPlanReady=expDetonated=false;expAction=0;expTargetDistSq=0;
        seenLootHead=0;nearbyLootCount=0;lootWaitUntil=0;lootWaitActive=false;
        for(int i=0;i<kMaxSeenLoot;++i)seenLootIds[i]=0;
        for(int i=0;i<kMaxIgnoredEnemies;++i)ignoredEnemies[i]={};
        watchTargetId=0;watchTargetPool=0;watchTargetAt=0;aimHpPool=0;
        lastScan=gridRetry=skillScanAt=uiScanAt=0;
        zone=0;aimId=stickyId=0;aimRarity=0;aimTier=3;
        prevAimId=0;prevAimWx=prevAimWy=aimVelX=aimVelY=0;prevAimAt=0;aimLeadApplied=false;
        interactId=0;interactKind=InteractNone;interactDistSq=0;
        hasInteractApproachScreen=interactNeedsRoute=interactHasDirectScreen=interactHighValue=false;
        for(int i=0;i<kMaxInteractRec;++i)interactRecs[i]={};
        cachedScale=0;areaDirty=false;
        actionValid=false;lastAbilityStart=0;
        playerUsingAbility=playerMoving=deathScreenOpen=hostAutoActive=false;
        playerAnimId=0;gamePathNodes=0;barSkillCount=0;
        nAttackers=nAttacks=0;evading=false;
        inHazard=incomingThreat=tookDamageBurst=lowVital=needKite=combatStrafe=shouldDodge=false;
        dodgeReason=nullptr;hasKiteAim=false;prevKiteDx=prevKiteDy=0;orbitSign=1;
        closestEnemyDistSq=0x3fffffff;closeEnemyCount=0;closestEnemyIsBoss=false;
        peakPool=0;peakPoolAt=0;damageBurstPct=0;
    }

    bool readStr(uintptr_t a,char* out,int cap)const{
        if(!a||!out||cap<2||!h||!h->memory.read_string)return false;
        out[0]=0;
        size_t n=h->memory.read_string(a,out,(size_t)cap);
        if(n<2)return false;
        out[cap-1]=0;
        return out[0]!=0;
    }

    bool readWStrNarrow(uintptr_t a,char* out,int cap)const{
        if(!a||!h||!h->memory.read_wstring||!out||cap<2)return false;
        wchar_t wbuf[128]={};
        size_t n=h->memory.read_wstring(a,wbuf,128);
        if(n<2)return false;
        int len=low(cap-1,(int)n-1);
        int j=0;
        for(int i=0;i<len&&wbuf[i];++i){
            wchar_t wc=wbuf[i];
            out[j++]=(wc<128)?(char)wc:'?';
        }
        out[j]=0;
        return j>0;
    }

    void addCandidate(Cell p,int kind,Cell roomMin={},Cell roomMax={}){
        if(!grid.inside(p))return;
        if(!grid.snap(p,35))return;
        for(int i=0;i<candCount;++i){
            if(dist(cands[i].p,p)<=36*36){
                if(kind<cands[i].kind){cands[i].p=p;cands[i].kind=kind;}
                if(kind==GoalAreaRoom){cands[i].roomMin=roomMin;cands[i].roomMax=roomMax;}
                return;
            }
        }
        if(candCount<kMaxCands){
            cands[candCount++]={p,kind,false,roomMin,roomMax};
        }
    }

    static int visitRoom(const AreaRoomAbi* room,void* user){
        auto& b=*(Logic*)user;
        if(!room||!room->name)return 1;
        ++b.roomsTotal;
        if(isCheckpointPath(room->name)||!b.targets.matchesRoom(room->name,b.area))return 1;
        int gx=int(room->grid_x+0.5f),gy=int(room->grid_y+0.5f);
        if(gx<=0&&gy<=0&&(room->max_tile_x>0||room->max_tile_y>0)){
            gx=((room->min_tile_x+room->max_tile_x)/2)*23+11;
            gy=((room->min_tile_y+room->max_tile_y)/2)*23+11;
        }
        Cell p{gx,gy};
        if(!b.grid.inside(p))return 1;
        ++b.roomsMatched;
        // SDK room bounds are tile coordinates, with 23 grid cells per tile.
        b.addCandidate(p,GoalAreaRoom,{int(room->min_tile_x)*23,int(room->min_tile_y)*23},
                                    {int(room->max_tile_x)*23,int(room->max_tile_y)*23});
        return 1;
    }

    static int visitTile(const TgtLocationAbi* loc,void* user){
        auto& b=*(Logic*)user;
        if(!loc)return 1;
        ++b.tiles;
        char path[512];
        if(!b.readStr(loc->path_addr,path,512)||isCheckpointPath(path)||!b.targets.matches(path,b.area))return 1;
        if(loc->tile_x<0||loc->tile_y<0||loc->tile_x>360||loc->tile_y>360)return 1;
        Cell p{loc->tile_x*23+11,loc->tile_y*23+11};
        if(loc->x>=0&&loc->y>=0&&loc->x<b.grid.w&&loc->y<b.grid.h&&
            ((loc->tile_x==0&&loc->tile_y==0&&(loc->x>23||loc->y>23))||
             (ab(int(loc->x)-p.x)<11&&ab(int(loc->y)-p.y)<11)))
            p={int(loc->x),int(loc->y)};
        if(!b.grid.inside(p))return 1;
        if(!b.matched)b.rawGoal=p;
        else if(dist(p,b.rawGoal)>46*46)b.ambiguous=true;
        ++b.matched;
        b.addCandidate(p,GoalTile);
        return 1;
    }

    static int visitSkill(const ActiveSkillAbi* s,void* user){
        auto& b=*(Logic*)user;
        if(!s||!s->is_on_skill_bar)return 1;
        int idx=s->skill_slot_index;
        if(idx<0||idx>=16)return 1;
        auto& slot=b.barSlots[idx];
        slot.valid=true;
        slot.canBeUsed=s->can_be_used!=0;
        slot.maxUses=s->max_uses;
        slot.activeCooldowns=s->total_active_cooldowns;
        slot.cooldownMs=s->total_cooldown_ms;
        if(!b.readStr(s->name_addr,slot.name,sizeof(slot.name)))slot.name[0]=0;
        ++b.barSkillCount;
        return 1;
    }

    bool isSkillSlotReady(int slotIndex)const{
        if(slotIndex<0||slotIndex>=16)return true;
        const auto& s=barSlots[slotIndex];
        if(!s.valid)return true;
        if(!s.canBeUsed)return false;
        if(s.maxUses>0&&s.activeCooldowns>=s.maxUses)return false;
        return true;
    }

    void setGoal(Cell p,int kind){
        // A blocked boss tile can be visible but unreachable. Try a casting
        // position on the player's side instead of reusing the failed path.
        if(kind==GoalLiveBoss&&scanNow<failedGoalUntil&&dist(p,failedGoal)<=8*8){
            Cell boss=p;
            for(int i=1;i<=4;i++){
                Cell candidate{boss.x+(player.x-boss.x)*i/5,boss.y+(player.y-boss.y)*i/5};
                if(grid.snap(candidate,6)&&dist(candidate,boss)>8*8&&dist(candidate,player)>12*12&&
                   grid.clearSpellLine(candidate,boss)){p=candidate;break;}
            }
        }
        if(!grid.snap(p,35)){hasGoal=false;goalKind=GoalNone;if(route)route->reset();return;}
        bool movedFar=!hasGoal||goalKind!=kind||dist(p,goal)>(kind==GoalMonster||kind==GoalLiveBoss?8*8:2*2);
        if(movedFar){
            goal=p;
            if(route)route->reset();
        }
        hasGoal=true;
        goalKind=kind;
    }

    void addHazard(Cell p,float rGrid,float wx,float wy,float wz,const char* typeName){
        if(nHazard>=kMaxHazards)return;
        // Merge near-duplicate hazards at the same cell.
        for(int i=0;i<nHazard;++i){
            if(dist(hazards[i].p,p)<=4*4){
                if(rGrid>hazards[i].radius)hazards[i].radius=rGrid;
                return;
            }
        }
        auto& hz=hazards[nHazard++];
        hz.p=p;hz.radius=rGrid;hz.wx=wx;hz.wy=wy;hz.wz=wz;
        copyText(hz.type,sizeof(hz.type),typeName&&typeName[0]?typeName:"GroundEffect");
    }

    static bool isFriendlyGroundEffect(const char* typeId){
        if(!typeId||!typeId[0])return false;
        return containsCI(typeId,"consecrated")||containsCI(typeId,"heal")||
               containsCI(typeId,"ally")||containsCI(typeId,"friendly")||containsCI(typeId,"shrine");
    }

    static bool containsBoundaryWordCI(const char* hay,const char* needle){
        if(!hay||!needle||!*needle)return false;
        auto isAlpha=[](char c){return (c>='a'&&c<='z')||(c>='A'&&c<='Z');};
        auto isLower=[](char c){return c>='a'&&c<='z';};
        auto isUpper=[](char c){return c>='A'&&c<='Z';};
        for(const char* h=hay;*h;++h){
            const char* a=h;const char* b=needle;
            while(*a&&*b&&fold(*a)==fold(*b)){++a;++b;}
            if(!*b){
                bool startOk=(h==hay)||!isAlpha(h[-1])||(isLower(h[-1])&&isUpper(h[0]));
                bool endOk=(*a==0)||!isAlpha(*a)||isUpper(*a)||
                           ((*a=='s'||*a=='S')&&(a[1]==0||!isAlpha(a[1])||isUpper(a[1])));
                if(startOk&&endOk)return true;
            }
        }
        return false;
    }

    static bool isPortalPath(const char* path){
        return containsCI(path,"portal")||containsCI(path,"hideout")||
               containsCI(path,"hide_out")||containsCI(path,"hide out")||
               containsCI(path,"waypoint")||containsCI(path,"areatransition")||
               containsCI(path,"area_transition")||containsCI(path,"mapreturn");
    }

    static bool isCheckpointPath(const char* path){
        if(!path||!path[0])return false;
        return containsCI(path,"checkpoint")||containsCI(path,"check_point")||
               containsCI(path,"check point")||containsCI(path,"respawnpoint")||containsCI(path,"respawn_point");
    }

    static bool isHardBreakablePath(const char* path){
        if(!path||!path[0])return false;
        bool vesselWord=containsCI(path,"vessel")&&!containsCI(path,"vaal");
        return vesselWord||
               containsBoundaryWordCI(path,"pot")||containsBoundaryWordCI(path,"urn")||
               containsBoundaryWordCI(path,"jar")||containsBoundaryWordCI(path,"jug")||
               containsBoundaryWordCI(path,"pod")||containsBoundaryWordCI(path,"egg")||
               containsBoundaryWordCI(path,"keg")||
               containsCI(path,"vase")||containsCI(path,"amphora")||
               containsCI(path,"pottery")||containsCI(path,"ceramic")||
               containsCI(path,"terracotta")||containsCI(path,"porcelain")||
               containsCI(path,"clay")||containsCI(path,"pitcher")||
               containsCI(path,"ewer")||containsCI(path,"crock")||
               containsCI(path,"gourd")||containsCI(path,"canister")||
               containsCI(path,"bottle")||containsCI(path,"flagon")||
               containsCI(path,"decanter")||containsCI(path,"cauldron")||
               containsCI(path,"bucket")||containsCI(path,"cask")||
               containsCI(path,"basket")||containsCI(path,"breakable")||
               containsCI(path,"destructible")||containsCI(path,"boulder")||
               containsCI(path,"rubble")||containsCI(path,"debris")||
               containsCI(path,"bonepile")||containsCI(path,"bones")||
               containsCI(path,"cairn")||containsCI(path,"cocoon")||
               containsCI(path,"nest")||containsCI(path,"pustule")||
               containsCI(path,"mushroom")||containsCI(path,"corpse")||
               containsCI(path,"deadbody")||containsCI(path,"cadaver")||
               containsCI(path,"carcass")||containsCI(path,"victim")||
               containsCI(path,"coffin")||containsCI(path,"sarcophagus")||
               containsCI(path,"tomb")||containsCI(path,"stump")||
               containsCI(path,"rottenlog")||containsCI(path,"rotten_log")||
               containsCI(path,"log_")||containsCI(path,"planks")||
               containsCI(path,"loosebrick")||containsCI(path,"loose_brick")||
               containsCI(path,"grate")||containsCI(path,"trash")||
               containsCI(path,"wardrobe")||containsCI(path,"scarecrow")||
               containsCI(path,"figurine")||containsCI(path,"stackedrocks")||
               containsCI(path,"stacked_rocks")||containsCI(path,"petrosphere")||
               containsCI(path,"weaponrack")||containsCI(path,"weapon_rack")||
               containsCI(path,"armourrack")||containsCI(path,"armour_rack")||
               containsCI(path,"armouryrack")||containsCI(path,"armoury_rack");
    }

    static bool isSoftContainerPath(const char* path){
        if(!path||!path[0])return false;
        return containsCI(path,"crate")||containsCI(path,"barrel")||
               containsCI(path,"sack")||containsCI(path,"bench")||
               containsBoundaryWordCI(path,"case")||containsBoundaryWordCI(path,"rack")||
               containsBoundaryWordCI(path,"bell");
    }

    static bool isBreakablePropPath(const char* path){
        return isHardBreakablePath(path)||isSoftContainerPath(path);
    }

    // A specific container name is required for props without a Chest component.
    static bool supplyContainer(const char* name){
        return containsCI(name,"supplies")||containsCI(name,"supplychest")||
               containsCI(name,"supply_chest")||containsCI(name,"supplycrate")||
               containsCI(name,"supplywagon")||containsCI(name,"supplycart")||
               containsCI(name,"strongbox")||containsCI(name,"strong_box");
    }

    static bool isLeagueSupplyPath(const char* path){
        if(!path||!path[0])return false;
        return containsCI(path,"suppl")||containsCI(path,"conqueror")||
               containsCI(path,"conquest")||containsCI(path,"varric")||
               containsCI(path,"stockpile")||containsCI(path,"cargo")||
               containsCI(path,"provision")||containsCI(path,"ration")||
               containsCI(path,"munition")||containsCI(path,"military")||
               containsCI(path,"militia")||containsCI(path,"battalion")||
               containsCI(path,"warchest")||containsCI(path,"war_chest")||
               containsCI(path,"warcache")||containsCI(path,"war_cache")||
               containsCI(path,"caravan")||containsCI(path,"supplywagon")||
               containsCI(path,"supplycart")||containsCI(path,"strongbox")||
               containsCI(path,"cache")||containsCI(path,"resource")||
               containsCI(path,"outpost")||containsCI(path,"faction")||
               containsCI(path,"stronghold")||containsCI(path,"treasury")||
               containsCI(path,"armoury")||containsCI(path,"arsenal")||
               containsCI(path,"hoard")||containsCI(path,"coffer")||
               containsCI(path,"trove")||containsCI(path,"vault");
    }

    static bool isKnownNormalChestPath(const char* path){
        const char* base=pathBasename(path);
        if(!base||!base[0])return false;
        return containsCI(base,"chest")||containsCI(base,"strongbox")||
               containsCI(base,"strong_box")||containsCI(base,"cache")||
               containsCI(base,"coffer")||containsCI(base,"trove")||
               containsCI(base,"hoard")||containsCI(base,"vault")||
               containsCI(base,"reliquary")||containsCI(base,"treasury")||
               containsCI(base,"suppl")||containsCI(base,"armoury")||
               containsCI(base,"arsenal")||containsCI(base,"geode")||
               containsCI(base,"lockbox")||containsCI(base,"clasped")||
               containsCI(base,"locker")||containsCI(base,"trunk");
    }

    static bool isExcludedInteractPath(const char* path,bool hasIcon=false,bool isValuable=false){
        (void)hasIcon;
        if(!path||!path[0])return false;
        if(containsCI(path,"portal")||containsCI(path,"waypoint")||
           isCheckpointPath(path)||containsCI(path,"areatransition")||
           containsCI(path,"stash")||containsCI(path,"mapdevice")||
           containsCI(path,"well")||containsCI(path,"craftingbench")||
           containsCI(path,"salvage")||containsCI(path,"reforging")||
           containsCI(path,"door")||containsCI(path,"gate")||
           containsCI(path,"lever")||containsCI(path,"switch"))return true;
        if(isHardBreakablePath(path)&&!containsCI(path,"strongbox"))return true;
        if(isSoftContainerPath(path)&&!isValuable&&!isLeagueSupplyPath(path))return true;
        return false;
    }

    static bool isExcludedMinimapIcon(const char* icon){
        if(!icon||!icon[0])return false;
        return isCheckpointPath(icon)||
               containsCI(icon,"waypoint")||containsCI(icon,"portal")||
               containsCI(icon,"transition")||containsCI(icon,"entrance")||
               containsCI(icon,"exit")||containsCI(icon,"door")||
               containsCI(icon,"gate")||containsCI(icon,"npc")||
               containsCI(icon,"vendor")||containsCI(icon,"master")||
               containsCI(icon,"stash")||containsCI(icon,"bench")||
               containsCI(icon,"well")||containsCI(icon,"boss")||
               containsCI(icon,"quest")||containsCI(icon,"ritual")||
               containsCI(icon,"essence")||containsCI(icon,"expedition")||
               containsCI(icon,"breach")||containsCI(icon,"delirium")||
               containsCI(icon,"abyss")||containsCI(icon,"incursion")||
               containsCI(icon,"sanctum")||containsCI(icon,"ultimatum")||
               containsCI(icon,"trial")||containsCI(icon,"harvest")||
               containsCI(icon,"blight")||containsCI(icon,"legion")||
               isHardBreakablePath(icon);
    }

    static bool isExcludedMinimapFallbackPath(const char* path){
        if(!path||!path[0])return false;
        return containsCI(path,"portal")||isCheckpointPath(path)||
               containsCI(path,"waypoint")||containsCI(path,"ritual")||
               containsCI(path,"essence")||containsCI(path,"expedition")||
               containsCI(path,"detonator")||containsCI(path,"mirror")||
               containsCI(path,"delirium")||containsCI(path,"sanctum")||
               containsCI(path,"ultimatum")||containsCI(path,"trial")||
               containsCI(path,"harvest")||containsCI(path,"blight")||
               containsCI(path,"legion")||containsCI(path,"breach")||
               containsCI(path,"abyss")||containsCI(path,"incursion")||
               containsCI(path,"door")||containsCI(path,"gate")||
               containsCI(path,"lever")||containsCI(path,"switch")||
               containsCI(path,"vendor")||containsCI(path,"npc")||
               containsCI(path,"boss")||containsCI(path,"transition")||
               containsCI(path,"entrance")||containsCI(path,"exit");
    }

    static bool isExpeditionDetonatorPath(const char* path){
        if(!path||!path[0])return false;
        return containsCI(path,"detonator");
    }

    static bool isEssencePath(const char* path){
        if(!path||!path[0])return false;
        return containsCI(path,"essence")&&!containsCI(path,"chest");
    }

    static bool isBreachWalkPath(const char* path){
        if(!path||!path[0])return false;
        if(containsCI(path,"clasped")||containsCI(path,"chest")||containsCI(path,"reward"))return false;
        return glob("*breach*start*",path)||glob("*breach*hand*",path)||
               glob("*breach*object*",path)||glob("*breach*spawner*",path)||
               glob("*breach*trigger*",path)||glob("*breach*initiator*",path)||
               glob("breach",path)||glob("*/breach",path);
    }

    static bool isRitualPath(const char* path){
        if(!path||!path[0])return false;
        return glob("*ritual*altar*",path)||glob("*ritual*totem*",path)||glob("*ritual*rune*",path);
    }

    static bool isDeliriumMirrorPath(const char* path){
        if(!path||!path[0])return false;
        return glob("*delirium*mirror*",path)||glob("*affliction*mirror*",path)||
               glob("*mirror*delirium*",path)||glob("*affliction*initiator*",path)||
               glob("*delirium*initiator*",path);
    }

    static bool isAbyssWalkPath(const char* path){
        if(!path||!path[0])return false;
        return glob("*abyss*crack*",path)||glob("*abyss*node*",path)||
               glob("*abyss*pit*",path)||glob("*lightless*crack*",path);
    }

    static bool isAbyssChestPath(const char* path){
        if(!path||!path[0])return false;
        return glob("*abyss*chest*",path)||glob("*abyss*trove*",path)||glob("*abyss*hoard*",path);
    }

    static bool isIncursionPath(const char* path){
        if(!path||!path[0])return false;
        if(containsCI(path,"portal")||containsCI(path,"exit")||
           containsCI(path,"return")||containsCI(path,"town"))return false;
        return containsCI(path,"incursion")||containsCI(path,"vaal_temple")||containsCI(path,"chronicle");
    }

    static bool isSpecialInteractPath(const char* path){
        if(!path||!path[0])return false;
        if(containsCI(path,"ritual"))return false;
        return containsCI(path,"effigy")||containsCI(path,"reliquary")||
               containsCI(path,"altar")||containsCI(path,"wisp");
    }

    bool isInteractIgnored(unsigned id,U64 now)const{
        if(!id)return true;
        for(int i=0;i<kMaxInteractRec;++i){
            if(interactRecs[i].id==id&&now<interactRecs[i].ignoreUntil)return true;
        }
        return false;
    }

    int interactAttempts(unsigned id,U64 now)const{
        if(!id)return 0;
        for(int i=0;i<kMaxInteractRec;++i){
            const auto& r=interactRecs[i];
            if(r.id==id){
                if(r.lastTryAt&&now>=r.lastTryAt&&now-r.lastTryAt<=8000)return r.tries;
                return 0;
            }
        }
        return 0;
    }

    int findOrAllocInteractSlot(unsigned id,U64 now){
        int freeSlot=-1,oldestSlot=0;
        U64 oldestAt=~(U64)0;
        for(int i=0;i<kMaxInteractRec;++i){
            if(interactRecs[i].id==id)return i;
            if(!interactRecs[i].id||(interactRecs[i].ignoreUntil&&now>=interactRecs[i].ignoreUntil)){
                if(freeSlot<0)freeSlot=i;
            }
            if(interactRecs[i].lastTryAt<oldestAt){
                oldestAt=interactRecs[i].lastTryAt;
                oldestSlot=i;
            }
        }
        int slot=(freeSlot>=0)?freeSlot:oldestSlot;
        interactRecs[slot]={id,0,0,0};
        return slot;
    }

    void recordInteractAttempt(unsigned id,U64 now,bool highVal=false){
        if(!id)return;
        int slot=findOrAllocInteractSlot(id,now);
        auto& r=interactRecs[slot];
        if(r.lastTryAt&&now>r.lastTryAt&&now-r.lastTryAt>8000)r.tries=0;
        ++r.tries;
        r.lastTryAt=now;
        int maxTries=highVal?6:3;
        U64 ignoreDur=highVal?25000ULL:60000ULL;
        if(r.tries>=maxTries)r.ignoreUntil=now+ignoreDur;
    }

    void ignoreInteract(unsigned id,U64 now,U64 durationMs=60000){
        if(!id)return;
        int slot=findOrAllocInteractSlot(id,now);
        interactRecs[slot].lastTryAt=now;
        interactRecs[slot].ignoreUntil=now+durationMs;
    }

    bool isLootSeen(unsigned id)const{
        for(int i=0;i<kMaxSeenLoot;++i){
            if(seenLootIds[i]==id)return true;
        }
        return false;
    }

    void markLootSeen(unsigned id){
        if(!id||isLootSeen(id))return;
        seenLootIds[seenLootHead]=id;
        seenLootHead=(seenLootHead+1)%kMaxSeenLoot;
    }

    void extendLootWindow(U64 now){
        if(!lootYieldEnabled)return;
        U64 until=now+(U64)lootWaitMs;
        if(until>lootWaitUntil)lootWaitUntil=until;
        lootWaitActive=(now<lootWaitUntil);
    }

    static void populatePathMeta(EntityMeta& m,const char* buf){
        m.flags|=MetaPathChecked;
        if(!buf||!buf[0])return;
        m.flags|=MetaHasPath;
        const char* tail=buf;
        size_t blen=strlen(buf);
        if(blen>42)tail=buf+(blen-42);
        copyText(m.pathTail,sizeof(m.pathTail),tail);

        if(isPortalPath(buf))m.flags|=MetaPortal;
        if(isCheckpointPath(buf))m.flags|=MetaCheckpoint;
        m.placedExplosive=containsCI(buf,"expedition")&&!containsCI(buf,"detonator")&&
            (containsCI(buf,"explosive")||containsCI(buf,"placedcharge"));
        if(isExpeditionDetonatorPath(buf))m.flags|=MetaExpDetonator;
        if(containsCI(buf,"visibleservergroundeffect")||containsCI(buf,"ground_effects")||containsCI(buf,"volatile"))
            m.flags|=MetaGroundEffectPath;
        if(containsCI(buf,"strongbox")||containsCI(buf,"strong_box"))m.flags|=MetaStrongbox;
        if(supplyContainer(buf))m.flags|=MetaSupplyContainer;
        if(containsCI(buf,"portal")||containsCI(buf,"waypoint")||
           isCheckpointPath(buf)||containsCI(buf,"areatransition")||
           containsCI(buf,"stash")||containsCI(buf,"mapdevice")||
           containsCI(buf,"well")||containsCI(buf,"craftingbench")||
           containsCI(buf,"salvage")||containsCI(buf,"reforging")||
           containsCI(buf,"door")||containsCI(buf,"gate")||
           containsCI(buf,"lever")||containsCI(buf,"switch"))
            m.flags|=MetaExcludedBase;
        if(isHardBreakablePath(buf))m.flags|=MetaHardBreakable;
        if(isSoftContainerPath(buf))m.flags|=MetaSoftContainer;
        if(isLeagueSupplyPath(buf))m.flags|=MetaLeagueSupply;
        if(isKnownNormalChestPath(buf))m.flags|=MetaKnownNormalChest;
        if(isExcludedMinimapFallbackPath(buf))m.flags|=MetaExcludedMinimapFallback;
        if(isEssencePath(buf))m.flags|=MetaEssence;
        if(isDeliriumMirrorPath(buf))m.flags|=MetaDeliriumMirror;
        if(isBreachWalkPath(buf))m.flags|=MetaBreachWalk;
        if(isAbyssWalkPath(buf))m.flags|=MetaAbyssWalk;
        if(isAbyssChestPath(buf))m.flags|=MetaAbyssChest;
        if(isRitualPath(buf))m.flags|=MetaRitual;
        if(isIncursionPath(buf))m.flags|=MetaIncursion;
        if(isSpecialInteractPath(buf))m.flags|=MetaSpecialInteract;
    }

    static void populateIconMeta(EntityMeta& m,const char* iconBuf){
        m.flags|=MetaIconChecked;
        if(!iconBuf||!iconBuf[0])return;
        m.flags|=MetaHasIconPath;
        const char* itail=iconBuf;
        size_t ilen=strlen(iconBuf);
        if(ilen>22)itail=iconBuf+(ilen-22);
        copyText(m.iconTail,sizeof(m.iconTail),itail);

        if(isPortalPath(iconBuf)||containsCI(iconBuf,"transition")||containsCI(iconBuf,"entrance")||containsCI(iconBuf,"exit"))m.flags|=MetaPortal;
        if(isCheckpointPath(iconBuf))m.flags|=MetaCheckpoint;
        if(supplyContainer(iconBuf))m.flags|=MetaSupplyContainer;
        if(isBreachWalkPath(iconBuf))m.flags|=MetaBreachWalk;
        if(isDeliriumMirrorPath(iconBuf))m.flags|=MetaDeliriumMirror;
        if(isAbyssWalkPath(iconBuf))m.flags|=MetaAbyssWalk;
        if(isRitualPath(iconBuf))m.flags|=MetaRitual;
        if(isEssencePath(iconBuf)&&!containsCI(iconBuf,"reward"))m.flags|=MetaEssence;
        if(isLeagueSupplyPath(iconBuf))m.flags|=MetaLeagueSupply;
        if(isExcludedMinimapIcon(iconBuf))m.flags|=MetaExcludedMinimapIcon;
        if(isCheckpointPath(iconBuf)||containsCI(iconBuf,"waypoint")||
           containsCI(iconBuf,"portal")||containsCI(iconBuf,"transition")||
           containsCI(iconBuf,"door")||containsCI(iconBuf,"gate")||
           containsCI(iconBuf,"npc")||containsCI(iconBuf,"vendor")||
           containsCI(iconBuf,"stash")||
           (isHardBreakablePath(iconBuf)&&!containsCI(iconBuf,"strongbox")))
            m.flags|=MetaExcludedIconHard;
    }

    static int visitEntity(const EntityInfoAbi* e,const ComponentAddressesAbi* c,void* u){
        if(!e||!e->is_valid)return 1;
        auto& b=*(Logic*)u;
        if(!(e->grid_x>=0&&e->grid_y>=0&&e->grid_x<b.grid.w&&e->grid_y<b.grid.h))return 1;
        Cell p{int(e->grid_x),int(e->grid_y)};

        if(b.breachId&&e->id==b.breachId)b.starterVisible=true;
        if(b.deliriumId&&e->id==b.deliriumId)b.deliriumVisible=true;
        if(e->entity_type!=PSDK_ENTITY_TYPE_MONSTER){
            int d=dist(b.player,p);
            // 1. Delirium bomb hazard detection
            if(b.avoidGroundEffects&&e->entity_type==PSDK_ENTITY_TYPE_DELIRIUM_BOMB&&d<=60*60){
                b.addHazard(p,16.f,e->world_x,e->world_y,e->world_z,"DeliriumBomb");
                return 1;
            }
            // 2. Ground loot tracking for Pick My Loot (Priority 2 yield)
            if(e->entity_type==PSDK_ENTITY_TYPE_ITEM){
                if(b.lootYieldEnabled&&e->id&&c&&c->targetable&&(d<=b.lootRange*b.lootRange||
                   ((b.foughtBoss&&dist(p,b.lastBossPos)<=24*24)||(b.bossDropDeadline&&dist(p,b.dropOrigin)<=24*24)))&&b.nCurLoot<kMaxLoot){
                    b.curLoot[b.nCurLoot++]={e->id,d,c->targetable};
                }
                return 1;
            }
            if(e->entity_type==PSDK_ENTITY_TYPE_PLAYER)return 1;

            // 2b. Expedition Markers & Remnants for optimal explosive-chain planning (cached path classification).
            if(e->entity_type==PSDK_ENTITY_TYPE_EXPEDITION_MARKER||
               e->entity_type==PSDK_ENTITY_TYPE_EXPEDITION_REMNANT){
                if(b.mechExpedition&&!b.expDetonated&&d<=170*170&&b.nExpNodes<kMaxExpNodes){
                    bool isRem=(e->entity_type==PSDK_ENTITY_TYPE_EXPEDITION_REMNANT);
                    EntityMeta* cm=b.getOrCreateMeta(e->id,e->address,e->path_addr,0,0);
                    int wt=isRem?2:1;
                    if(cm&&(cm->flags&MetaExpChecked)){
                        ++b.metaCacheHits;
                        wt=(int)cm->expWeight;
                    }else{
                        if(e->path_addr){
                            ++b.metaCacheMisses;
                            char ebuf[256]={};
                            if(b.readStr(e->path_addr,ebuf,sizeof(ebuf))){
                                if(isRem&&glob("*immune*",ebuf))wt=0; // avoid immunity remnants
                                else if(!isRem&&(glob("*runic*",ebuf)||glob("*chest*",ebuf)||glob("*big*",ebuf)||glob("*skull*",ebuf)))wt=3;
                            }
                        }
                        if(cm){cm->flags|=MetaExpChecked;cm->expWeight=(uint8_t)wt;}
                    }
                    if(wt>0)b.expNodes[b.nExpNodes++]={p,wt,isRem};
                }
                return 1;
            }

            bool isChestOrShrine=(e->entity_type==PSDK_ENTITY_TYPE_SHRINE||
                                  e->entity_type==PSDK_ENTITY_TYPE_CHEST||
                                  (c&&(c->chest||c->shrine)));
            bool hasIcon=(c&&c->minimap_icon!=0);
            bool blockedType=(e->entity_type==PSDK_ENTITY_TYPE_NPC||
                              e->entity_type==PSDK_ENTITY_TYPE_AREA_TRANSITION||
                              e->entity_type==PSDK_ENTITY_TYPE_DELIRIUM_SPAWNER||
                              (c&&(c->npc||c->area_transition||c->triggerable_blockage)));
            bool wantHazard=b.avoidGroundEffects&&b.nHazard<kMaxHazards&&!e->is_sleeping&&
                            !isChestOrShrine&&!blockedType&&d<=55*55;
            bool isInteractType=(isChestOrShrine||
                                 e->entity_type==PSDK_ENTITY_TYPE_AZMERI_WISP||
                                 e->entity_type==PSDK_ENTITY_TYPE_OTHER_IMPORTANT||
                                 e->entity_type==PSDK_ENTITY_TYPE_UNIDENTIFIED||
                                 e->entity_type==PSDK_ENTITY_TYPE_RENDERABLE);

            uintptr_t iconAddr=hasIcon?c->minimap_icon:0;
            uintptr_t modsAddr=(c&&c->mods)?c->mods:0;
            bool mightNeedMods=(e->rarity==0&&modsAddr&&b.h->components.read_mods&&
                                (isChestOrShrine||hasIcon||e->entity_type==PSDK_ENTITY_TYPE_OTHER_IMPORTANT));
            bool transition=e->entity_type==PSDK_ENTITY_TYPE_AREA_TRANSITION||(c&&c->area_transition);
            bool needsClickGuardScan=transition||(d<=100*100&&e->path_addr)||(e->entity_type==PSDK_ENTITY_TYPE_OTHER_IMPORTANT)||
                                    (c&&(c->targetable||c->minimap_icon));
            bool wantProbe=(d<=55*55&&c&&(c->targetable||c->minimap_icon||c->chest)&&!blockedType);
            bool wantExpDet=(b.mechExpedition&&!b.expDetonated&&d<=150*150&&c&&c->targetable);

            EntityMeta tmpMeta{};
            EntityMeta* cm=(e->id&&(mightNeedMods||needsClickGuardScan||wantHazard||wantProbe||wantExpDet||
                                    (isInteractType&&!blockedType&&d<=150*150)))
                               ?b.getOrCreateMeta(e->id,e->address,e->path_addr,iconAddr,modsAddr)
                               :nullptr;
            EntityMeta& meta=cm?*cm:tmpMeta;

            int effRarity=e->rarity;
            if(mightNeedMods){
                if(meta.flags&MetaModsChecked){
                    ++b.metaCacheHits;
                    if((int)meta.modsRarity>effRarity)effRarity=(int)meta.modsRarity;
                }else{
                    ++b.metaCacheMisses;
                    ModsAbi md{};
                    uint8_t mr=0;
                    if(b.h->components.read_mods(modsAddr,&md)&&md.valid&&md.rarity>0)mr=(uint8_t)md.rarity;
                    meta.modsRarity=mr;
                    meta.flags|=MetaModsChecked;
                    if((int)mr>effRarity)effRarity=(int)mr;
                }
            }
            bool isValuableSubtype=(e->entity_subtype>=PSDK_ENTITY_SUBTYPE_CHEST_MAGIC&&
                                    e->entity_subtype<=PSDK_ENTITY_SUBTYPE_OMEN_CHEST);
            bool isValuable=(effRarity>=1)||isValuableSubtype;

            // Never drop Chests/Shrines/MinimapIcon/Rare/Blue league props on is_sleeping or USELESS!
            bool allowSleep=isChestOrShrine||hasIcon||isValuable||!e->is_sleeping;
            bool allowState=(e->entity_state!=PSDK_ENTITY_STATE_USELESS)||isChestOrShrine||hasIcon||isValuable;
            bool anyMechanicOn=(b.mechEssence||b.mechExpedition||b.mechBreach||b.mechRitual||
                                b.mechDelirium||b.mechAbyss||b.mechIncursion);
            bool inRange=d<=sq(b.interactRange);
            bool scanContent=inRange||(b.interactScreenRare&&d<=150*150);
            // Proximity triggers can lack a Targetable and a minimap icon.
            bool scanTrigger=scanContent&&isInteractType&&!blockedType&&!isChestOrShrine&&
                             (b.mechBreach||b.mechAbyss||b.mechDelirium);
            bool wantInteract=(b.interactEnabled||anyMechanicOn)&&!blockedType&&isInteractType&&allowSleep&&allowState&&
                              c&&(c->targetable||c->chest||c->shrine||hasIcon)&&
                              e->id&&scanContent&&
                              !b.isInteractIgnored(e->id,b.scanNow);

            if(e->path_addr&&(needsClickGuardScan||wantHazard||wantInteract||wantProbe||wantExpDet||scanTrigger)){
                if(meta.flags&MetaPathChecked){
                    ++b.metaCacheHits;
                }else{
                    ++b.metaCacheMisses;
                    char buf[512]={};
                    if(b.readStr(e->path_addr,buf,512))populatePathMeta(meta,buf);
                    // Retry transient read failures on the next scan.
                }
            }

            if(hasIcon&&b.h->components.read_minimap_icon&&(needsClickGuardScan||wantInteract||wantProbe)){
                if(meta.flags&MetaIconChecked){
                    ++b.metaCacheHits;
                }else{
                    ++b.metaCacheMisses;
                    char iconBuf[128]={};
                    MinimapIconAbi mi{};
                    if(b.h->components.read_minimap_icon(iconAddr,&mi)&&mi.valid&&mi.dat_row_addr&&
                       b.readStr(mi.dat_row_addr,iconBuf,sizeof(iconBuf))){
                        populateIconMeta(meta,iconBuf);
                    }
                }
            }

            uint32_t mf=meta.flags;
            const bool hasPath=(mf&MetaHasPath)!=0;
            const bool hasIconPath=(mf&MetaHasIconPath)!=0;

            // Record up to 6 closest targetable/icon/chest non-monster objects sorted by distance.
            if(wantProbe){
                int dc=(int)sqrtf((float)high(0,d));
                if(b.nProbes<kMaxProbes||dc<b.probes[kMaxProbes-1].distCells){
                    NearbyProbe np{e->id,e->entity_type,e->entity_subtype,e->entity_state,effRarity,dc,
                                   c->chest!=0,hasIcon,c->targetable!=0,{},{}};
                    if(e->is_chest_opened)np.decision="Already open";
                    else if(b.isInteractIgnored(e->id,b.scanNow))np.decision="Retry cooldown";
                    else if((c->chest||isValuableSubtype||(mf&MetaSupplyContainer))&&
                            (!b.interactEnabled||!b.interactChests))np.decision="Chest interaction disabled";
                    copyText(np.pathTail,sizeof(np.pathTail),meta.pathTail);
                    copyText(np.iconTail,sizeof(np.iconTail),meta.iconTail);
                    int ins=low(b.nProbes,kMaxProbes-1);
                    while(ins>0&&b.probes[ins-1].distCells>dc){
                        b.probes[ins]=b.probes[ins-1];
                        --ins;
                    }
                    b.probes[ins]=np;
                    if(b.nProbes<kMaxProbes)++b.nProbes;
                }
            }

            // A transition can be identified only by its terrain asset, even
            // when the entity path and minimap row are generic or unreadable.
            bool protectedObject=transition||(mf&(MetaCheckpoint|MetaPortal));
            if(!protectedObject&&e->tgt_path_addr&&(wantInteract||wantExpDet||scanTrigger||d<=45*45)){
                if(meta.terrainPathAddr!=e->tgt_path_addr){
                    char tgt[512]={};
                    if(b.readStr(e->tgt_path_addr,tgt,sizeof(tgt))){
                        meta.terrainPathAddr=e->tgt_path_addr;
                        meta.travelTerrain=isPortalPath(tgt)||isCheckpointPath(tgt);
                        meta.containerTerrain=supplyContainer(tgt);
                    }
                }
                protectedObject=meta.terrainPathAddr==e->tgt_path_addr&&meta.travelTerrain;
                if(meta.terrainPathAddr==e->tgt_path_addr&&meta.containerTerrain)mf|=MetaSupplyContainer;
            }
            if(protectedObject){
                // Missing travel projections always disable nearby chest exceptions.
                int oldMarks=b.guards.count;
                if(d<=32*32)b.guards.suppressInteractions(b.scanNow);
                if(d<=185*185&&b.nTravelObjects<(int)(sizeof(b.travelObjects)/sizeof(Cell)))
                    b.travelObjects[b.nTravelObjects++]=p;
                if(b.guards.count<(int)(sizeof(b.guards.marks)/sizeof(b.guards.marks[0]))){
                    float x=0,y=0;
                    if((b.worldToScreenFast(e->world_x,e->world_y,e->world_z,x,y)||b.projectCell(p,x,y))&&
                       b.onScreenPoint(x,y))
                        b.guards.marks[b.guards.count++]={x,y};
                }
                if(d<=55*55&&oldMarks==b.guards.count)b.guards.unmapped=true;
                return 1;
            }

            if(hasPath){
                if(b.mechExpedition&&meta.placedExplosive&&e->id){
                    if(b.chargeCount<16)b.charges[b.chargeCount++]=e->id;
                    if(b.expPending==1&&dist(p,b.expTargetCell)<=8*8){
                        bool seen=false;
                        for(int j=0;j<b.previousCount;j++)if(e->id==b.previousCharges[j])seen=true;
                        if(!seen)b.newCharge=true;
                    }
                    return 1;
                }
                // Detect Expedition Detonator (start anchor for optimal explosive placement)
                if(wantExpDet&&(mf&MetaExpDetonator)){
                    TargetableAbi dtg{};
                    if(!b.h->components.read_targetable(c->targetable,&dtg)||!dtg.valid)return 1;
                    if(b.expPending==2&&e->id==b.expDetonatorId&&!dtg.is_targetable)b.detonatorInactive=true;
                    if(dtg.is_targetable&&!dtg.hidden_from_player&&(!b.expPending||e->id==b.expDetonatorId)){
                        b.hasExpDetonator=true;
                        b.expDetonatorId=e->id;
                        b.expDetonatorPos=p;
                        float dsx=0,dsy=0;
                        b.expDetonatorHasScreen=b.worldToScreenFast(e->world_x,e->world_y,e->world_z,dsx,dsy)&&b.safePoint(dsx,dsy);
                        b.expDetonatorX=dsx;b.expDetonatorY=dsy;
                    }
                    return 1;
                }
                if(wantHazard&&(mf&MetaGroundEffectPath)){
                    float scale=(b.cachedScale>=1.f&&b.cachedScale<50.f)?b.cachedScale:10.87f;
                    if(!(meta.flags&MetaGroundChecked)){
                        meta.flags|=MetaGroundChecked;
                        meta.hazardSkip=0;
                        meta.hazardWorldRadius=0.f;
                        meta.hazardType[0]=0;
                        if(b.sdkHasGroundEffect&&e->address){
                            GroundEffectAbi ge{};
                            if(b.h->read_ground_effect(e->address,&ge)&&ge.valid){
                                b.readWStrNarrow(ge.type_id_addr,meta.hazardType,sizeof(meta.hazardType));
                                if(isFriendlyGroundEffect(meta.hazardType))meta.hazardSkip=1;
                                meta.hazardWorldRadius=ge.radius;
                            }
                        }
                    }
                    if(!meta.hazardSkip){
                        float rGrid=(meta.hazardWorldRadius>10.f)?clampf(meta.hazardWorldRadius/scale,8.f,38.f):14.f;
                        b.addHazard(p,rGrid,e->world_x,e->world_y,e->world_z,
                                    meta.hazardType[0]?meta.hazardType:"GroundEffect");
                    }
                    return 1;
                }
            }

            // 3. Nearby & memory-known world interactables & Endgame Mechanics (NO Vases/Pots/Urns/Breakables!).
            // Walk-over encounters do not need a click target. Keep travel and
            // chest exclusions even if the path contains a mechanic name.
            if(scanTrigger&&e->id&&!isValuableSubtype&&
               !(mf&(MetaExcludedBase|MetaExcludedIconHard|MetaHardBreakable|MetaAbyssChest))){
                int trigger=b.mechBreach&&(mf&MetaBreachWalk)?InteractBreach:
                            b.mechDelirium&&(mf&MetaDeliriumMirror)?InteractDelirium:
                            b.mechAbyss&&(mf&MetaAbyssWalk)?InteractWalkOver:InteractNone;
                if(trigger!=InteractNone&&!b.isInteractIgnored(e->id,b.scanNow)){
                    ComponentAddressesAbi empty{};
                    b.tryAddInteract(e,c?c:&empty,p,d,inRange,trigger,true);
                    return 1;
                }
            }
            if(wantInteract){
                if(hasPath&&((mf&MetaExcludedBase)||
                             ((mf&MetaHardBreakable)&&!(mf&MetaStrongbox))||
                             ((mf&MetaSoftContainer)&&!isValuable&&!(mf&(MetaLeagueSupply|MetaSupplyContainer)))))return 1;
                if(hasIconPath&&(mf&MetaExcludedIconHard))return 1;
                int kind=InteractNone;
                bool highVal=false;

                // --- Endgame Mechanics first ---
                if(b.mechEssence&&(mf&MetaEssence)&&!isChestOrShrine&&!isValuableSubtype&&c->targetable){
                    kind=InteractEssence;highVal=true;
                }else if(b.mechAbyss&&(mf&MetaAbyssChest)){
                    if(!e->is_chest_opened){kind=InteractChest;highVal=true;}
                }else if(b.mechRitual&&(mf&MetaRitual)&&c->targetable){
                    kind=InteractMechanic;highVal=true;
                }else if(b.mechIncursion&&(mf&MetaIncursion)&&c->targetable){
                    kind=InteractMechanic;highVal=true;
                }else if(b.interactEnabled){
                    // --- Standard World Interactables (Shrines, Supplies, Chests, Strongboxes, Breach Hands, Effigies) ---
                    bool supplyPath=(mf&(MetaLeagueSupply|MetaSupplyContainer|MetaStrongbox))!=0;
                    bool iconSupply=hasIconPath&&c->targetable&&
                        !(mf&MetaExcludedMinimapIcon)&&
                        (!hasPath||(!(mf&MetaExcludedMinimapFallback)&&!(mf&MetaHardBreakable)));
                    bool breachChest=(b.mechBreach&&e->entity_subtype==PSDK_ENTITY_SUBTYPE_BREACH_CHEST);
                    bool highValueChest=isValuable||supplyPath||iconSupply||breachChest;

                    if(e->entity_type==PSDK_ENTITY_TYPE_SHRINE||c->shrine){
                        if(b.interactShrines){kind=InteractShrine;highVal=true;}
                    }else if(e->entity_type==PSDK_ENTITY_TYPE_CHEST||c->chest){
                        if(e->is_chest_opened)return 1;
                        if(highValueChest){
                            if(b.interactChests||breachChest){kind=InteractChest;highVal=true;}
                        }else if(mf&MetaSpecialInteract){
                            if(b.interactSpecial)kind=InteractSpecial;
                        }else if(b.interactChests&&(mf&MetaKnownNormalChest)){
                            kind=InteractChest;
                        }
                    }else if(e->entity_type==PSDK_ENTITY_TYPE_AZMERI_WISP){
                        if(b.interactSpecial)kind=InteractSpecial;
                    }else if(c->targetable){
                        // Rarity and a minimap marker alone do not identify a container.
                        if(e->is_chest_opened)return 1;
                        if(isValuableSubtype||((mf&MetaSupplyContainer)&&!(mf&MetaExcludedMinimapFallback))||
                           (hasPath&&!(mf&MetaExcludedMinimapFallback)&&(mf&MetaKnownNormalChest))){
                            if(b.interactChests){kind=InteractChest;highVal=true;}
                        }else if(hasPath&&!(mf&MetaExcludedMinimapFallback)&&(mf&MetaSpecialInteract)){
                            if(b.interactSpecial)kind=InteractSpecial;
                        }
                    }
                }

                if(kind!=InteractNone){
                    b.tryAddInteract(e,c,p,d,inRange,kind,highVal,effRarity);
                }
            }
            return 1;
        }

        if(e->id&&e->hp_max>1&&e->hp_current==0&&e->entity_state!=PSDK_ENTITY_STATE_PINNACLE_BOSS_HIDDEN){
            if(e->id==b.engagedBossId){b.engagedBossId=0;b.bossHoldUntil=0;}
            if(e->id==b.foughtBoss){
                b.foughtBoss=0;
                b.dropOrigin=p;b.lastDropCount=0;
                b.bossDropDeadline=b.scanNow+10000;
                b.bossPickupDeadline=b.lastBossLootAt=0;
            }
        }

        // Monster filtering: ONLY attack real hostile enemies with a valid live health bar,
        // highlightable/targetable state, and no untargetable / cannot_be_damaged / hidden buffs.
        if(!c||!c->positioned||!c->targetable||c->npc||e->is_sleeping||!e->id||e->hp_current<=0||
           (e->hp_max>0&&e->hp_max<=1)||
           (b.h->components.read_life&&!c->life)||
           e->entity_state==PSDK_ENTITY_STATE_MONSTER_FRIENDLY||
           e->entity_state==PSDK_ENTITY_STATE_USELESS||
           e->entity_state==PSDK_ENTITY_STATE_PINNACLE_BOSS_HIDDEN||
           b.isEnemyIgnored(e->id,b.scanNow))return 1;

        int d=dist(b.player,p);
        int hpPool=e->hp_current+high(0,e->es_current);
        bool isBoss=(e->entity_subtype==PSDK_ENTITY_SUBTYPE_PINNACLE_BOSS||
                     e->entity_subtype==PSDK_ENTITY_SUBTYPE_POI_MONSTER||e->id==b.engagedBossId);
        // Rarity alone also includes ordinary uniques and encounter minibosses.
        if(!isBoss&&e->rarity>=3){
            for(int i=0;i<b.candCount;i++){
                const auto& room=b.cands[i];
                if(room.contains(p)||dist(room.p,p)<=38*38){isBoss=true;break;}
            }
        }
        EntityMeta* mm=nullptr;
        bool inCombatR=(d<=b.radius*b.radius);
        int verifyR=high(b.radius,150);
        int essR=b.interactScreenRare?150:b.interactRange;
        bool couldBeEssence=(b.mechEssence&&e->rarity>=1&&d<=essR*essR);

        // Cached non-combat monster path rejection (spearwall / arenawall / targetdummy):
        // checked once per monster lifetime instead of re-reading path strings every tick!
        if(d<=verifyR*verifyR&&e->path_addr){
            mm=b.getOrCreateMeta(e->id,e->address,e->path_addr,0,0);
            if(mm&&(mm->flags&MetaMonsterPathChecked)){
                ++b.metaCacheHits;
                if(mm->flags&MetaNonCombatMonster)return 1;
            }else if(inCombatR||isBoss||e->rarity>=3||d<=95*95||b.breachId){
                ++b.metaCacheMisses;
                char pbuf[256]={};
                bool read=b.readStr(e->path_addr,pbuf,sizeof(pbuf));
                bool nonCombat=read&&isNonCombatMonsterPath(pbuf);
                if(mm&&read){
                    mm->mapBoss=containsCI(pbuf,"mapboss")||containsCI(pbuf,"map_boss")||containsCI(pbuf,"pinnacleboss");
                    mm->breachMob=containsCI(pbuf,"breach");
                    mm->flags|=MetaMonsterPathChecked;
                    if(nonCombat)mm->flags|=MetaNonCombatMonster;
                }
                if(nonCombat)return 1;
            }
        }

        if(mm&&mm->mapBoss&&e->rarity>=3)isBoss=true;
        bool hasCombatLos=inCombatR&&b.grid.clearSpellLine(b.player,p);

        // Component-level verification BEFORE adding to Boss/Pack/Combat lists, while skipping
        // expensive buff enumeration & redundant Life reads for distant/behind-wall Normal/Magic mobs!
        if(d<=verifyR*verifyR){
            PositionedAbi pos{};
            if(!b.h->components.read_positioned(c->positioned,&pos)||!pos.valid||pos.is_friendly)return 1;
            TargetableAbi tg{};
            if(!b.h->components.read_targetable(c->targetable,&tg)||!tg.valid||
               tg.hidden_from_player)return 1;
            if(!tg.is_targetable&&(!couldBeEssence||!tg.is_highlightable))return 1;

            // Enumerate buffs only for shootable combat targets, bosses, or potential Essence rares.
            bool buffBlocked=false,buffEssence=false;
            if(c->buffs&&(hasCombatLos||isBoss||couldBeEssence)){
                // Never cache live combat or boss eligibility. Throttle distant Essence probes.
                if(mm&&!hasCombatLos&&!isBoss&&mm->buffSource==c->buffs&&b.scanNow-mm->buffReadAt<150){
                    buffBlocked=mm->blockedBuff;buffEssence=mm->essenceBuff;
                }else{
                    b.inspectEnemyBuffs(c->buffs,buffBlocked,buffEssence);
                    if(mm){
                        mm->buffSource=c->buffs;mm->buffReadAt=b.scanNow;
                        mm->blockedBuff=buffBlocked;mm->essenceBuff=buffEssence;
                    }
                }
            }

            // Imprisoned Essence monster: route to Auto-Interact (InteractEssence) to click & release it!
            if(buffEssence&&b.mechEssence&&!b.isInteractIgnored(e->id,b.scanNow)){
                bool inRange=(d<=b.interactRange*b.interactRange);
                if(inRange||(b.interactScreenRare&&d<=150*150)){
                    b.tryAddInteract(e,c,p,d,inRange,InteractEssence,true,e->rarity);
                }
                return 1;
            }

            if(!tg.is_targetable||!tg.is_highlightable||buffBlocked)return 1;

            if(c->life&&b.h->components.read_life&&(hasCombatLos||isBoss||e->hp_max<=0)){
                LifeAbi lf{};
                if(!b.h->components.read_life(c->life,&lf)||!lf.valid||
                   !lf.health.valid||lf.health.total<=1||lf.health.current<=0)return 1;
                hpPool=lf.health.current+high(0,lf.energy_shield.current);
            }
        }

        if(c->actor&&d<=sq(kWatchRange)&&b.dodgeEnabled&&b.dodgeOnThreat&&
           b.navMode!=NavCombatOnly&&b.sdkHasActorAction)
            b.watchAttacker(c->actor,p,d,isBoss,e->rarity>=2);

        if(b.breachId&&mm&&mm->breachMob&&dist(p,b.breachCenter)<=75*75&&d<=100*100){
            b.waveSeen=true;
            if(d<b.waveDistance&&!b.grid.chunkAvoided(p)&&b.grid.clearSpellLine(b.player,p)){
                b.waveDistance=d;b.waveTarget=p;
            }
        }

        // Track live Boss / Pinnacle Boss / POI Monster for direct navigation.
        if(isBoss&&(!b.hasLiveBoss||d<dist(b.player,b.liveBossPos))){
            b.liveBossPos=p;b.liveBossId=e->id;
            b.hasLiveBoss=true;
        }

        // Collect non-boss monsters for pack clustering and map-content clearing in Auto and Clear Monsters.
        if((b.navMode==NavClear||b.navMode==NavAuto)&&d>12*12&&!b.grid.chunkAvoided(p)&&
           (b.navMode!=NavAuto||(!isBoss&&b.outsideBossArea(p)))){
            if(!isBoss&&b.nMobNodes<kMaxMobNodes){
                int wt=(e->rarity>=2)?4:((e->rarity==1)?2:1);
                b.mobNodes[b.nMobNodes++]={p,d,wt};
            }
            // Prefer monsters in unvisited chunks over stray mobs far back in already-explored chunks.
            int navD=b.grid.chunkVisited(p)?(d*2):d;
            if(navD<b.nearestMonsterDist){
                b.nearestMonsterDist=navD;
                b.nearestMonsterPos=p;
                b.hasNearestMonster=true;
            }
        }

        // Combat candidate check within cast radius & spell LOS.
        if(!hasCombatLos)return 1;

        // Strict rarity priority when in range: Boss (0) -> Rare/Unique (1) -> Magic (2) -> Normal (3).
        // Within the same rarity tier, focus the closest enemy (with 15% sticky hysteresis).
        int tier=3;
        if(isBoss)tier=0;
        else if(e->rarity>=2)tier=1;
        else if(e->rarity==1)tier=2;

        int dAdj=(e->id==b.stickyId)?(d*85/100):d;
        bool distantBoss=b.navMode==NavAuto&&isBoss&&d>kImmediateCombatRange*kImmediateCombatRange&&
                         !b.inBossEncounter(e->id,p,d);
        // Defend against nearby enemies first, then favor a visible boss over distant adds.
        int score=tier*100000+dAdj;
        if(distantBoss)score=400000+dAdj;
        else if(b.navMode==NavAuto&&!isBoss&&d>kImmediateCombatRange*kImmediateCombatRange)score+=500000;

        if(b.nHit==kMaxHits&&score>=b.hits[kMaxHits-1].score)return 1;

        float sx=0,sy=0;
        if(!b.worldToScreenFast(e->world_x,e->world_y,e->world_z,sx,sy)||!b.safePoint(sx,sy))return 1;

        int i=low(b.nHit,kMaxHits-1);
        while(i>0&&b.hits[i-1].score>score){b.hits[i]=b.hits[i-1];--i;}
        b.hits[i]={e->id,d,score,tier,e->rarity,e->entity_subtype,hpPool,p,sx,sy,
                   e->world_x,e->world_y,e->world_z,c->positioned,c->targetable,c->actor,c->life,c->buffs};
        if(b.nHit<kMaxHits)++b.nHit;
        return 1;
    }

    void tryAddInteract(const EntityInfoAbi* e,const ComponentAddressesAbi* c,Cell p,int d,bool inRange,int kind,bool highVal,int rarity=0){
        float sx=0,sy=0;
        bool projected=worldToScreenFast(e->world_x,e->world_y,e->world_z,sx,sy);
        // Probe 6 distinct points across the model body, floating label, base and sides.
        // Auto-detect whether +Z or -Z projects upward on screen so aim never drops underground.
        if(projected&&(kind==InteractChest||kind==InteractEssence)){
            int attempt=interactAttempts(e->id,scanNow);
            float scale=snap.screen_height>0?(snap.screen_height/1080.f):1.f;
            float upPx=(kind==InteractEssence?56.f:32.f)*scale;
            if(e->model_bounds_z>0.f&&e->model_bounds_z<500.f){
                float tx=0,ty=0;
                if(worldToScreenFast(e->world_x,e->world_y,e->world_z+e->model_bounds_z,tx,ty)){
                    if(ty>sy)worldToScreenFast(e->world_x,e->world_y,e->world_z-e->model_bounds_z,tx,ty);
                    if(sy-ty>=4.f)upPx=clampf(sy-ty,16.f*scale,140.f*scale);
                }
            }
            switch(attempt%6){
                case 0: sy-=upPx*0.45f; break;
                case 1: sy-=upPx*0.80f; break;
                case 2: sy-=(upPx*1.25f>46.f*scale?upPx*1.25f:46.f*scale); break;
                case 3: break;
                case 4: sx+=26.f*scale; sy-=upPx*0.45f; break;
                case 5: sx-=26.f*scale; sy-=upPx*0.45f; break;
            }
        }
        bool hasSafeScreen=projected&&safePoint(sx,sy);

        // Beyond interactRange: accept any memory-known high-value object / mechanic (up to 150c),
        // even when off-screen! Walker routes via A* and waits for direct on-screen projection before clicking.
        if(!inRange&&!highVal)return;

        auto& a=approaches[e->id%32];
        if(!a.id||a.id!=e->id||!same(a.from,player)||!same(a.to,p)){
            a={e->id,player,p,p,false,false};
            a.direct=grid.clearInteractLine(player,p,a.edge);
            if(!a.direct)a.edge=p;
            a.reachable=a.direct||grid.snap(a.edge,20);
        }
        if(!a.reachable){skipContent(e->id,"No accessible approach");return;}
        Cell approach=a.edge;
        bool directLos=a.direct;

        int approachD=dist(player,approach);
        int effD=low(d,approachD);
        int score=effD;
        if(kind==InteractShrine)score=effD*45/100;
        else if(kind==InteractDelirium)score=effD*48/100;
        else if(kind==InteractBreach||kind==InteractWalkOver)score=effD*45/100;          // Tier 6a: Breach / Abyss
        else if(kind==InteractEssence)score=effD*65/100+2000+(e->entity_type==PSDK_ENTITY_TYPE_MONSTER?500:0);      // Tier 6b: Essence
        else if(kind==InteractMechanic)score=effD*85/100+5000;     // Tier 6c: Ritual / Incursion
        else if(highVal)score=effD*58/100;
        else if(kind==InteractSpecial)score=effD*75/100;
        else score=effD*85/100;
        if(!directLos)score=score*13/10;

        if(nInteract<kMaxInteract||score<interacts[kMaxInteract-1].score){
            int i=low(nInteract,kMaxInteract-1);
            while(i>0&&interacts[i-1].score>score){interacts[i]=interacts[i-1];--i;}
            interacts[i]={e->id,d,approachD,score,kind,rarity,p,approach,sx,sy,hasSafeScreen,
                          highVal,directLos,c->chest,c->shrine,c->targetable,c->transitionable};
            if(nInteract<kMaxInteract)++nInteract;
            noteProbe(e->id,"Candidate");
        }
    }

    static bool isNonCombatMonsterPath(const char* path){
        if(!path||!*path)return false;
        return containsCI(path,"spearwall")||
               containsCI(path,"legionwall")||
               containsCI(path,"arenawall")||
               containsCI(path,"targetdummy")||
               containsCI(path,"statue_prop")||
               containsCI(path,"invisiblewall");
    }

    static bool isEssenceBuffName(const char* name){
        if(!name||!*name)return false;
        return containsCI(name,"frozen_in_time")||containsCI(name,"imprisoned")||
               (containsCI(name,"essence")&&(containsCI(name,"frozen")||containsCI(name,"crystal")||
                containsCI(name,"stasis")||containsCI(name,"monolith")||containsCI(name,"trapped")));
    }

    static bool isUntargetableBuffName(const char* name){
        if(!name||!*name)return false;
        return containsCI(name,"cannot_be_damaged")||
               containsCI(name,"hidden_monster")||
               containsCI(name,"monster_hidden")||
               containsCI(name,"untargetable")||
               containsCI(name,"invisible_to_player")||
               containsCI(name,"no_target")||
               containsCI(name,"no_health_bar")||
               containsCI(name,"frozen_in_time")||
               containsCI(name,"invulnerable")||
               containsCI(name,"dormant")||
               containsCI(name,"submerged")||
               containsCI(name,"burrowed")||
               containsCI(name,"petrified");
    }

    struct BuffCheckCtx {
        const Logic* logic;
        bool blocked;
        bool essence;
    };

    static int32_t visitEnemyBuff(const BuffAbi* bf,void* ud){
        auto* ctx=static_cast<BuffCheckCtx*>(ud);
        if(!bf||!bf->name_addr)return 1;
        char name[96]={};
        if(ctx->logic->readStr(bf->name_addr,name,sizeof(name))){
            if(isEssenceBuffName(name)){ctx->essence=true;ctx->blocked=true;}
            else if(isUntargetableBuffName(name))ctx->blocked=true;
            if(ctx->blocked&&ctx->essence)return 0;
        }
        return 1;
    }

    void inspectEnemyBuffs(uintptr_t buffsAddr,bool& blockedOut,bool& essenceOut)const{
        blockedOut=false;essenceOut=false;
        if(!buffsAddr||!h||!h->components.enumerate_buffs)return;
        BuffCheckCtx ctx{this,false,false};
        h->components.enumerate_buffs(buffsAddr,visitEnemyBuff,&ctx);
        blockedOut=ctx.blocked;
        essenceOut=ctx.essence;
    }

    bool isEnemyIgnored(unsigned id,U64 now)const{
        if(!id)return false;
        for(int i=0;i<kMaxIgnoredEnemies;++i){
            if(ignoredEnemies[i].id==id&&now<ignoredEnemies[i].ignoreUntil)return true;
        }
        return false;
    }

    void ignoreEnemy(unsigned id,U64 now,U64 durationMs){
        if(!id)return;
        int slot=0;
        for(int i=0;i<kMaxIgnoredEnemies;++i){
            if(ignoredEnemies[i].id==id){slot=i;break;}
            if(ignoredEnemies[i].id==0||now>=ignoredEnemies[i].ignoreUntil){slot=i;break;}
            if(ignoredEnemies[i].ignoreUntil<ignoredEnemies[slot].ignoreUntil)slot=i;
        }
        ignoredEnemies[slot]={id,now+durationMs};
    }

    // Zero-damage prop watchdog: if Walker actively attacks a Normal/Magic entity for 3.5s
    // and its HP+ES never drops by even 1 point, skip it for 15s (unkillable/untargetable prop).
    void trackAttackProgress(U64 now){
        if(intent!=1||!aimId||aimTier<=1||aimHpPool<=0){
            watchTargetId=0;watchTargetPool=0;watchTargetAt=0;
            return;
        }
        if(watchTargetId!=aimId||aimHpPool<watchTargetPool){
            watchTargetId=aimId;
            watchTargetPool=aimHpPool;
            watchTargetAt=now;
            return;
        }
        if(now-watchTargetAt>=3500){
            ignoreEnemy(aimId,now,15000);
            watchTargetId=0;watchTargetPool=0;watchTargetAt=0;
            stickyId=0;
        }
    }

    bool onScreenPoint(float x,float y)const{
        return x>snap.screen_width*.03f&&x<snap.screen_width*.97f&&
               y>snap.screen_height*.04f&&y<snap.screen_height*.88f;
    }

    bool safePoint(float x,float y)const{
        return x>snap.screen_width*.06f&&x<snap.screen_width*.94f&&
               y>snap.screen_height*.08f&&y<snap.screen_height*.82f;
    }

    void watchAttacker(uintptr_t actor,Cell pos,int d,bool boss,bool rare){
        // Reserve priority for bosses, then elites, even in crowds. Bound SDK reads per scan.
        int rank=boss?(d-sq(kWatchRange)-1):(rare?(d-sq(kWatchRange)/2):d);
        if(nAttackers==kThreatChecks&&rank>=attackers[kThreatChecks-1].rank)return;
        int i=low(nAttackers,kThreatChecks-1);
        while(i>0&&attackers[i-1].rank>rank){attackers[i]=attackers[i-1];--i;}
        attackers[i]={actor,pos,rank,boss,boss||rare};
        if(nAttackers<kThreatChecks)++nAttackers;
    }

    static float segmentDistanceSq(Cell p,Cell a,Cell b){
        float x=b.x-a.x,y=b.y-a.y;
        float dx=p.x-a.x,dy=p.y-a.y;
        float lenSq=x*x+y*y;
        if(lenSq>0.f){
            float t=clampf((dx*x+dy*y)/lenSq,0.f,1.f);
            dx-=x*t;dy-=y*t;
        }
        return dx*dx+dy*dy;
    }

    void scanAttacks(){
        nAttacks=0;
        for(int i=0;i<nAttackers;++i){
            const auto& a=attackers[i];
            ActorActionAbi action{};
            if(!h->read_actor_action(a.actor,&action)||!action.valid||!(action.flags&0x800))continue;
            Cell target{action.dest_x,action.dest_y};
            bool valid=(target.x||target.y)&&grid.inside(target);
            int aimR=a.boss?18:14;
            bool aimed=valid&&dist(player,target)<=sq(aimR);
            bool crossing=false;
            if(valid&&dist(target,a.pos)>=sq(8)){
                float vx=(float)(target.x-a.pos.x),vy=(float)(target.y-a.pos.y);
                float px=(float)(player.x-a.pos.x),py=(float)(player.y-a.pos.y);
                float lenSq=vx*vx+vy*vy;
                if(lenSq>0.f&&(vx*px+vy*py)>0.f){
                    float cross=vx*py-vy*px;
                    float perpSq=(cross*cross)/lenSq;
                    if(perpSq<=sq(6)&&dist(player,a.pos)<=sq(kWatchRange))crossing=true;
                }
            }
            int slamR=a.boss?26:(a.elite?22:12);
            int selfDestR=a.boss?10:8;
            bool slam=dist(player,a.pos)<=sq(slamR)&&(!valid||dist(target,a.pos)<=sq(selfDestR));
            if(!(aimed||crossing||slam)||!grid.clearSpellLine(player,a.pos))continue;
            bool directional=valid&&dist(target,a.pos)>=sq(8);
            float dangerR=a.boss?26.f:(a.elite?22.f:14.f);
            attacks[nAttacks++]={a.pos,valid?target:a.pos,directional,dangerR,a.elite};
        }
        incomingThreat=nAttacks>0;
    }

    bool chooseEnemy(U64 now){
        closestEnemyDistSq=0x3fffffff;
        closeEnemyCount=0;
        closestEnemyIsBoss=false;
        scanAttacks();
        aimLeadApplied=false;
        aimHpPool=0;
        hasImmediateEnemy=false;
        int immR=low(radius,kImmediateCombatRange);
        int immSq=immR*immR;

        bool picked=false;
        Hit chosen{};

        for(int i=0;i<nHit;i++){
            const Hit& t=hits[i];

            if(t.d<=immSq||(t.tier==0&&(navMode!=NavAuto||inBossEncounter(t.id,t.p,t.d))))hasImmediateEnemy=true;
            if(!picked){
                targetX=t.x;targetY=t.y;
                aimX=t.x;aimY=t.y;aimCell=t.p;aimId=t.id;stickyId=t.id;
                aimRarity=t.rarity;aimTier=t.tier;aimHpPool=t.hpPool;
                chosen=t;
                picked=true;
            }
            if(t.d<closestEnemyDistSq){
                closestEnemyDistSq=t.d;
                closestEnemyIsBoss=(t.tier<=1);
            }
            if(t.d<=16*16)++closeEnemyCount;
        }
        if(!picked){
            stickyId=0;aimRarity=0;aimTier=3;aimHpPool=0;
            prevAimId=0;aimVelX=aimVelY=0;prevAimAt=0;
            return false;
        }

        // Smart target velocity lead for Entangle / ground AoE spells:
        // tracks EMA world velocity and leads ~0.22s ahead (clamped to 6 grid cells) when moving.
        if(entangleLead){
            if(prevAimId==chosen.id&&prevAimAt>0&&now>prevAimAt){
                float dt=(float)(now-prevAimAt)*0.001f;
                if(dt>=0.015f&&dt<=0.35f){
                    float vx=(chosen.wx-prevAimWx)/dt;
                    float vy=(chosen.wy-prevAimWy)/dt;
                    aimVelX=aimVelX*0.50f+vx*0.50f;
                    aimVelY=aimVelY*0.50f+vy*0.50f;
                    float scale=(cachedScale>=1.f&&cachedScale<50.f)?cachedScale:10.87f;
                    float ldx=aimVelX*0.22f,ldy=aimVelY*0.22f;
                    float len=sqrtf(ldx*ldx+ldy*ldy);
                    float maxLead=6.0f*scale;
                    if(len>maxLead){ldx*=maxLead/len;ldy*=maxLead/len;len=maxLead;}
                    if(len>=0.8f*scale){
                        float lx=0,ly=0;
                        if(worldToScreenFast(chosen.wx+ldx,chosen.wy+ldy,chosen.wz,lx,ly)&&safePoint(lx,ly)){
                            aimX=lx;aimY=ly;aimLeadApplied=true;
                        }
                    }
                }
            }else if(prevAimId!=chosen.id){
                aimVelX=aimVelY=0;
            }
            prevAimId=chosen.id;
            prevAimWx=chosen.wx;prevAimWy=chosen.wy;
            prevAimAt=now;
        }else{
            prevAimId=0;aimVelX=aimVelY=0;prevAimAt=0;
        }
        return true;
    }

    void updateLootPriority(U64 now,bool canWait){
        nearbyLootCount=0;freshBossLoot=false;
        if(!lootYieldEnabled){
            lootWaitActive=false;
            lootWaitUntil=0;
            nPrevLoot=nPendingLoot=0;
            return;
        }

        unsigned visIds[kMaxLoot]={};
        int nVis=0;
        for(int i=0;i<nCurLoot;++i){
            const auto& lc=curLoot[i];
            TargetableAbi tg{};
            if(!h->components.read_targetable(lc.targetable,&tg)||!tg.valid||!tg.is_targetable||tg.hidden_from_player)continue;
            visIds[nVis++]=lc.id;
        }
        nearbyLootCount=nVis;
        // Loot left over from earlier packs must not end the death-animation wait.
        if(bossDropDeadline){
            int count=0;
            bool progress=false;
            for(int i=0;i<nVis;i++){
                bool old=false;
                for(int j=0;j<beforeDeathCount;j++)if(visIds[i]==beforeDeath[j]){old=true;break;}
                if(old)continue;
                if(count>=lastDropCount||lastDropIds[count]!=visIds[i])progress=true;
                lastDropIds[count++]=visIds[i];
            }
            freshBossLoot=count>0;
            if(freshBossLoot&&(progress||count!=lastDropCount)&&now<bossDropDeadline+20000)
                bossPickupDeadline=now+8000;
            lastDropCount=count;
        }else{
            beforeDeathCount=nVis;
            for(int i=0;i<nVis;i++)beforeDeath[i]=visIds[i];
        }
        // Don't spend the pickup window while toggled off, fighting a pack,
        // or while the host is driving. Start it when Walker could actually yield.
        if(!canWait){
            lootWaitActive=false;
            lootWaitUntil=0;
            nPendingLoot=nPrevLoot=0;
            return;
        }

        // Detect when a previously visible item disappears (Pick My Loot picked it up!) -> extend yield window.
        bool pickedSomething=false;
        for(int i=0;i<nPrevLoot;++i){
            unsigned oldId=prevLootIds[i];
            bool stillHere=false;
            for(int j=0;j<nVis;++j){
                if(visIds[j]==oldId){stillHere=true;break;}
            }
            if(!stillHere){
                pickedSomething=true;
                ++lootPickedCount;
            }
        }
        if(pickedSomething&&nVis>0){
            extendLootWindow(now);
        }

        // Detect fresh filter-visible ground items not yet marked seen -> start/extend yield window.
        bool sawNew=false;
        for(int i=0;i<nVis;++i){
            unsigned id=visIds[i];
            if(isLootSeen(id))continue;
            bool inPending=false;
            for(int j=0;j<nPendingLoot;++j){
                if(pendingLootIds[j]==id){inPending=true;break;}
            }
            if(!inPending&&nPendingLoot<kMaxLoot){
                pendingLootIds[nPendingLoot++]=id;
                sawNew=true;
            }
        }
        if(sawNew){
            extendLootWindow(now);
        }

        // Clear wait immediately once the ground is empty, or mark untouched items seen on timeout
        // so Pick My Loot being OFF or ignoring low-value items NEVER stalls Walker!
        if(nVis==0){
            nPendingLoot=0;
            lootWaitUntil=0;
        }else if(lootWaitUntil>0&&now>=lootWaitUntil){
            for(int i=0;i<nPendingLoot;++i)markLootSeen(pendingLootIds[i]);
            nPendingLoot=0;
            lootWaitUntil=0;
        }

        nPrevLoot=nVis;
        for(int i=0;i<nVis;++i)prevLootIds[i]=visIds[i];
        lootWaitActive=(nVis>0&&lootWaitUntil>0&&now<lootWaitUntil);
    }

    // A death event precedes the drop animation. Keep a quiet period between
    // pickup batches, but never wait forever for a filtered or ignored item.
    bool waitingForBossLoot(U64 now){
        if(!bossDropDeadline)return false;
        if(lootYieldEnabled){
            if(freshBossLoot&&(bossPickupDeadline||now<bossDropDeadline)){
                if(!bossPickupDeadline)bossPickupDeadline=now+8000;
                lastBossLootAt=now;
            }
            if(!bossPickupDeadline&&now<bossDropDeadline)return true;
            if(bossPickupDeadline&&now<bossPickupDeadline&&now<lastBossLootAt+1500)return true;
        }
        bossDropDeadline=bossPickupDeadline=lastBossLootAt=0;
        return false;
    }

    // Walk into a Breach and stay for the activation animation. Its starter
    // may disappear before the first wave is visible.
    bool beginBreach(U64 now,bool running){
        if(!mechBreach||!tryEnterInteract(now,InteractBreach))return false;
        if(!running||interactDistSq>4*4||interactNeedsRoute||intent!=3)return true;
        breachId=interactId;
        breachCenter=interactCell;
        breachEntered=now;
        breachUntil=now+10000;
        starterMissingAt=0;breachActive=false;
        hasGoal=false;goalKind=GoalNone;route->reset();
        intent=0;status="Standing on Breach";
        return true;
    }

    bool updateBreach(U64 now,Cell& wave){
        if(!breachId)return false;
        if(!mechBreach||navMode==NavCombatOnly||now>=breachUntil||now>=breachEntered+65000||
           dist(player,breachCenter)>100*100){
            if(!breachActive)ignoreInteract(breachId,now,5000);
            breachId=0;breachActive=false;
            return false;
        }
        wave=player;
        if(!breachActive){
            if(starterVisible)starterMissingAt=0;
            else if(!starterMissingAt)starterMissingAt=now;
            if(starterVisible&&dist(player,breachCenter)>4*4&&!waveSeen){
                breachId=0; // Displaced before activation. Re-approach the starter.
                return false;
            }
            if(!waveSeen&&(!starterMissingAt||now-starterMissingAt<400))return true;
            breachActive=true;
            ignoreInteract(breachId,now,120000);
            breachUntil=now+8000;
        }
        if(waveSeen){
            breachUntil=now+8000;
            wave=waveTarget;
        }
        return true;
    }

    bool updateDelirium(U64 now){
        if(!deliriumId)return false;
        if(!mechDelirium||navMode==NavCombatOnly||dist(player,deliriumCenter)>100*100){
            deliriumId=0;
            return false;
        }
        if(deliriumVisible){
            deliriumMissingAt=0;
            if(dist(player,deliriumCenter)>6*6){
                deliriumId=0; // Displaced before activation; re-approach the mirror.
                return false;
            }
        }else{
            if(!deliriumMissingAt)deliriumMissingAt=now;
            if(now-deliriumMissingAt>=300){
                ignoreInteract(deliriumId,now,120000);
                deliriumId=0;
                return false;
            }
        }
        if(now>=deliriumEntered+1200){
            ignoreInteract(deliriumId,now,120000);
            deliriumId=0;
            return false;
        }
        return true;
    }

    static constexpr int kDistantContent=9;
    static bool matchesInteractTier(int kind,int effD,int tierFilter){
        if(tierFilter==0)return true;
        int t2Sq=kTier2Range*kTier2Range;
        if(tierFilter==2){
            // Tier 2: Instant Buffs & Triggers (Shrines & Delirium Mirrors within 35 cells)
            return (kind==InteractShrine||kind==InteractDelirium)&&effD<=t2Sq;
        }
        if(tierFilter==InteractBreach)return kind==InteractBreach;
        if(tierFilter==5){
            // Tier 5: Safe Interactions (Supplies, Chests, Clasped Hands, Troves, Effigies, distant Shrines)
            return kind==InteractChest||kind==InteractSpecial||(kind==InteractShrine&&effD>t2Sq);
        }
        if(tierFilter==6){
            // Tier 6: Wave-Spawning Mechanics (Breach, Abyss, Essence, Ritual, Incursion, distant Delirium)
            return kind==InteractWalkOver||kind==InteractEssence||kind==InteractMechanic||
                   (kind==InteractDelirium&&effD>t2Sq);
        }
        return false;
    }

    bool chooseInteract(U64 now,int tierFilter=0){
        interactId=0;
        interactKind=InteractNone;
        interactDistSq=0;
        hasInteractApproachScreen=false;
        interactHasDirectScreen=false;
        interactHighValue=false;
        guardedChest=targetKnown=targeted=false;
        if(navMode==NavCombatOnly||nInteract<=0)return false;

        for(int i=0;i<nInteract;++i){
            const InteractCand& t=interacts[i];
            int effD=low(t.d,t.approachD);
            // Auto handles local encounters before distant high-value targets.
            // A boss path is never required to qualify an interaction.
            bool distant=navMode==NavAuto&&t.d>sq(interactRange);
            if(tierFilter==kDistantContent){
                if(!distant)continue;
            }else if((distant&&tierFilter!=0)||!matchesInteractTier(t.kind,effD,tierFilter))continue;
            if(isInteractIgnored(t.id,now))continue;
            bool needsRoute=!t.directLos||
                (effD>kInteractClickDist*kInteractClickDist&&!grid.clearLine(player,t.approach));
            bool guarded=guards.suppressed||nearTravelObject(t.p);
            if(guarded&&(t.kind!=InteractChest||!t.chest||!t.targetable||!t.directLos||
                         !t.hasScreen||t.d>8*8||guards.unmapped||!guards.count)){
                skipContent(t.id,"Travel object nearby");continue;
            }
            bool known=false,hovered=false;

            // Never walk into an active Ground Effect hazard to open a chest/mechanic.
            if(avoidGroundEffects&&nHazard>0){
                bool unsafe=false;
                for(int j=0;j<nHazard;++j){
                    float safeR=hazards[j].radius+3.f;
                    if((float)dist(t.approach,hazards[j].p)<=safeR*safeR){unsafe=true;break;}
                }
                if(unsafe){skipContent(t.id,"Ground hazard");continue;}
            }

            // Component-level state verification (skip opened chests, used shrines, hidden props).
            bool chestConfirmed=false,chestLabelVis=false,shrineConfirmed=false;
            if(t.chest&&h->components.read_chest){
                ChestAbi ch{};
                if(h->components.read_chest(t.chest,&ch)&&ch.valid){
                    if(ch.is_opened){skipContent(t.id,"Already open");continue;}
                    chestConfirmed=true;
                    chestLabelVis=(ch.is_label_visible!=0);
                }
            }
            if(t.shrine&&h->components.read_shrine){
                ShrineAbi sh{};
                if(h->components.read_shrine(t.shrine,&sh)&&sh.valid){
                    if(sh.is_used)continue;
                    shrineConfirmed=true;
                }
            }
            if(!isWalkOverKind(t.kind)&&t.targetable&&h->components.read_targetable){
                TargetableAbi tg{};
                if(h->components.read_targetable(t.targetable,&tg)&&tg.valid){
                    if(tg.hidden_from_player){skipContent(t.id,"Hidden");continue;}
                    known=true;hovered=tg.is_targeted_by_player!=0;
                    bool chestReady=chestConfirmed&&(chestLabelVis||tg.is_highlightable||
                                                     (t.rarity>=1&&effD>kInteractClickDist*kInteractClickDist));
                    bool highlighted=tg.is_highlightable&&(t.kind==InteractChest||t.kind==InteractEssence);
                    if(!tg.is_targetable&&!chestReady&&!highlighted){skipContent(t.id,"Not targetable");continue;}
                }else if(t.kind==InteractChest||t.kind==InteractEssence||(!chestConfirmed&&!shrineConfirmed)){
                    skipContent(t.id,"Target data unavailable");continue;
                }
            }
            // A chest without target data cannot pass the final hover check.
            // Let another container through instead of spending retries on it.
            if(t.kind==InteractChest&&!known){skipContent(t.id,"No target data");continue;}
            if(t.kind==InteractSpecial&&!t.chest&&!t.shrine&&t.transitionable&&h->components.read_transitionable){
                TransitionableAbi tr{};
                if(h->components.read_transitionable(t.transitionable,&tr)&&tr.valid&&tr.current_state>0)continue;
            }

            float sx=t.x,sy=t.y;
            if(!t.hasScreen&&!projectCell(t.p,sx,sy)){skipContent(t.id,"Off screen");continue;}
            if(guards.blocks(sx,sy)||(guarded&&(!known||!chestConfirmed))){
                skipContent(t.id,"Travel guard");continue;
            }
            noteProbe(t.id,hovered?"Hover confirmed":"Selected");
            guardedChest=guarded;targetKnown=known;targeted=hovered;

            aimX=sx;aimY=sy;aimId=t.id;
            interactId=t.id;
            interactKind=t.kind;
            interactDistSq=t.kind==InteractBreach?t.d:(t.kind==InteractDelirium?t.approachD:effD);
            interactCell=t.p;
            interactApproach=t.approach;
            interactHasDirectScreen=t.hasScreen;
            interactHighValue=t.highValue;
            interactNeedsRoute=needsRoute;
            hasInteractApproachScreen=projectCell(t.approach,interactApproachX,interactApproachY);
            return true;
        }
        return false;
    }

    bool tryEnterInteract(U64 now,int tierFilter,bool running=false){
        float savedAimX=aimX,savedAimY=aimY;
        unsigned savedAimId=aimId;
        if(!chooseInteract(now,tierFilter))return false;
        if(interactNeedsRoute&&route){
            if(!hasGoal||goalKind!=GoalInteract||dist(goal,interactApproach)>4*4){
                setGoal(interactApproach,GoalInteract);
            }
            if(!hasGoal){ignoreInteract(interactId,now,3000);intent=0;return true;}
            if(!route->state)route->begin(grid,player,goal);
            if(route->state==1)route->advance(grid,6000);
            if(route->state==1){
                // Preserve a long-running search instead of replacing it with a boss route.
                status="Planning route to map content";
                intent=0;
                return true;
            }
            if(route->state!=2){
                if(route->state<0){
                    // Behind a sealed dungeon wall or impassable barrier: blacklist cleanly!
                    skipContent(interactId,"Unreachable");
                    ignoreInteract(interactId,now,15000);
                    route->reset();
                }
                interactId=0;interactKind=InteractNone;
                hasGoal=false;goalKind=GoalNone;
                aimX=savedAimX;aimY=savedAimY;aimId=savedAimId;
                return false;
            }
            Cell stepCell{};
            if(!route->step(grid,player,look,stepCell)||!projectCell(stepCell,interactApproachX,interactApproachY)){
                route->reset();
                ignoreInteract(interactId,now,2000);
                intent=0;status="Replanning interaction route";
                return true;
            }
            hasInteractApproachScreen=true;
        }
        if(running&&interactKind==InteractDelirium&&interactDistSq<=4*4&&!interactNeedsRoute){
            deliriumId=interactId;
            deliriumCenter=interactApproach;
            deliriumEntered=now;
            deliriumMissingAt=0;
            hasGoal=false;goalKind=GoalNone;
            if(route)route->reset();
            intent=0;
            status="Standing on Delirium Mirror";
            return true;
        }
        intent=3;
        switch(interactKind){
            case InteractShrine:   status="Activating Shrine"; break;
            case InteractDelirium: status="Triggering Delirium Mirror"; break;
            case InteractChest:    status="Opening Chest / Supplies"; break;
            case InteractEssence:  status="Releasing Essence"; break;
            case InteractSpecial:  status="Activating Effigy / Special"; break;
            case InteractMechanic: status="Activating Ritual / Incursion"; break;
            case InteractBreach:   status="Entering Breach"; break;
            case InteractWalkOver: status="Triggering Abyss"; break;
            default:               status="Interacting"; break;
        }
        return true;
    }

    void trackDamageBurst(U64 now){
        tookDamageBurst=false;
        lowVital=false;
        damageBurstPct=0;
        int curPool=high(0,snap.vitals.current_hp)+high(0,snap.vitals.current_es);
        int maxPool=high(0,snap.vitals.max_hp)+high(0,snap.vitals.max_es);
        if(maxPool<=0)return;
        lowVital=(curPool*100<maxPool*45);
        if(!peakPoolAt||curPool>=peakPool||now-peakPoolAt>500){
            peakPool=curPool;
            peakPoolAt=now;
        }
        if(peakPool>curPool){
            damageBurstPct=(100*(peakPool-curPool))/maxPool;
            if(damageBurstPct>=dodgeDamagePct)tookDamageBurst=true;
        }
    }

    void acknowledgeDodge(U64 now){
        int curPool=high(0,snap.vitals.current_hp)+high(0,snap.vitals.current_es);
        peakPool=curPool;
        peakPoolAt=now;
        tookDamageBurst=false;
        shouldDodge=false;
    }

    float resolveScale(){
        const auto& me=snap.player;
        float scale=snap.world_to_grid_convertor;
        if(!(scale>0)&&h->terrain.get_world_to_grid_convertor)
            scale=h->terrain.get_world_to_grid_convertor();
        if(scale>0&&scale<1)scale=1.f/scale;
        if(me.grid_x>40||me.grid_y>40||(!(scale>=1&&scale<50)&&(me.grid_x>4||me.grid_y>4))){
            float ratio=me.grid_x>me.grid_y?me.world_x/me.grid_x:me.world_y/me.grid_y;
            if(ratio>1&&ratio<50)scale=ratio;
        }
        if(scale>=1&&scale<50)cachedScale=scale;
        return cachedScale;
    }

    float terrainZ(Cell p)const{
        float z=0;
        if(grid.heightAt(p,z))return z;
        if(h->terrain.get_terrain_height)return h->terrain.get_terrain_height(p.x,p.y);
        return 0.f;
    }

    bool clampPointToSafeBox(float sx,float sy,float& outX,float& outY)const{
        if(safePoint(sx,sy)){outX=sx;outY=sy;return true;}
        float ox=hasPlayerScreen?playerScreenX:snap.screen_width*0.5f;
        float oy=hasPlayerScreen?playerScreenY:snap.screen_height*0.47f;
        float minX=snap.screen_width*0.10f,maxX=snap.screen_width*0.90f;
        float minY=snap.screen_height*0.12f,maxY=snap.screen_height*0.78f;
        ox=clampf(ox,minX,maxX);
        oy=clampf(oy,minY,maxY);
        float dx=sx-ox,dy=sy-oy;
        if(dx*dx+dy*dy<25.f)return false;
        float t=1.0f;
        if(dx<0&&ox+dx<minX){float c=(minX-ox)/dx;if(c<t)t=c;}
        if(dx>0&&ox+dx>maxX){float c=(maxX-ox)/dx;if(c<t)t=c;}
        if(dy<0&&oy+dy<minY){float c=(minY-oy)/dy;if(c<t)t=c;}
        if(dy>0&&oy+dy>maxY){float c=(maxY-oy)/dy;if(c<t)t=c;}
        t=clampf(t,0.0f,1.0f);
        float rx=ox+dx*t,ry=oy+dy*t;
        if((rx-ox)*(rx-ox)+(ry-oy)*(ry-oy)<1600.f)return false;
        if(!safePoint(rx,ry))return false;
        outX=rx;outY=ry;
        return true;
    }

    bool projectCell(Cell p,float& outX,float& outY){
        const auto& me=snap.player;
        float scale=resolveScale();
        if(!(scale>=1&&scale<50))return false;

        float hPlayer=terrainZ(player);
        float zSign=1.f;
        if(fabsf(hPlayer)>10.f&&fabsf(me.world_z+hPlayer)<fabsf(me.world_z-hPlayer))zSign=-1.f;
        Cell cur=p;
        for(int attempt=0;attempt<3;++attempt){
            float dz=(terrainZ(cur)-hPlayer)*zSign;
            if(!(dz>=-1500.f&&dz<=1500.f))dz=0.f;
            float sx=0,sy=0;
            if(worldToScreenFast(
                me.world_x+(cur.x-me.grid_x)*scale,
                me.world_y+(cur.y-me.grid_y)*scale,
                me.world_z+dz,sx,sy)){
                if(clampPointToSafeBox(sx,sy,outX,outY))return true;
            }
            cur={(cur.x+player.x)/2,(cur.y+player.y)/2};
            if(dist(cur,player)<=4)break;
        }
        return false;
    }

    bool project(Cell p){
        return projectCell(p,aimX,aimY);
    }

    // Rank walkable escapes by ground exposure, attack clearance and enemy spacing.
    void evaluateKiteAndDodge(bool hasEnemy){
        inHazard=false;
        hasKiteAim=false;
        bool retreating=needKite;
        combatStrafe=false;
        shouldDodge=false;
        dodgeReason=nullptr;

        if(avoidGroundEffects){
            for(int i=0;i<nHazard;++i){
                float safeR=hazards[i].radius+4.f;
                if((float)dist(player,hazards[i].p)<=safeR*safeR){
                    inHazard=true;
                    break;
                }
            }
        }

        // Finish a retreat several cells beyond the trigger to avoid toggling every scan.
        int retreatRange=kiteRange+(retreating?6:0);
        needKite=kiteEnabled&&hasEnemy&&closestEnemyDistSq<retreatRange*retreatRange;
        combatStrafe=kiteEnabled&&kiteAlwaysStrafe&&hasEnemy&&!needKite;

        if(dodgeEnabled){
            if(tookDamageBurst&&(nHit||incomingThreat||inHazard)){
                shouldDodge=true;dodgeReason="Burst damage";
            }else if(dodgeOnHazard&&inHazard){
                shouldDodge=true;dodgeReason="Ground effect";
            }else if(dodgeOnThreat&&incomingThreat){
                shouldDodge=true;dodgeReason="Incoming attack";
            }else if(dodgeOnThreat&&(closeEnemyCount>=2||(closestEnemyIsBoss&&closestEnemyDistSq<=15*15))){
                shouldDodge=true;dodgeReason="Crowded / Boss close";
            }else if(lowVital&&hasEnemy&&closestEnemyDistSq<=24*24){
                shouldDodge=true;dodgeReason="Low life retreat";
            }
        }

        // Keep moving during roll cooldown. Ordinary spacing can still cast while moving.
        bool swarmedClose=dodgeEnabled&&dodgeOnThreat&&closeEnemyCount>=3;
        bool lowVitalThreat=dodgeEnabled&&lowVital&&hasEnemy&&closestEnemyDistSq<=24*24;
        evading=inHazard||incomingThreat||(dodgeEnabled&&tookDamageBurst&&nHit>0)||
                swarmedClose||lowVitalThreat;
        if(!inHazard&&!needKite&&!combatStrafe&&!shouldDodge&&!evading){
            prevKiteDx=prevKiteDy=0;
            return;
        }

        // Compute unit tangent vector perpendicular to primary target for fluid orbital strafing.
        float tangX=0.f,tangY=0.f;
        bool hasTang=false;
        if(hasEnemy){
            float tdx=(float)(aimCell.x-player.x);
            float tdy=(float)(aimCell.y-player.y);
            float tlen=sqrtf(tdx*tdx+tdy*tdy);
            if(tlen>1.f){
                tangX=(-tdy/tlen)*(float)orbitSign;
                tangY=( tdx/tlen)*(float)orbitSign;
                hasTang=true;
            }
        }

        static const int kDirs[8][2]={
            {1,0},{1,-1},{0,-1},{-1,-1},{-1,0},{-1,1},{0,1},{1,1}
        };
        static const float kNorm[8][2]={
            {1.f,0.f},{0.7071f,-0.7071f},{0.f,-1.f},{-0.7071f,-0.7071f},
            {-1.f,0.f},{-0.7071f,0.7071f},{0.f,1.f},{0.7071f,0.7071f}
        };

        float bestScore=-1e9f;
        Cell bestCell=player;
        float bestNx=0,bestNy=0;
        float bestTangDot=0.f;
        bool found=false,rollStep=false;
        int bestExposure=0;
        float idealR=clampf((float)kiteRange+4.f,18.f,(float)radius*0.80f);
        int eCount=low(nHit,6);
        float dCur[6]={};
        for(int i=0;i<eCount;++i)dCur[i]=sqrtf((float)dist(player,hits[i].p));

        for(int dIdx=0;dIdx<8;++dIdx){
            // Try 14, then 9, then 5 cells so narrow hallways/walls never force a hard stop.
            Cell q{};
            bool ok=false;
            int stride=0;
            const int steps[3]={14,9,5};
            for(int s:steps){
                int step=(kDirs[dIdx][0]&&kDirs[dIdx][1])?high(3,s*7/10):s;
                Cell cand{player.x+kDirs[dIdx][0]*step,player.y+kDirs[dIdx][1]*step};
                if(!grid.inside(cand)||!grid.clearLine(player,cand))continue;
                // A safe endpoint can still require crossing a ground effect.
                bool blocked=false;
                if(avoidGroundEffects){
                    for(int i=0;i<nHazard;++i){
                        const auto& hz=hazards[i];
                        float r=hz.radius+4.f;
                        float before=(float)dist(player,hz.p);
                        if(before>r*r&&segmentDistanceSq(hz.p,player,cand)<r*r){blocked=true;break;}
                    }
                }
                if(blocked)continue;
                q=cand;stride=s;ok=true;break;
            }
            if(!ok)continue;

            float score=0.f;
            // Open-space bonus prevents kiting into corners/walls.
            if(grid.coarseClear({q.x/2,q.y/2}))score+=18.f;

            // Favor leaving all overlapping ground effects over better attack spacing.
            // If no candidate clears every hazard, minimize the deepest overlap.
            int exposure=0;
            if(avoidGroundEffects){
                for(int i=0;i<nHazard;++i){
                    float dCand=sqrtf((float)dist(q,hazards[i].p));
                    float depth=hazards[i].radius+4.f-dCand;
                    if(depth>=0.f)exposure=high(exposure,1+(int)(depth/2.f));
                    float safeR=hazards[i].radius+6.f;
                    if(dCand<safeR){
                        score-=(safeR-dCand)*16.f;
                    }else{
                        score+=clampf(dCand-safeR,0.f,16.f)*1.5f;
                    }
                }
            }

            // Move across the line of a ranged cast, away from its impact and source, and
            // out of close slams. Consider simultaneous casts, not just our target.
            for(int i=0;i<nAttacks;++i){
                const auto& attack=attacks[i];
                float aw=attack.elite?1.5f:1.0f;
                float clearance=sqrtf((float)dist(q,attack.impact));
                if(attack.directional){
                    score+=clampf(clearance,0.f,20.f)*8.f*aw;
                    float dx=(float)(attack.impact.x-attack.source.x);
                    float dy=(float)(attack.impact.y-attack.source.y);
                    float len=sqrtf(dx*dx+dy*dy);
                    if(len>0.f){
                        float lateral=fabsf(dx*(q.y-attack.source.y)-dy*(q.x-attack.source.x))/len;
                        score+=clampf(lateral,0.f,16.f)*14.f*aw;
                        if(lateral<6.f)score-=(6.f-lateral)*22.f*aw;
                    }
                    float dSrcCur=sqrtf((float)dist(player,attack.source));
                    float dSrcCand=sqrtf((float)dist(q,attack.source));
                    if(dSrcCand<dSrcCur)score-=(dSrcCur-dSrcCand)*10.f*aw;
                }else{
                    score+=clampf(clearance,0.f,attack.dangerRadius+10.f)*10.f*aw;
                    if(clearance<attack.dangerRadius)score-=(attack.dangerRadius-clearance)*12.f*aw;
                }
            }
            if(shouldDodge&&stride==14)score+=20.f;

            // Enemy spacing (retreat smoothly when close; keep inside cast radius while strafing).
            for(int i=0;i<eCount;++i){
                float dCand=sqrtf((float)dist(q,hits[i].p));
                float w=(hits[i].tier<=1)?1.6f:1.0f;
                if(dCur[i]<(float)kiteRange||evading){
                    score+=(dCand-dCur[i])*4.2f*w;
                }else if(combatStrafe&&i==0){
                    // Gently hold optimal casting band around idealR while orbiting!
                    score-=(fabsf(dCand-idealR)-fabsf(dCur[i]-idealR))*1.8f;
                }
                if(!inHazard&&!incomingThreat&&dCand>(float)radius*0.88f){
                    score-=(dCand-(float)radius*0.88f)*2.0f;
                }
            }

            // Tangential orbital glide: strong when strafing, gentle arc when retreating.
            float tDot=0.f;
            if(hasTang&&!inHazard&&!incomingThreat){
                tDot=kNorm[dIdx][0]*tangX+kNorm[dIdx][1]*tangY;
                score+=tDot*(combatStrafe?18.f:5.f);
            }

            // Strong momentum continuity keeps WASD arcs silky smooth without turnaround jitter.
            if(prevKiteDx!=0.f||prevKiteDy!=0.f){
                score+=(kNorm[dIdx][0]*prevKiteDx+kNorm[dIdx][1]*prevKiteDy)*((inHazard||incomingThreat)?6.f:14.f);
            }

            if(!found||exposure<bestExposure||(exposure==bestExposure&&score>bestScore)){
                bestExposure=exposure;
                bestScore=score;bestCell=q;
                bestNx=kNorm[dIdx][0];bestNy=kNorm[dIdx][1];
                bestTangDot=tDot;
                rollStep=(stride>=9);
                found=true;
            }
        }

        // If our chosen orbit direction ran into a wall/hazard, flip orbit sign for smooth reversal!
        if(combatStrafe&&hasTang&&(!found||bestTangDot<-0.25f)){
            orbitSign=-orbitSign;
        }

        if(found&&projectCell(bestCell,kiteAimX,kiteAimY)){
            kiteCell=bestCell;
            hasKiteAim=true;
            prevKiteDx=bestNx;prevKiteDy=bestNy;
        }
        // A short gap (5 cells) can support a sidestep but is not a checked roll direction.
        if(!hasKiteAim||!rollStep)shouldDodge=false;
    }

    bool active()const{
        return snap.is_attached&&snap.game_state==PSDK_GAME_STATE_IN_GAME&&snap.is_window_valid&&
           !snap.is_paused&&!snap.is_hideout&&!snap.is_town&&!snap.is_skill_tree_visible&&
           snap.player.is_valid&&snap.vitals.is_valid&&!snap.vitals.is_paused&&!snap.vitals.is_town_or_hideout&&
           snap.vitals.current_hp>0&&!deathScreenOpen&&snap.screen_width>=640&&snap.screen_height>=480;
    }

    void refreshPlayerTelemetry(U64 now){
        hostAutoActive=sdkHasHostAuto&&h->get_host_automation_active()!=0;

        calibrateLocalProjection(now);

        bool alreadyCasting=actionValid&&playerUsingAbility;
        actionValid=false;
        playerUsingAbility=false;
        playerMoving=false;
        playerAnimId=0;
        if(snap.player_components.actor){
            if(sdkHasActorAction){
                ActorActionAbi aa{};
                if(h->read_actor_action(snap.player_components.actor,&aa)&&aa.valid){
                    actionValid=true;
                    playerUsingAbility=(aa.flags&0x800)!=0;
                    if(!alreadyCasting&&playerUsingAbility)lastAbilityStart=now;
                    playerMoving=(aa.flags&0x80)!=0;
                }
            }
            if(h->components.read_actor){
                ActorAbi ac{};
                if(h->components.read_actor(snap.player_components.actor,&ac)&&ac.valid){
                    playerAnimId=ac.animation_id;
                    if(!sdkHasActorAction&&ac.animation_id!=0&&ac.animation_id!=4&&ac.animation_id!=5&&ac.animation_id!=6)
                        playerUsingAbility=true;
                }
            }
            if(h->components.enumerate_active_skills&&(!skillScanAt||now-skillScanAt>=150)){
                skillScanAt=now;
                for(int i=0;i<16;++i)barSlots[i]={};
                barSkillCount=0;
                h->components.enumerate_active_skills(snap.player_components.actor,visitSkill,this);
            }
        }

        gamePathNodes=0;
        if(sdkHasPathfinding&&snap.player.address){
            PathfindingAbi pf{};
            if(h->read_pathfinding(snap.player.address,&pf)&&pf.valid)
                gamePathNodes=pf.node_count;
        }

        if(sdkHasUiFind&&(!uiScanAt||now-uiScanAt>=250)){
            uiScanAt=now;
            uintptr_t hit=0;
            int found=h->ui_find_elements(0,"death_screen",PSDK_UI_MATCH_CONTROL_NAME,10,1,&hit,1);
            deathScreenOpen=(found>0);
        }
    }

    void scanDestinations(U64 now){
        if(sdkHasRooms){
            uint64_t rev=0;
            int ready=h->enumerate_area_rooms(nullptr,nullptr,&rev);
            if(ready&&rev&&rev!=roomRevision){
                roomRevision=rev;
                roomsTotal=roomsMatched=0;
                h->enumerate_area_rooms(visitRoom,this,&rev);
                if(roomsMatched>0)logInfo("Walker: matched AreaGraph boss room");
            }
        }
        if(candCount==0&&(!lastScan||now-lastScan>=2500)){
            lastScan=now;matched=tiles=0;ambiguous=false;
            h->terrain.enumerate_tgt_locations(visitTile,this);
        }
    }

    // Auto defers a distant boss only before entering its arena or starting the fight.
    bool inBossEncounter(unsigned id,Cell p,int d)const{
        if(insideBossArea&&d<=120*120)return true;
        // A phase change can replace the entity near its last known position.
        return engagedBossId&&d<=150*150&&(id==engagedBossId||dist(p,lastBossPos)<=38*38);
    }

    void scanBossArea(U64 now,bool running){
        insideBossArea=false;
        if(navMode!=NavAuto||now>=bossHoldUntil){
            engagedBossId=0;bossHoldUntil=0;
        }
        if(navMode!=NavAuto)return;
        for(int i=0;i<candCount;++i){
            auto& c=cands[i];
            int d=dist(player,c.p);
            bool inRoom=c.contains(player);
            if(inRoom||d<=kImmediateCombatRange*kImmediateCombatRange)insideBossArea=true;
            // Allow a delayed spawn once per destination, even before a monster is visible.
            if(running&&!c.spawnChecked&&(inRoom||d<=18*18)){
                c.spawnChecked=true;
                if(!bossHoldUntil){
                    spawnPoint=c.p;
                    bossHoldUntil=now+6000;
                    hasGoal=false;goalKind=GoalNone;
                    route->reset();
                }
            }
        }
    }

    void engageBoss(unsigned id,Cell p,U64 now){
        engagedBossId=id;lastBossPos=p;
        bossHoldUntil=now+12000;
        if(hasGoal&&goalKind!=GoalLiveBoss){
            hasGoal=false;goalKind=GoalNone;
            route->reset();
        }
    }

    void updateVisitedCandidates(){
        for(int i=0;i<candCount;++i){
            if(!cands[i].visited&&dist(player,cands[i].p)<=18*18){
                cands[i].visited=true;
            }
        }
    }

    void selectBossGoal(){
        if(hasLiveBoss&&dist(player,liveBossPos)>14*14){
            setGoal(liveBossPos,GoalLiveBoss);
            return;
        }
        int bestIdx=-1,bestD=0x3fffffff;
        for(int i=0;i<candCount;++i){
            if(cands[i].visited)continue;
            int d=dist(player,cands[i].p);
            int score=cands[i].kind==GoalAreaRoom?d*9/10:d;
            if(score<bestD){bestD=score;bestIdx=i;}
        }
        if(bestIdx>=0){
            setGoal(cands[bestIdx].p,cands[bestIdx].kind);
            return;
        }
        hasGoal=false;goalKind=GoalNone;
        if(route&&route->state)route->reset();
    }

    void selectBestMobPack(){
        hasDensePack=false;
        densePackWeight=0;
        densePackCount=0;
        if(nMobNodes<2)return;

        float bestScore=1e18f;
        float hLen=sqrtf(headX*headX+headY*headY);
        bool hasH=(hLen>0.25f);
        float hnx=hasH?(headX/hLen):0.f;
        float hny=hasH?(headY/hLen):0.f;

        for(int i=0;i<nMobNodes;++i){
            const MobNode& a=mobNodes[i];
            if(a.d>145*145)continue;
            int wSum=0,cnt=0;
            for(int j=0;j<nMobNodes;++j){
                if(dist(a.p,mobNodes[j].p)<=28*28){
                    wSum+=mobNodes[j].weight;
                    ++cnt;
                }
            }
            // High-density pack: 3+ monsters grouped together, or 2+ monsters with Rare/Magic density (weight >= 5).
            if(cnt<3&&!(cnt>=2&&wSum>=5))continue;

            float dCell=sqrtf((float)high(1,a.d));
            float score=dCell/(float)wSum;
            // Strongly prefer dense packs in UNVISITED areas ahead of travel heading; avoid backtracking!
            if(!grid.chunkVisited(a.p))score*=0.55f;
            else score*=1.65f;
            if(hasH&&dCell>12.f){
                float dot=((float)(a.p.x-player.x)*hnx+(float)(a.p.y-player.y)*hny)/dCell;
                score*=(1.0f-0.25f*dot);
            }
            if(score<bestScore){
                bestScore=score;
                densePackPos=a.p;
                densePackWeight=wSum;
                densePackCount=cnt;
                hasDensePack=true;
            }
        }
    }

    bool outsideBossArea(Cell p)const{
        constexpr int buffer=28*28;
        if(hasLiveBoss&&dist(p,liveBossPos)<=buffer)return false;
        for(int i=0;i<candCount;++i){
            if(!cands[i].visited&&(cands[i].contains(p)||dist(p,cands[i].p)<=buffer))return false;
        }
        return true;
    }

    void selectAutoGoal(){
        selectBestMobPack();
        if(hasDensePack&&outsideBossArea(densePackPos)){
            setGoal(densePackPos,GoalMonster);
            return;
        }
        if(hasNearestMonster&&outsideBossArea(nearestMonsterPos)){
            setGoal(nearestMonsterPos,GoalMonster);
            return;
        }
        if(hasGoal&&goalKind==GoalFrontier&&outsideBossArea(goal)&&!grid.chunkVisited(goal)&&
           dist(player,goal)>20*20&&route&&route->state>=0){
            return;
        }
        Cell frontier{};
        if(grid.findFrontier(player,frontier,headX,headY,[this](Cell p){return outsideBossArea(p);})){
            setGoal(frontier,GoalFrontier);
            return;
        }
        selectBossGoal();
    }

    void selectClearGoal(){
        if(hasLiveBoss&&dist(player,liveBossPos)>14*14){
            setGoal(liveBossPos,GoalLiveBoss);
            return;
        }
        selectBestMobPack();
        if(hasDensePack){
            setGoal(densePackPos,GoalMonster);
            return;
        }
        if(hasNearestMonster){
            setGoal(nearestMonsterPos,GoalMonster);
            return;
        }
        hasGoal=false;goalKind=GoalNone;
        if(route->state)route->reset();
    }

    void advanceRoute(bool running){
        if(!route->state)route->begin(grid,player,goal);
        if(route->state==1)route->advance(grid,running?4500:1500);
    }

    void recoverFromStall(){
        if(goalKind==GoalLiveBoss){
            failedGoal=liveBossPos;failedGoalUntil=scanNow+3000;
            hasGoal=false;goalKind=GoalNone;
        }else if(goalKind==GoalMonster||goalKind==GoalFrontier){
            grid.markAvoided(goal);
            hasGoal=false;goalKind=GoalNone;
        }else if(goalKind==GoalAreaRoom||goalKind==GoalTile){
            int remaining=0;
            for(int i=0;i<candCount;++i)if(!cands[i].visited)++remaining;
            if(remaining>1){
                for(int i=0;i<candCount;++i){
                    if(!cands[i].visited&&dist(cands[i].p,goal)<=20*20){cands[i].visited=true;break;}
                }
                hasGoal=false;goalKind=GoalNone;
            }
        }
        if(route)route->reset();
    }

    const char* goalLabel()const{
        switch(goalKind){
            case GoalLiveBoss:   return "Boss entity";
            case GoalAreaRoom:   return "Boss room";
            case GoalTile:       return "Boss tile";
            case GoalMonster:    return "Monster pack";
            case GoalFrontier:   return "Unexplored map";
            case GoalInteract:   return "Map content";
            default:             return "None";
        }
    }

    // Greedy Chain-Optimal Expedition Explosive Solver:
    // Starting from the Detonator, computes up to `expeditionCharges` walkable placement spots
    // (each within kExpReach=84c tether reach of the previous explosive) that maximize total
    // weighted Runic Monster / Chest Marker / Remnant coverage within kExpBlast=30c!
    void planExpeditionChain(){
        expPlanCount=0;
        expPlanPlaced=0;
        expPlanScore=0;
        expPlanNodeCount=0;
        if(!hasExpDetonator||nExpNodes<=0)return;

        Cell anchor=expDetonatorPos;
        grid.snap(anchor,10);
        bool covered[kMaxExpNodes]={};
        int maxCharges=high(1,low(kMaxExpCharges,expeditionCharges));
        int reachSq=kExpReach*kExpReach;
        int blastSq=kExpBlast*kExpBlast;

        for(int ch=0;ch<maxCharges;++ch){
            int bestGain=0;
            Cell bestSpot{};
            bool found=false;

            auto evalSpot=[&](Cell cand){
                if(!grid.snap(cand,6))return;
                if(dist(anchor,cand)>reachSq)return;
                int gain=0;
                for(int j=0;j<nExpNodes;++j){
                    if(!covered[j]&&dist(cand,expNodes[j].p)<=blastSq)gain+=expNodes[j].weight;
                }
                if(gain>bestGain||(gain==bestGain&&gain>0&&dist(anchor,cand)<dist(anchor,bestSpot))){
                    bestGain=gain;
                    bestSpot=cand;
                    found=true;
                }
            };

            for(int i=0;i<nExpNodes;++i){
                if(covered[i])continue;
                evalSpot(expNodes[i].p);
                // Also test midpoints with nearby uncovered markers so one charge covers two clusters!
                for(int k=i+1;k<nExpNodes;++k){
                    if(covered[k])continue;
                    if(dist(expNodes[i].p,expNodes[k].p)<=blastSq*4){
                        Cell mid{(expNodes[i].p.x+expNodes[k].p.x)/2,(expNodes[i].p.y+expNodes[k].p.y)/2};
                        evalSpot(mid);
                    }
                }
            }

            if(!found||bestGain<=0)break;
            expPlan[expPlanCount++]=bestSpot;
            expPlanScore+=bestGain;
            for(int j=0;j<nExpNodes;++j){
                if(!covered[j]&&dist(bestSpot,expNodes[j].p)<=blastSq)covered[j]=true;
            }
            anchor=bestSpot;
        }
        if(expPlanCount>0){
            expPlanReady=true;
            expPlanNodeCount=nExpNodes;
        }
    }

    // Input delivery is not proof of placement. Wait for a new explosive near
    // the requested cell or a state change on the same detonator.
    void expeditionInput(int action,U64 now){
        if(action<0){
            expPending=expRetries=0;
            expBlockedUntil=now+15000;
            return;
        }
        if(action!=expAction||expPending)return;
        expIssuedAt=now;expPending=action;detonatorOffAt=0;
        previousCount=chargeCount;
        for(int i=0;i<chargeCount;i++)previousCharges[i]=charges[i];
    }
    void verifyExpedition(U64 now){
        if(!expPending)return;
        if(!detonatorInactive)detonatorOffAt=0;
        else if(!detonatorOffAt)detonatorOffAt=now;
        if(expPending==1&&newCharge){
            ++expPlanPlaced;
        }else if(expPending==2&&detonatorOffAt&&now>=detonatorOffAt+200){
            expDetonated=true;
        }else{
            if(now<expIssuedAt+1500)return;
            expPending=0;
            if(++expRetries>=2)expeditionInput(-1,now);
            return;
        }
        expPending=expRetries=0;
    }

    bool prepareExpeditionStep(){
        expAction=0;
        if(expPending||scanNow<expBlockedUntil)return false;
        if(guards.suppressed||!mechExpedition||expDetonated||navMode==NavCombatOnly)return false;
        if(!hasExpDetonator){
            if(expPlanReady&&expPlanPlaced==0){
                expPlanReady=false;expPlanCount=0;expPlanNodeCount=0;
            }
            return false;
        }
        if(navMode==NavAuto&&!expPlanPlaced&&!expPlanReady&&!interactScreenRare&&
           dist(player,expDetonatorPos)>sq(interactRange))return false;
        if(!expPlanReady&&scanNow<expPlanRetryAt)return false;
        if(!expPlanReady||(expPlanPlaced==0&&nExpNodes>expPlanNodeCount)){
            expPlanReady=false;
            planExpeditionChain();
            if(!expPlanReady)expPlanRetryAt=scanNow+500;
        }
        if(!expPlanReady||expPlanCount<=0)return false;

        Cell target=(expPlanPlaced<expPlanCount)?expPlan[expPlanPlaced]:expDetonatorPos;
        if(nearTravelObject(target))return false;
        if(avoidGroundEffects&&nHazard>0){
            for(int i=0;i<nHazard;++i){
                float safeR=hazards[i].radius+3.f;
                if((float)dist(target,hazards[i].p)<=safeR*safeR)return false;
            }
        }

        if(expPlanPlaced<expPlanCount){
            expTargetCell=target;
            expTargetDistSq=dist(player,target);
            float sx=0,sy=0;
            if(!projectCell(target,sx,sy)||guards.blocks(sx,sy))return false;
            aimX=sx;aimY=sy;
            expAction=1; // place explosive charge
            return true;
        }

        // All planned charges placed -> walk to Detonator and click it!
        expTargetCell=expDetonatorPos;
        expTargetDistSq=dist(player,expDetonatorPos);
        float sx=expDetonatorX,sy=expDetonatorY;
        if(!expDetonatorHasScreen&&(expTargetDistSq<=22*22||!projectCell(expDetonatorPos,sx,sy)))return false;
        if(guards.blocks(sx,sy))return false;
        aimX=sx;aimY=sy;
        expAction=2; // click Detonator
        return true;
    }

    void update(U64 now,bool running=false){
        contentSkip=nullptr;
        intent=0;aimId=0;expAction=0;
        if(!h)return;

        refreshPlayerTelemetry(now);
        if(snap.player.is_valid&&!(cachedScale>=1.f&&cachedScale<50.f))resolveScale();

        if(!active()){
            if(snap.is_town||snap.is_hideout||snap.vitals.is_town_or_hideout)status="In town / hideout";
            else if(snap.is_paused||snap.vitals.is_paused)status="Game paused";
            else if(snap.vitals.current_hp<=0||deathScreenOpen)status="Player dead";
            else if(snap.is_skill_tree_visible)status="Skill tree open";
            else if(!snap.is_attached||snap.game_state!=PSDK_GAME_STATE_IN_GAME)status="Not in game";
            else status="Waiting for game";
            return;
        }

        if(!inMap||areaDirty||zone!=snap.area_change_counter){
            reset();
            if(sdkHasAreaId)h->get_area_id(area,sizeof(area));
            readStr(snap.area_name_addr,areaName,sizeof(areaName));
            if(endgameOnly&&(!area[0]||!glob("Map*",area))){
                status="Waiting for an endgame map (Map*)";
                return;
            }
            zone=snap.area_change_counter;
            inMap=true;
            logInfo("Walker: entered playable area");
        }

        if(!grid.data){
            status="Waiting for terrain grid";
            if(now<gridRetry)return;
            gridRetry=now+600;
            WalkableGridHandleAbi v{};
            h->terrain.get_walkable_grid(&v);
            bool success=grid.set(v);
            if(v.release)v.release(v.opaque);
            if(!success)return;

            if(sdkHasHeightGrid){
                HeightGridHandleAbi hg{};
                h->terrain.get_height_grid(&hg);
                grid.setHeight(hg);
                if(hg.release)hg.release(hg.opaque);
            }
        }

        if(!(snap.player.grid_x>=0&&snap.player.grid_x<grid.w&&snap.player.grid_y>=0&&snap.player.grid_y<grid.h)){
            status="Player outside terrain bounds";
            return;
        }
        player={int(snap.player.grid_x),int(snap.player.grid_y)};
        if(!grid.snap(player,5)){
            status="Waiting for walkable cell";
            return;
        }

        // Auto and Clear Monsters use travel heading to break ties between packs and frontier chunks.
        if(navMode!=NavClear&&navMode!=NavAuto){
            hasTrackPos=false;headX=headY=0.f;
        }else if(!hasTrackPos){
            prevTrackPos=player;
            hasTrackPos=true;
        }else if(dist(player,prevTrackPos)>=6*6){
            headX=headX*0.65f+(float)(player.x-prevTrackPos.x)*0.35f;
            headY=headY*0.65f+(float)(player.y-prevTrackPos.y)*0.35f;
            prevTrackPos=player;
        }

        resolveScale();
        trackDamageBurst(now);
        if(navMode==NavClear||navMode==NavAuto)grid.markVisited(player,62);
        scanDestinations(now);

        // Single-pass entity scan for monsters, ground loot, interactables, Expedition, mechanics, hazards, and checkpoints.
        scanNow=now;
        nCurLoot=0;
        nHit=0;nAttackers=0;
        nHazard=0;
        nInteract=0;
        nProbes=0;
        guards.beginScan(now,snap.screen_height);
        nTravelObjects=0;
        nMobNodes=0;
        chargeCount=0;newCharge=detonatorInactive=false;
        waveSeen=starterVisible=deliriumVisible=false;waveDistance=0x7fffffff;waveTarget=player;
        nExpNodes=0;
        hasExpDetonator=false;
        expDetonatorHasScreen=false;
        interactId=0;
        interactKind=InteractNone;
        interactDistSq=0;
        hasInteractApproachScreen=false;
        interactNeedsRoute=false;
        interactHasDirectScreen=false;
        interactHighValue=false;
        hasLiveBoss=false;liveBossId=0;
        if(foughtBoss&&now>lastFoughtAt+15000)foughtBoss=0;
        scanBossArea(now,running);
        hasNearestMonster=false;
        nearestMonsterDist=0x3fffffff;
        h->entities.enumerate(visitEntity,this);
        verifyExpedition(now);

        hasDensePack=false;densePackCount=densePackWeight=0;

        bool hasEnemy=chooseEnemy(now);
        if(navMode==NavAuto&&running&&hasLiveBoss){
            int d=dist(player,liveBossPos);
            // Approach an out-of-range boss in the pit. Outside it, require a
            // clear shot before committing so a wall cannot pull Auto off route.
            if(inBossEncounter(liveBossId,liveBossPos,d))engageBoss(liveBossId,liveBossPos,now);
        }
        bool holdingPit=bossHoldUntil>now;
        Cell wave{};
        bool doingBreach=updateBreach(now,wave);
        bool doingDelirium=updateDelirium(now);

        bool deferBoss=navMode==NavAuto&&hasEnemy&&aimTier==0&&!hasImmediateEnemy;
        evaluateKiteAndDodge(hasEnemy&&!deferBoss);
        updateLootPriority(now,running&&!hostAutoActive&&!hasImmediateEnemy&&!evading);

        bool bossLoot=waitingForBossLoot(now);

        // Leave the danger zone before resuming casts, navigation or interactions.
        if(evading&&hasKiteAim&&navMode!=NavCombatOnly){
            aimX=kiteAimX;aimY=kiteAimY;
            intent=2;
            status=inHazard?"Evading ground effect":incomingThreat?"Evading incoming attack":"Retreating from danger";
            return;
        }

        auto enterCombat=[&](bool extended){
            if(running&&aimTier==0){
                lastFoughtAt=now;foughtBoss=aimId;lastBossPos=aimCell;
                if(navMode==NavAuto)engageBoss(aimId,aimCell,now);
            }
            intent=1;
            if(inHazard)status="Kiting out of ground effect";
            else if(needKite)status=(aimTier==0)?"Kiting Boss":(aimTier==1)?"Kiting Rare":"Kiting & casting";
            else if(combatStrafe)status=(aimTier==0)?"Strafing Boss":(aimTier==1)?"Strafing Rare":"Strafing & casting";
            else if(aimTier==0)status="Focusing Boss";
            else if(aimTier==1)status="Focusing Rare";
            else if(aimTier==2)status="Focusing Magic";
            else status=extended?"Clearing straggler":"Engaging target";
        };

        // Close threats stay urgent even when Auto is deferring a distant boss.
        if(hasImmediateEnemy){
            enterCombat(false);
            return;
        }

        // The cursor signal is checked independently on the render thread.
        // Give a fresh drop a chance before shrines, mechanics and travel.
        if(bossLoot){
            intent=4;
            status=bossPickupDeadline?"Waiting for boss pickup":"Waiting for boss drops";
            return;
        }
        if(lootWaitActive){
            intent=4;
            status="Waiting for Pick My Loot";
            return;
        }
        const bool autoRoute=navMode==NavAuto&&!holdingPit&&!doingBreach&&!doingDelirium&&!expPending;
        if(autoRoute){
            updateVisitedCandidates();
        }
        if(!holdingPit&&!doingBreach&&!doingDelirium&&!expPending&&navMode!=NavCombatOnly&&
           tryEnterInteract(now,2,running))return;

        if(hasEnemy&&!deferBoss){
            enterCombat(true);
            return;
        }

        if(navMode==NavCombatOnly){status="No enemies in range";return;}
        if(holdingPit){
            // A phase transition must not restore an old interaction route.
            if(!engagedBossId&&dist(player,spawnPoint)>18*18){
                setGoal(spawnPoint,GoalAreaRoom);
            }else if(hasLiveBoss&&liveBossId==engagedBossId&&dist(player,liveBossPos)>12*12){
                setGoal(liveBossPos,GoalLiveBoss);
            }else{
                hasGoal=false;goalKind=GoalNone;
                route->reset();
                status="Waiting for boss in arena";
                return;
            }
        }else if(doingDelirium){
            status="Activating Delirium Mirror";
            return;
        }else if(doingBreach){
            if(!breachActive||now<breachEntered+2000||same(player,wave)){
                status=!breachActive?"Waiting for Breach activation":"Waiting for Breach wave";
                return;
            }
            setGoal(wave,GoalMonster);
        }else{
            if(expPending){status="Checking Expedition action";return;}
            if(beginBreach(now,running))return;
            // Tier 5: Safe Interactions — Supplies, Chests, Strongboxes, Clasped Hands, Troves, Effigies.
            if(tryEnterInteract(now,5,running))return;

            // Tier 6: Wave-Spawning Mechanics — Breach / Abyss -> Essence -> Ritual / Incursion -> Expedition.
            if(tryEnterInteract(now,6,running))return;
            bool localExpedition=hasExpDetonator&&(expPlanPlaced||dist(player,expDetonatorPos)<=sq(interactRange));
            if(autoRoute&&!localExpedition&&tryEnterInteract(now,kDistantContent,running))return;
            if(prepareExpeditionStep()){
                intent=5;
                status=(expAction==1)?"Expedition: placing optimal charge":"Expedition: detonating charges";
                return;
            }

            if(autoRoute&&localExpedition&&tryEnterInteract(now,kDistantContent,running))return;
            if(navMode==NavBossOnly){
                updateVisitedCandidates();
                selectBossGoal();
            }else if(navMode==NavClear)selectClearGoal();
            else if(autoRoute)selectAutoGoal();
        }

        bool readyForBoss=!hasGoal||goalKind==GoalLiveBoss||goalKind==GoalAreaRoom||goalKind==GoalTile;
        if(autoRoute&&deferBoss&&readyForBoss){
            enterCombat(false);
            return;
        }
        if(!hasGoal){
            status=navMode==NavClear?"No monsters found":"Waiting for a boss location";
            return;
        }
        constexpr int arriveR=12;
        if(dist(player,goal)<=arriveR*arriveR){
            status="Reached destination";
            return;
        }

        advanceRoute(running);
        if(route->state<0){
            if(goalKind==GoalMonster||goalKind==GoalFrontier){
                grid.markAvoided(goal);
                hasGoal=false;goalKind=GoalNone;
                route->reset();
                status="Skipping unreachable destination";
                return;
            }
            if(goalKind==GoalLiveBoss&&scanNow>=failedGoalUntil)recoverFromStall();
            else if((goalKind==GoalAreaRoom||goalKind==GoalTile)&&scanNow>=failedGoalUntil){
                failedGoalUntil=scanNow+3000;
                recoverFromStall();
            }
            status="Destination unreachable";
            return;
        }
        if(route->state!=2){
            status="Planning route...";
            return;
        }

        Cell nextCell{};
        if(!route->step(grid,player,look,nextCell)){
            // A displacement can invalidate the old route. Replan once in
            // this scan so a short replacement path does not release movement.
            route->reset();
            route->begin(grid,player,goal);
            if(route->state==1)route->advance(grid,running?4500:1500);
            if(route->state!=2||!route->step(grid,player,look,nextCell)){
                status="Replanning route";
                return;
            }
        }

        // If the next waypoint steps straight into a ground effect, steer around it!
        if(avoidGroundEffects&&nHazard>0){
            bool waypointUnsafe=false;
            for(int i=0;i<nHazard;++i){
                float safeR=hazards[i].radius+4.f;
                if((float)dist(nextCell,hazards[i].p)<=safeR*safeR){waypointUnsafe=true;break;}
            }
            if(waypointUnsafe&&hasKiteAim){
                aimX=kiteAimX;aimY=kiteAimY;
                intent=2;
                status="Steering around ground effect";
                return;
            }
        }

        if(!project(nextCell)){
            status="Adjusting view projection";
            return;
        }
        intent=2;
        status=(goalKind==GoalMonster)?(hasDensePack?"Moving to dense pack":"Moving to monsters"):
               (goalKind==GoalFrontier?"Exploring map content":
               (goalKind==GoalLiveBoss?"Engaging map boss":"Navigating to boss"));
    }
};

struct RoutePoint {
    Cell p;
    float z;
};

// Immutable per-tick snapshot published from Logic (worker thread or sync fallback)
// to the render/input thread so DrawUI, DrawSettings, Marker.h, and InputDriver
// never contend with live scanning, component reads, or A* pathfinding.
struct PublishedFrame {
    ClickGuards guards{};
    uint64_t seq=0;
    uint64_t cmdAckSeq=0;
    U64 updatedAt=0,scannedAt=0;
    SnapshotAbi snap{};
    bool inMap=false;
    bool activeFlag=false;
    bool hasGoal=false;
    bool hostAutoActive=false;
    bool deathScreenOpen=false;
    bool playerUsingAbility=false;
    bool actionValid=false;
    U64 lastAbilityStart=0;
    bool playerMoving=false;
    int playerAnimId=0;
    int gamePathNodes=0;
    int barSkillCount=0;
    SkillBarSlot barSlots[16]={};

    char area[128]={};
    char areaName[128]={};
    const char* status="Idle";

    Cell player{},goal{};
    float goalZ=0.f;
    int goalKind=GoalNone;
    int intent=0;
    float aimX=0,aimY=0;
    float targetX=0,targetY=0; // monster position before projectile lead
    unsigned aimId=0;
    int aimRarity=0,aimTier=3;
    bool hasPlayerScreen=false;
    float playerScreenX=0,playerScreenY=0;
    float cachedScale=0;
    int localProjMode=0;

    int nHazard=0;
    Hazard hazards[Logic::kMaxHazards]={};
    bool evading=false;
    bool inHazard=false,incomingThreat=false,needKite=false,combatStrafe=false,shouldDodge=false;
    int damageBurstPct=0;
    bool hasKiteAim=false;
    float kiteAimX=0,kiteAimY=0;

    int nearbyLootCount=0;
    unsigned lootPickedCount=0;
    bool lootWaitActive=false;

    int nInteract=0;
    const char* contentSkip=nullptr;
    unsigned interactId=0;
    int interactKind=InteractNone;
    int interactDistSq=0;
    int interactAttemptsCur=0;
    float interactApproachX=0,interactApproachY=0;
    bool hasInteractApproachScreen=false;
    bool interactNeedsRoute=false;
    bool interactHasDirectScreen=false;
    bool interactHighValue=false;
    bool targetKnown=false,targeted=false,guardedChest=false;

    int expAction=0;
    int expTargetDistSq=0;
    int expPlanCount=0;
    int expPlanPlaced=0;
    bool expDetonated=false;

    static constexpr int kMaxRoutePts=64;
    RoutePoint routePts[kMaxRoutePts]={};
    int nRoutePts=0;
    int routeState=0;
    bool routeCoarseMode=false;
    int routePathCount=0;

    int radius=65;
    bool kiteEnabled=true;
    int kiteRange=32;
    bool interactEnabled=true;
    int interactRange=45;
    bool lootYieldEnabled=true;
    int lootRange=40;
    bool avoidGroundEffects=true;

    int densePackCount=0;
    int targetsCount=0,targetsRoomCount=0;
    int roomsTotal=0,roomsMatched=0,tiles=0,matched=0;
    bool sdkHasRooms=false,sdkHasGroundEffect=false,sdkHasActorAction=false;
    bool sdkHasPathfinding=false,sdkHasHeightGrid=false,sdkHasHostAuto=false;
    bool sdkHasUiFind=false,sdkHasInfoWindow=false,sdkHasOverlay=false,sdkHasEntityScanFlags=false;
    int nProbes=0;
    Logic::NearbyProbe probes[Logic::kMaxProbes]={};
    unsigned metaCacheHits=0,metaCacheMisses=0;
    unsigned localProjCalls=0,abiProjCalls=0;
    unsigned workerTicks=0;
    U64 workerLastMs=0;

    bool active()const{return activeFlag;}

    bool isSkillSlotReady(int slotIndex)const{
        if(slotIndex<0||slotIndex>=16)return true;
        const auto& s=barSlots[slotIndex];
        if(!s.valid)return true;
        if(!s.canBeUsed)return false;
        if(s.maxUses>0&&s.activeCooldowns>=s.maxUses)return false;
        return true;
    }

    const char* goalLabel()const{
        switch(goalKind){
            case GoalLiveBoss:   return "Boss entity";
            case GoalAreaRoom:   return "Boss room";
            case GoalTile:       return "Boss tile";
            case GoalMonster:    return "Monster pack";
            case GoalFrontier:   return "Unexplored map";
            case GoalInteract:   return "Map content";
            default:             return "None";
        }
    }

    bool worldToScreenFast(const HostAbi* h,float wx,float wy,float wz,float& sx,float& sy)const{
        if(localProjMode!=0)return Logic::projectMatrix(snap,localProjMode,wx,wy,wz,sx,sy);
        if(!h||!h->render.world_to_screen)return false;
        return h->render.world_to_screen(wx,wy,wz,&sx,&sy)!=0;
    }
};

static inline void fillPublishedFrame(const Logic& b,PublishedFrame& out,uint64_t seq,uint64_t cmdAckSeq,U64 now,unsigned wTicks=0,U64 wLastMs=0){
    out.seq=seq;
    out.cmdAckSeq=cmdAckSeq;
    out.updatedAt=now;
    out.scannedAt=b.scanNow;
    out.snap=b.snap;
    out.guards=b.guards;
    out.inMap=b.inMap;
    out.activeFlag=b.active();
    out.hasGoal=b.hasGoal;
    out.hostAutoActive=b.hostAutoActive;
    out.deathScreenOpen=b.deathScreenOpen;
    out.playerUsingAbility=b.playerUsingAbility;
    out.actionValid=b.actionValid;out.lastAbilityStart=b.lastAbilityStart;
    out.playerMoving=b.playerMoving;
    out.playerAnimId=b.playerAnimId;
    out.gamePathNodes=b.gamePathNodes;
    out.barSkillCount=b.barSkillCount;
    for(int i=0;i<16;++i)out.barSlots[i]=b.barSlots[i];

    copyText(out.area,sizeof(out.area),b.area);
    copyText(out.areaName,sizeof(out.areaName),b.areaName);
    out.status=b.status?b.status:"Idle";

    out.player=b.player;
    out.goal=b.goal;
    out.goalZ=b.hasGoal?b.terrainZ(b.goal):0.f;
    out.goalKind=b.goalKind;
    out.intent=b.intent;
    out.aimX=b.aimX;out.aimY=b.aimY;
    out.targetX=b.targetX;out.targetY=b.targetY;
    out.aimId=b.aimId;
    out.aimRarity=b.aimRarity;out.aimTier=b.aimTier;
    out.hasPlayerScreen=b.hasPlayerScreen;
    out.playerScreenX=b.playerScreenX;out.playerScreenY=b.playerScreenY;
    out.cachedScale=b.cachedScale;
    out.localProjMode=b.localProjMode;

    out.nHazard=b.nHazard;
    for(int i=0;i<b.nHazard&&i<Logic::kMaxHazards;++i)out.hazards[i]=b.hazards[i];
    out.inHazard=b.inHazard;
    out.incomingThreat=b.incomingThreat;
    out.evading=b.evading;
    out.needKite=b.needKite;
    out.combatStrafe=b.combatStrafe;
    out.shouldDodge=b.shouldDodge;
    out.damageBurstPct=b.damageBurstPct;
    out.hasKiteAim=b.hasKiteAim;
    out.kiteAimX=b.kiteAimX;out.kiteAimY=b.kiteAimY;

    out.nearbyLootCount=b.nearbyLootCount;
    out.lootPickedCount=b.lootPickedCount;
    out.lootWaitActive=b.lootWaitActive;

    out.nInteract=b.nInteract;
    out.contentSkip=b.contentSkip;
    out.interactId=b.interactId;
    out.interactKind=b.interactKind;
    out.interactDistSq=b.interactDistSq;
    out.interactAttemptsCur=b.interactId?b.interactAttempts(b.interactId,now):0;
    out.interactApproachX=b.interactApproachX;out.interactApproachY=b.interactApproachY;
    out.hasInteractApproachScreen=b.hasInteractApproachScreen;
    out.interactNeedsRoute=b.interactNeedsRoute;
    out.interactHasDirectScreen=b.interactHasDirectScreen;
    out.interactHighValue=b.interactHighValue;
    out.targetKnown=b.targetKnown;out.targeted=b.targeted;out.guardedChest=b.guardedChest;

    out.expAction=b.expAction;
    out.expTargetDistSq=b.expTargetDistSq;
    out.expPlanCount=b.expPlanCount;
    out.expPlanPlaced=b.expPlanPlaced;
    out.expDetonated=b.expDetonated;

    out.nRoutePts=0;
    out.routeState=b.route?b.route->state:0;
    out.routeCoarseMode=b.route?b.route->coarseMode:false;
    out.routePathCount=b.route?b.route->pathCount():0;
    if(b.inMap&&b.route&&out.routePathCount>=2){
        const int n=out.routePathCount;
        const int startIdx=low(b.route->index,n-1);
        const int stride=high(1,startIdx/48);
        for(int i=startIdx;i>=0&&out.nRoutePts<PublishedFrame::kMaxRoutePts;i-=stride){
            Cell c=b.route->pathCell(i);
            out.routePts[out.nRoutePts++]={c,b.terrainZ(c)};
            if(i>0&&i<stride)i=stride;
        }
    }

    out.radius=b.radius;
    out.kiteEnabled=b.kiteEnabled;
    out.kiteRange=b.kiteRange;
    out.interactEnabled=b.interactEnabled;
    out.interactRange=b.interactRange;
    out.lootYieldEnabled=b.lootYieldEnabled;
    out.lootRange=b.lootRange;
    out.avoidGroundEffects=b.avoidGroundEffects;

    out.densePackCount=b.densePackCount;
    out.targetsCount=b.targets.count;
    out.targetsRoomCount=b.targets.roomCount;
    out.roomsTotal=b.roomsTotal;
    out.roomsMatched=b.roomsMatched;
    out.tiles=b.tiles;
    out.matched=b.matched;
    out.sdkHasRooms=b.sdkHasRooms;
    out.sdkHasGroundEffect=b.sdkHasGroundEffect;
    out.sdkHasActorAction=b.sdkHasActorAction;
    out.sdkHasPathfinding=b.sdkHasPathfinding;
    out.sdkHasHeightGrid=b.sdkHasHeightGrid;
    out.sdkHasHostAuto=b.sdkHasHostAuto;
    out.sdkHasUiFind=b.sdkHasUiFind;
    out.sdkHasInfoWindow=b.sdkHasInfoWindow;
    out.sdkHasOverlay=b.sdkHasOverlay;
    out.sdkHasEntityScanFlags=b.sdkHasEntityScanFlags;

    out.nProbes=b.nProbes;
    for(int i=0;i<b.nProbes&&i<Logic::kMaxProbes;++i)out.probes[i]=b.probes[i];
    out.metaCacheHits=b.metaCacheHits;
    out.metaCacheMisses=b.metaCacheMisses;
    out.localProjCalls=b.localProjCalls;
    out.abiProjCalls=b.abiProjCalls;
    out.workerTicks=wTicks;
    out.workerLastMs=wLastMs;
}
