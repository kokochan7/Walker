#pragma once
#include "Route.h"

struct Hit {
    unsigned id;
    int d;
    int score; // lower is higher priority
    int rarity;
    int subtype;
    Cell p;
    float x,y;
    uintptr_t pos,target,actor;
};

struct Hazard {
    Cell p;
    float radius;   // grid cells
    float wx,wy,wz; // world coords for visual warning ring
    char type[32];
};

struct GoalCand {
    Cell p;
    int kind; // GoalAreaRoom / GoalTile
    bool visited;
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
    NavAuto = 0,         // Boss/Room/Tile -> Nearest Monster -> Unexplored Frontier
    NavBossOnly = 1,     // Boss/Room/Tile/Checkpoint only
    NavClearExplore = 2, // Nearest Monster -> Unexplored Frontier
    NavCombatOnly = 3,   // Combat casting only (no walking)
};

enum GoalKind : int {
    GoalNone = 0,
    GoalLiveBoss = 1,
    GoalCheckpoint = 2,
    GoalAreaRoom = 3,
    GoalTile = 4,
    GoalMonster = 5,
    GoalFrontier = 6,
};

struct Logic {
    const HostAbi* h=nullptr;
    Targets targets{};
    Grid grid{};
    Route* route=nullptr;
    SnapshotAbi snap{};

    char area[128]={};
    char areaName[128]={};
    U64 zone=0,lastScan=0,gridRetry=0,skillScanAt=0,uiScanAt=0;
    U64 roomRevision=0;
    bool inMap=false,hasGoal=false,checkpoint=false,ambiguous=false;
    bool areaDirty=false; // set by EventsService AREA_CHANGE callback
    bool endgameOnly=false;
    int navMode=NavAuto;

    // Kiting, Ground Effect & Dodge Roll configuration synced from WalkerConfig
    bool kiteEnabled=true;
    int kiteRange=32;
    bool avoidGroundEffects=true;
    bool dodgeEnabled=true;
    int dodgeDamagePct=12;
    bool dodgeOnHazard=true;
    bool dodgeOnThreat=true;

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

    // Live player action / UI / skill state from SDK v6
    bool playerUsingAbility=false;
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
    bool tookDamageBurst=false;
    bool needKite=false;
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

    // Goal tracking (supports multiple boss room/tile candidates without deadlocking)
    static constexpr int kMaxCands=8;
    GoalCand cands[kMaxCands]={};
    int candCount=0;
    int goalKind=GoalNone;
    Cell player{},goal{},rawGoal{};
    Cell liveBossPos{},checkpointPos{},nearestMonsterPos{};
    bool hasLiveBoss=false,hasCheckpoint=false,hasNearestMonster=false;
    int nearestMonsterDist=0x3fffffff;
    int roomsTotal=0,roomsMatched=0;

    // Combat candidates
    static constexpr int kMaxHits=16;
    Hit hits[kMaxHits]={};
    int nHit=0,tiles=0,matched=0;
    int radius=65,look=24;
    const char* status="Idle";
    float aimX=0,aimY=0;
    float playerScreenX=0,playerScreenY=0;
    bool hasPlayerScreen=false;
    unsigned aimId=0,stickyId=0;
    int aimRarity=0;
    // 0 idle, 1 combat, 2 navigation / hazard evasion
    int intent=0;
    float cachedScale=0;

    void detectCapabilities(){
        sdkHasAreaId       = HAS_HOST_TAIL(h, get_area_id);
        sdkHasRooms        = HAS_HOST_TAIL(h, enumerate_area_rooms);
        sdkHasActorAction  = HAS_HOST_TAIL(h, read_actor_action);
        sdkHasPathfinding  = HAS_HOST_TAIL(h, read_pathfinding);
        sdkHasHostAuto     = HAS_HOST_TAIL(h, get_host_automation_active);
        sdkHasUiFind       = HAS_HOST_TAIL(h, ui_find_elements);
        sdkHasInfoWindow   = HAS_HOST_TAIL(h, info_window_begin) && HAS_HOST_TAIL(h, info_window_end);
        sdkHasHeightGrid   = h && h->terrain.get_height_grid != nullptr;
        sdkHasGroundEffect = HAS_HOST_TAIL(h, read_ground_effect);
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
        area[0]=0;areaName[0]=0;
        hasGoal=checkpoint=ambiguous=inMap=false;
        hasLiveBoss=hasCheckpoint=hasNearestMonster=false;
        nearestMonsterDist=0x3fffffff;
        candCount=0;goalKind=GoalNone;
        roomsTotal=roomsMatched=0;roomRevision=0;
        nHit=nHazard=matched=tiles=intent=0;
        lastScan=gridRetry=skillScanAt=uiScanAt=0;
        zone=0;aimId=stickyId=0;aimRarity=0;
        cachedScale=0;areaDirty=false;
        playerUsingAbility=playerMoving=deathScreenOpen=hostAutoActive=false;
        playerAnimId=0;gamePathNodes=0;barSkillCount=0;
        inHazard=incomingThreat=tookDamageBurst=needKite=shouldDodge=false;
        dodgeReason=nullptr;hasKiteAim=false;prevKiteDx=prevKiteDy=0;
        closestEnemyDistSq=0x3fffffff;closeEnemyCount=0;closestEnemyIsBoss=false;
        peakPool=0;peakPoolAt=0;damageBurstPct=0;
    }

    bool readStr(uintptr_t a,char* out,int cap)const{
        if(!a||!h||!h->memory.read_string)return false;
        size_t n=h->memory.read_string(a,nullptr,0);
        if(n<2||n>(size_t)cap)return false;
        out[0]=0;h->memory.read_string(a,out,n);out[n-1]=0;
        return *out!=0;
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

    void addCandidate(Cell p,int kind){
        if(!grid.inside(p))return;
        if(!grid.snap(p,35))return;
        for(int i=0;i<candCount;++i){
            if(dist(cands[i].p,p)<=36*36){
                if(kind<cands[i].kind){cands[i].p=p;cands[i].kind=kind;}
                return;
            }
        }
        if(candCount<kMaxCands){
            cands[candCount++]={p,kind,false};
        }
    }

    static int visitRoom(const AreaRoomAbi* room,void* user){
        auto& b=*(Logic*)user;
        if(!room||!room->name)return 1;
        ++b.roomsTotal;
        if(!b.targets.matchesRoom(room->name,b.area))return 1;
        int gx=int(room->grid_x+0.5f),gy=int(room->grid_y+0.5f);
        if(gx<=0&&gy<=0&&(room->max_tile_x>0||room->max_tile_y>0)){
            gx=((room->min_tile_x+room->max_tile_x)/2)*23+11;
            gy=((room->min_tile_y+room->max_tile_y)/2)*23+11;
        }
        Cell p{gx,gy};
        if(!b.grid.inside(p))return 1;
        ++b.roomsMatched;
        b.addCandidate(p,GoalAreaRoom);
        return 1;
    }

    static int visitTile(const TgtLocationAbi* loc,void* user){
        auto& b=*(Logic*)user;
        if(!loc)return 1;
        ++b.tiles;
        char path[512];
        if(!b.readStr(loc->path_addr,path,512)||!b.targets.matches(path,b.area))return 1;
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
        if(!grid.snap(p,35))return;
        bool movedFar=!hasGoal||dist(p,goal)>(kind==GoalMonster||kind==GoalLiveBoss?8*8:2*2);
        if(movedFar){
            goal=p;
            if(route)route->reset();
        }
        hasGoal=true;
        goalKind=kind;
        checkpoint=(kind==GoalCheckpoint);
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
        return glob("*consecrated*",typeId)||glob("*heal*",typeId)||
               glob("*ally*",typeId)||glob("*friendly*",typeId)||glob("*shrine*",typeId);
    }

    static int visitEntity(const EntityInfoAbi* e,const ComponentAddressesAbi* c,void* u){
        if(!e||!e->is_valid)return 1;
        auto& b=*(Logic*)u;
        if(!(e->grid_x>=0&&e->grid_y>=0&&e->grid_x<b.grid.w&&e->grid_y<b.grid.h))return 1;
        Cell p{int(e->grid_x),int(e->grid_y)};

        if(e->entity_type!=PSDK_ENTITY_TYPE_MONSTER){
            int d=dist(b.player,p);
            // 1. Delirium bomb hazard detection
            if(b.avoidGroundEffects&&e->entity_type==PSDK_ENTITY_TYPE_DELIRIUM_BOMB&&d<=60*60){
                b.addHazard(p,16.f,e->world_x,e->world_y,e->world_z,"DeliriumBomb");
                return 1;
            }
            if(e->entity_type==PSDK_ENTITY_TYPE_ITEM||e->entity_type==PSDK_ENTITY_TYPE_PLAYER)return 1;
            if(e->path_addr){
                char buf[512];
                // Read path only for checkpoint discovery or nearby ground-effect hazards.
                bool wantHazard=b.avoidGroundEffects&&b.nHazard<kMaxHazards&&d<=55*55;
                if((!b.hasCheckpoint||wantHazard)&&b.readStr(e->path_addr,buf,512)){
                    if(!b.hasCheckpoint&&glob("Metadata/MiscellaneousObjects/Checkpoints/Checkpoint_Endgame_Boss*",buf)){
                        b.checkpointPos=p;
                        b.hasCheckpoint=true;
                    }
                    if(wantHazard&&(glob("*visibleservergroundeffect*",buf)||glob("*ground_effects*",buf)||glob("*volatile*",buf))){
                        float scale=(b.cachedScale>=1.f&&b.cachedScale<50.f)?b.cachedScale:10.87f;
                        float rGrid=14.f;
                        char typeName[32]={};
                        bool skip=false;
                        if(b.sdkHasGroundEffect&&e->address){
                            GroundEffectAbi ge{};
                            if(b.h->read_ground_effect(e->address,&ge)&&ge.valid){
                                b.readWStrNarrow(ge.type_id_addr,typeName,sizeof(typeName));
                                if(isFriendlyGroundEffect(typeName))skip=true;
                                if(ge.radius>10.f)rGrid=clampf(ge.radius/scale,8.f,38.f);
                            }
                        }
                        if(!skip)b.addHazard(p,rGrid,e->world_x,e->world_y,e->world_z,typeName[0]?typeName:"GroundEffect");
                    }
                }
            }
            return 1;
        }

        // Monster filtering: skip invalid, dead, sleeping, or friendly/useless states.
        if(!c||!c->positioned||!c->targetable||e->is_sleeping||!e->id||e->hp_current<=0||
           e->entity_state==PSDK_ENTITY_STATE_MONSTER_FRIENDLY||
           e->entity_state==PSDK_ENTITY_STATE_USELESS||
           e->entity_state==PSDK_ENTITY_STATE_PINNACLE_BOSS_HIDDEN)return 1;

        int d=dist(b.player,p);

        // Track live Boss / Pinnacle Boss / POI Monster for direct navigation.
        bool isBoss=(e->entity_subtype==PSDK_ENTITY_SUBTYPE_PINNACLE_BOSS||
                     e->entity_subtype==PSDK_ENTITY_SUBTYPE_POI_MONSTER||
                     e->rarity>=3);
        if(isBoss&&(!b.hasLiveBoss||d<dist(b.player,b.liveBossPos))){
            b.liveBossPos=p;
            b.hasLiveBoss=true;
        }

        // Track nearest loaded hostile monster for chase/clear navigation fallback.
        if(d<b.nearestMonsterDist&&d>8*8){
            b.nearestMonsterDist=d;
            b.nearestMonsterPos=p;
            b.hasNearestMonster=true;
        }

        // Combat candidate check within cast radius.
        if(d>b.radius*b.radius)return 1;
        if(!b.grid.clearSpellLine(b.player,p))return 1;

        int score=d;
        if(isBoss)score=score*6/10;
        else if(e->rarity==2)score=score*8/10;
        if(e->id==b.stickyId)score=score*85/100;

        if(b.nHit==kMaxHits&&score>=b.hits[kMaxHits-1].score)return 1;

        float sx=0,sy=0;
        if(!b.h->render.world_to_screen(e->world_x,e->world_y,e->world_z,&sx,&sy)||!b.safePoint(sx,sy))return 1;

        int i=low(b.nHit,kMaxHits-1);
        while(i>0&&b.hits[i-1].score>score){b.hits[i]=b.hits[i-1];--i;}
        b.hits[i]={e->id,d,score,e->rarity,e->entity_subtype,p,sx,sy,c->positioned,c->targetable,c->actor};
        if(b.nHit<kMaxHits)++b.nHit;
        return 1;
    }

    bool safePoint(float x,float y)const{
        return x>snap.screen_width*.06f&&x<snap.screen_width*.94f&&
               y>snap.screen_height*.08f&&y<snap.screen_height*.82f;
    }

    bool chooseEnemy(){
        closestEnemyDistSq=0x3fffffff;
        closeEnemyCount=0;
        closestEnemyIsBoss=false;
        incomingThreat=false;

        bool picked=false;
        int checkedActors=0;

        for(int i=0;i<nHit;i++){
            const Hit& t=hits[i];
            PositionedAbi p{};TargetableAbi a{};
            if(!h->components.read_positioned(t.pos,&p)||!p.valid||p.is_friendly)continue;
            if(!h->components.read_targetable(t.target,&a)||!a.valid||!a.is_targetable||a.hidden_from_player)continue;

            if(!picked){
                aimX=t.x;aimY=t.y;aimId=t.id;stickyId=t.id;aimRarity=t.rarity;
                picked=true;
            }
            if(t.d<closestEnemyDistSq){
                closestEnemyDistSq=t.d;
                closestEnemyIsBoss=(t.rarity>=2||t.subtype==PSDK_ENTITY_SUBTYPE_PINNACLE_BOSS);
            }
            if(t.d<=16*16)++closeEnemyCount;

            // Check enemy ActorAction for incoming targeted attacks / boss slams (SDK v6 tail).
            if(dodgeOnThreat&&sdkHasActorAction&&t.actor&&checkedActors<4&&t.d<=30*30){
                ++checkedActors;
                ActorActionAbi aa{};
                if(h->read_actor_action(t.actor,&aa)&&aa.valid&&(aa.flags&0x800)){
                    Cell dest{aa.dest_x,aa.dest_y};
                    bool aimedAtPlayer=(aa.dest_x>0||aa.dest_y>0)&&dist(dest,player)<=14*14;
                    bool closeBossCast=(t.rarity>=2&&t.d<=20*20);
                    if(aimedAtPlayer||closeBossCast)incomingThreat=true;
                }
            }
        }
        if(!picked){stickyId=0;aimRarity=0;}
        return picked;
    }

    void trackDamageBurst(U64 now){
        tookDamageBurst=false;
        damageBurstPct=0;
        int curPool=high(0,snap.vitals.current_hp)+high(0,snap.vitals.current_es);
        int maxPool=high(0,snap.vitals.max_hp)+high(0,snap.vitals.max_es);
        if(maxPool<=0)return;
        if(!peakPoolAt||curPool>=peakPool||now-peakPoolAt>320){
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
            if(h->render.world_to_screen(
                me.world_x+(cur.x-me.grid_x)*scale,
                me.world_y+(cur.y-me.grid_y)*scale,
                me.world_z+dz,&sx,&sy)){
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

    // Evaluate ground hazards, enemy spacing, and Dodge Roll triggers, then pick the
    // safest walkable escape/kiting cell around the player (never backs into walls or hazards).
    void evaluateKiteAndDodge(){
        inHazard=false;
        hasKiteAim=false;
        needKite=false;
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

        needKite=kiteEnabled&&(closestEnemyDistSq<kiteRange*kiteRange);

        if(dodgeEnabled){
            if(tookDamageBurst){
                shouldDodge=true;dodgeReason="Burst damage";
            }else if(dodgeOnHazard&&inHazard){
                shouldDodge=true;dodgeReason="Ground effect";
            }else if(dodgeOnThreat&&incomingThreat){
                shouldDodge=true;dodgeReason="Incoming attack";
            }else if(dodgeOnThreat&&(closeEnemyCount>=2||(closestEnemyIsBoss&&closestEnemyDistSq<=15*15))){
                shouldDodge=true;dodgeReason="Crowded / Boss close";
            }
        }

        if(!inHazard&&!needKite&&!shouldDodge){
            prevKiteDx=prevKiteDy=0;
            return;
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
        bool found=false;

        for(int dIdx=0;dIdx<8;++dIdx){
            // Try 14 cells first, fall back to 9 cells in narrow corridors.
            Cell q{};
            bool ok=false;
            const int steps[2]={14,9};
            for(int s:steps){
                int step=(kDirs[dIdx][0]&&kDirs[dIdx][1])?(s*7/10):s;
                Cell cand{player.x+kDirs[dIdx][0]*step,player.y+kDirs[dIdx][1]*step};
                if(grid.inside(cand)&&grid.clearLine(player,cand)){q=cand;ok=true;break;}
            }
            if(!ok)continue;

            float score=0.f;
            // Open-space bonus prevents kiting into corners/walls.
            if(grid.coarseClear({q.x/2,q.y/2}))score+=18.f;

            // Ground Effect avoidance (highest priority!).
            if(avoidGroundEffects){
                for(int i=0;i<nHazard;++i){
                    float dCand=sqrtf((float)dist(q,hazards[i].p));
                    float safeR=hazards[i].radius+6.f;
                    if(dCand<safeR){
                        score-=(safeR-dCand)*16.f;
                    }else{
                        score+=clampf(dCand-safeR,0.f,16.f)*1.5f;
                    }
                }
            }

            // Enemy spacing (create distance from close enemies while orbiting within cast radius).
            int eCount=low(nHit,6);
            for(int i=0;i<eCount;++i){
                float dCur=sqrtf((float)dist(player,hits[i].p));
                float dCand=sqrtf((float)dist(q,hits[i].p));
                float w=(hits[i].rarity>=2||hits[i].subtype==PSDK_ENTITY_SUBTYPE_PINNACLE_BOSS)?1.6f:1.0f;
                if(dCur<(float)kiteRange){
                    score+=(dCand-dCur)*3.8f*w;
                }
                if(!inHazard&&dCand>(float)radius*0.92f){
                    score-=(dCand-(float)radius*0.92f)*1.4f;
                }
            }

            // Momentum continuity keeps orbital kiting smooth instead of jittering.
            if(prevKiteDx!=0.f||prevKiteDy!=0.f){
                score+=(kNorm[dIdx][0]*prevKiteDx+kNorm[dIdx][1]*prevKiteDy)*6.f;
            }

            if(score>bestScore){
                bestScore=score;bestCell=q;
                bestNx=kNorm[dIdx][0];bestNy=kNorm[dIdx][1];
                found=true;
            }
        }

        if(found&&projectCell(bestCell,kiteAimX,kiteAimY)){
            kiteCell=bestCell;
            hasKiteAim=true;
            prevKiteDx=bestNx;prevKiteDy=bestNy;
        }
    }

    bool active()const{
        return snap.is_attached&&snap.game_state==PSDK_GAME_STATE_IN_GAME&&snap.is_window_valid&&
           !snap.is_paused&&!snap.is_hideout&&!snap.is_town&&!snap.is_skill_tree_visible&&
           snap.player.is_valid&&snap.vitals.is_valid&&!snap.vitals.is_paused&&!snap.vitals.is_town_or_hideout&&
           snap.vitals.current_hp>0&&!deathScreenOpen&&snap.screen_width>=640&&snap.screen_height>=480;
    }

    void refreshPlayerTelemetry(U64 now){
        hostAutoActive=sdkHasHostAuto&&h->get_host_automation_active()!=0;

        hasPlayerScreen=h->render.world_to_screen(
            snap.player.world_x,snap.player.world_y,snap.player.world_z,
            &playerScreenX,&playerScreenY)!=0;

        playerUsingAbility=false;
        playerMoving=false;
        playerAnimId=0;
        if(snap.player_components.actor){
            if(sdkHasActorAction){
                ActorActionAbi aa{};
                if(h->read_actor_action(snap.player_components.actor,&aa)&&aa.valid){
                    playerUsingAbility=(aa.flags&0x800)!=0;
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

    void updateVisitedCandidates(){
        for(int i=0;i<candCount;++i){
            if(!cands[i].visited&&dist(player,cands[i].p)<=18*18){
                cands[i].visited=true;
            }
        }
    }

    void selectNavigationGoal(){
        if(hasLiveBoss&&dist(player,liveBossPos)>14*14){
            setGoal(liveBossPos,GoalLiveBoss);
            return;
        }
        if(navMode==NavAuto||navMode==NavBossOnly){
            if(hasCheckpoint&&dist(player,checkpointPos)>14*14){
                setGoal(checkpointPos,GoalCheckpoint);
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
        }
        if(navMode==NavBossOnly){
            hasGoal=false;goalKind=GoalNone;
            return;
        }
        if(hasNearestMonster){
            setGoal(nearestMonsterPos,GoalMonster);
            return;
        }
        if(hasGoal&&goalKind==GoalFrontier&&dist(player,goal)>20*20&&route&&route->state>=0){
            return;
        }
        Cell frontier{};
        if(grid.findFrontier(player,frontier)){
            setGoal(frontier,GoalFrontier);
        }else{
            hasGoal=false;goalKind=GoalNone;
        }
    }

    void recoverFromStall(){
        if(goalKind==GoalFrontier){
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
            case GoalCheckpoint: return "Boss checkpoint";
            case GoalAreaRoom:   return "Boss room";
            case GoalTile:       return "Boss tile";
            case GoalMonster:    return "Monster pack";
            case GoalFrontier:   return "Unexplored area";
            default:             return "None";
        }
    }

    void update(U64 now,bool running=false){
        intent=0;aimId=0;
        if(!h)return;

        refreshPlayerTelemetry(now);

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

        resolveScale();
        trackDamageBurst(now);
        grid.markVisited(player,44);
        scanDestinations(now);

        // Single-pass entity scan for combat targets, ground effects, checkpoints, and nearest monster.
        nHit=0;
        nHazard=0;
        hasLiveBoss=false;
        hasNearestMonster=false;
        nearestMonsterDist=0x3fffffff;
        h->entities.enumerate(visitEntity,this);

        bool hasEnemy=chooseEnemy();
        evaluateKiteAndDodge();

        if(hasEnemy){
            intent=1;
            if(inHazard)status="Kiting out of ground effect";
            else if(needKite)status=aimRarity>=3?"Kiting boss":"Kiting & casting";
            else status=aimRarity>=3?"Engaging boss":"Engaging target";
            return;
        }

        // Standing inside a ground effect with no enemy in range: immediately evade out!
        if(inHazard&&hasKiteAim&&navMode!=NavCombatOnly){
            aimX=kiteAimX;aimY=kiteAimY;
            intent=2;
            status="Evading ground effect";
            return;
        }

        if(navMode==NavCombatOnly){
            status="No enemies in range";
            return;
        }

        updateVisitedCandidates();
        selectNavigationGoal();

        if(!hasGoal){
            status=(navMode==NavBossOnly)?"Boss reached / no boss goal":"Area fully explored";
            return;
        }
        if(dist(player,goal)<=12*12){
            if(goalKind==GoalFrontier){
                grid.markVisited(goal,32);
                hasGoal=false;goalKind=GoalNone;
            }
            status="Reached destination";
            return;
        }

        if(!route->state)route->begin(grid,player,goal);
        if(route->state==1)route->advance(grid,running?4500:1500);
        if(route->state<0){
            if(goalKind==GoalFrontier){
                grid.markAvoided(goal);
                hasGoal=false;goalKind=GoalNone;
                route->reset();
                status="Skipping unreachable frontier";
                return;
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
            route->reset();
            status="Replanning route";
            return;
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
        status=(goalKind==GoalFrontier)?"Exploring map":
               (goalKind==GoalMonster)?"Moving to monsters":"Navigating to boss";
    }
};
