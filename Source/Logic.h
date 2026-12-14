#pragma once
#include "Route.h"
struct Hit {unsigned id;int d;float x,y; uintptr_t pos,target;};
struct Logic{
    const HostAbi* h;
    Targets targets;Grid grid;Route* route;
    SnapshotAbi snap;
    char area[128];U64 zone,lastScan,gridRetry;
    bool inMap,hasGoal,checkpoint,ambiguous;
    Cell player,goal,rawGoal;
    Hit hits[12];int nHit,tiles,matched;
    int radius,look;
    const char* status;
    float aimX,aimY;
    unsigned aimId;
    // 0 idle, 1 combat, 2 navigation
    int intent;
    void reset(){
        grid.clear();if(route)route->reset();
        area[0]=0;hasGoal=checkpoint=ambiguous=inMap=false;
        nHit=matched=tiles=intent=0;lastScan=gridRetry=0;zone=0;aimId=0;
    }
    bool readStr(uintptr_t a,char* out,int cap)const{
        if(!a)return false;
        size_t n=h->memory.read_string(a,nullptr,0);
        if(n<2||n>(size_t)cap)return false;
        out[0]=0;h->memory.read_string(a,out,n);out[n-1]=0;
        return *out!=0;
    }
    static int visitTile(const TgtLocationAbi* loc,void* user){
        auto& b=*(Logic*)user;
        if(!loc)return 1;
        ++b.tiles;
        char path[512];if(!b.readStr(loc->path_addr,path,512)||!b.targets.matches(path,b.area))return 1;
        if(loc->tile_x<0||loc->tile_y<0||loc->tile_x>360||loc->tile_y>360)return 1;
        Cell p{loc->tile_x*23+11,loc->tile_y*23+11};
        // Some hosts supply exact grid coordinates as well as the tile index.
        if(loc->x>=0&&loc->y>=0&&loc->x<b.grid.w&&loc->y<b.grid.h&&
            ((loc->tile_x==0&&loc->tile_y==0&&(loc->x>23||loc->y>23))||
             (ab(int(loc->x)-p.x)<11&&ab(int(loc->y)-p.y)<11)))
            p={int(loc->x),int(loc->y)};
        if(!b.grid.inside(p))return 1;
        if(!b.matched)b.rawGoal=p;
        else if(dist(p,b.rawGoal)>46*46)b.ambiguous=true;
        ++b.matched;return 1;
    }
    void setGoal(Cell p,bool fromCheckpoint){
        if(!grid.snap(p,35))return;
        if(!hasGoal||!same(p,goal)){goal=p;route->reset();}
        hasGoal=true;checkpoint=fromCheckpoint;
    }
    static int visitEntity(const EntityInfoAbi* e,const ComponentAddressesAbi* c,void* u){
        if(!e||!e->is_valid)return 1;
        auto& b=*(Logic*)u;
        if(!(e->grid_x>=0&&e->grid_y>=0&&e->grid_x<b.grid.w&&e->grid_y<b.grid.h))return 1;
        Cell p{int(e->grid_x),int(e->grid_y)};
        if(e->entity_type!=PSDK_ENTITY_TYPE_MONSTER){
            if(!b.checkpoint&&e->entity_type!=PSDK_ENTITY_TYPE_ITEM && e->path_addr){
                char buf[512];
                if(b.readStr(e->path_addr,buf,512)&&glob("Metadata/MiscellaneousObjects/Checkpoints/Checkpoint_Endgame_Boss*",buf))
                    b.setGoal(p,true);
            }
            return 1;
        }
        if(!c||!c->positioned||!c->targetable||e->is_sleeping||!e->id||e->hp_current<=0||
           e->entity_state!=PSDK_ENTITY_STATE_NONE)return 1;
        int d=dist(b.player,p);
        if(d>b.radius*b.radius||(b.nHit==12&&d>=b.hits[11].d)||!b.grid.clearLine(b.player,p))return 1;
        float x,y;
        if(!b.h->render.world_to_screen(e->world_x,e->world_y,e->world_z,&x,&y)||!b.safePoint(x,y))return 1;
        int i=low(b.nHit,11);
        while(i>0&&b.hits[i-1].d>d){b.hits[i]=b.hits[i-1];--i;}
        b.hits[i]={e->id,d,x,y,c->positioned,c->targetable};
        if(b.nHit<12)++b.nHit;
        return 1;
    }
    bool safePoint(float x,float y)const{
        return x>snap.screen_width*.08f&&x<snap.screen_width*.92f&&
               y>snap.screen_height*.10f&&y<snap.screen_height*.80f;
    }
    bool chooseEnemy(){
        for(int i=0;i<nHit;i++){
            const Hit& t=hits[i];PositionedAbi p{};TargetableAbi a{};
            if(!h->components.read_positioned(t.pos,&p)||!p.valid||p.is_friendly)continue;
            if(!h->components.read_targetable(t.target,&a)||!a.valid||!a.is_targetable||a.hidden_from_player)continue;
            aimX=t.x;aimY=t.y;aimId=t.id;return true;
        }
        return false;
    }
    bool project(Cell p){
        const auto& me=snap.player;
        float scale=snap.world_to_grid_convertor;
        if(scale>0&&scale<1)scale=1.f/scale;
        // Check the unit conversion against the player's known position.
        if(me.grid_x>40||me.grid_y>40||(!(scale>=1&&scale<50)&&(me.grid_x>4||me.grid_y>4))){
            float ratio=me.grid_x>me.grid_y?me.world_x/me.grid_x:me.world_y/me.grid_y;
            if(ratio>1&&ratio<50)scale=ratio;
        }
        if(!(scale>=1&&scale<50))return false;
        float dz=h->terrain.get_terrain_height(p.x,p.y)-h->terrain.get_terrain_height(player.x,player.y);
        if(!(dz>=-300&&dz<=300))return false;
        return h->render.world_to_screen(me.world_x+(p.x-me.grid_x)*scale,
            me.world_y+(p.y-me.grid_y)*scale,me.world_z+dz,&aimX,&aimY)&&safePoint(aimX,aimY);
    }
    bool active()const{
        return snap.is_attached&&snap.game_state==PSDK_GAME_STATE_IN_GAME&&snap.is_window_valid&&
           snap.game_window_foreground&&!snap.is_paused&&!snap.is_hideout&&!snap.is_town&&!snap.is_skill_tree_visible&&
           snap.player.is_valid&&snap.vitals.is_valid&&!snap.vitals.is_paused&&!snap.vitals.is_town_or_hideout&&
           snap.vitals.current_hp>0&&snap.screen_width>=800&&snap.screen_height>=600;
    }
    void update(U64 now){
        intent=0;aimId=0;
        if(!active()){status="Paused";return;}
        if(!inMap||zone!=snap.area_change_counter){
            reset();
            if(!h->get_area_id(area,sizeof(area))||!glob("Map*",area)){
                status="Waiting for an endgame map";return;
            }
            zone=snap.area_change_counter;inMap=true;
        }
        if(!grid.data){
            status="Waiting for terrain";if(now<gridRetry)return;
            gridRetry=now+1200;
            WalkableGridHandleAbi v{};h->terrain.get_walkable_grid(&v);
            bool success=grid.set(v);if(v.release)v.release(v.opaque);
            if(!success)return;
        }
        if(!(snap.player.grid_x>=0&&snap.player.grid_x<grid.w&&snap.player.grid_y>=0&&snap.player.grid_y<grid.h)){
            status="Player outside terrain";return;
        }
        player={int(snap.player.grid_x),int(snap.player.grid_y)};
        if(!grid.snap(player,3)){status="Waiting for walkable player cell";return;}
        if(!hasGoal&&(!lastScan||now-lastScan>=4000)){
            lastScan=now;matched=tiles=0;ambiguous=false;
            h->terrain.enumerate_tgt_locations(visitTile,this);
            if(matched&&!ambiguous)setGoal(rawGoal,false);
        }
        nHit=0;h->entities.enumerate(visitEntity,this);
        if(chooseEnemy()){intent=1;status="Target in range";return;}
        if(!hasGoal){status=ambiguous?"Ambiguous boss tiles":"Waiting for a boss tile or checkpoint";return;}
        if(dist(player,goal)<=12*12){status="At boss destination";return;}
        if(!route->state)route->begin(player,goal);
        if(route->state==1)route->advance(grid,2400);
        if(route->state!=2){status=route->state<0?"No reachable route":"Planning route";return;}
        Cell p{};
        if(!route->step(grid,player,look,p)){route->reset();status="Replanning";return;}
        if(!project(p)){status="Route point outside view";return;}
        intent=2;status="Route ready";
    }
};

