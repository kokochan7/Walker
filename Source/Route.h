#pragma once
#include "Targets.h"

struct Grid{
    unsigned char* data=nullptr;
    int w=0,h=0;

    // Optional cached terrain height grid (1 float/cell) for O(1) Z lookups.
    float* heights=nullptr;
    int hw=0,hh=0;

    // 2x2 coarse walkability + clearance grid for fast hierarchical A*.
    // bit 0: all 4 fine sub-cells walkable (zero wall clipping)
    // bit 1: coarse cell and its 4 cardinal neighbors are coarse-walkable (interior clearance)
    unsigned char* coarse=nullptr;
    int cw=0,ch=0;

    // Coarse 16x16 chunk exploration map: 0=unvisited walkable, 1=visited, 2=avoided/stalled, 3=unwalkable void.
    unsigned char* visited=nullptr;
    int vw=0,vh=0;

    void clear(){
        free(data);data=nullptr;w=h=0;
        free(heights);heights=nullptr;hw=hh=0;
        free(coarse);coarse=nullptr;cw=ch=0;
        free(visited);visited=nullptr;vw=vh=0;
    }

    bool set(const WalkableGridHandleAbi& g){
        clear();
        if(!g.data||g.width<2||g.height<2||(g.width&1)||g.width>8192||g.height>8192)return false;
        int bytes=(g.width/2)*g.height;
        data=(unsigned char*)malloc(bytes);
        if(!data)return false;
        memcpy(data,g.data,bytes);
        w=g.width;h=g.height;
        buildCoarse();
        buildVisited();
        return true;
    }

    bool setHeight(const HeightGridHandleAbi& g){
        free(heights);heights=nullptr;hw=hh=0;
        if(!g.data||g.width<2||g.height<2||g.width>8192||g.height>8192)return false;
        size_t count=(size_t)g.width*(size_t)g.height;
        heights=(float*)malloc(count*sizeof(float));
        if(!heights)return false;
        memcpy(heights,g.data,count*sizeof(float));
        hw=g.width;hh=g.height;
        return true;
    }

    bool heightAt(Cell p,float& out)const{
        if(!heights||p.x<0||p.y<0||p.x>=hw||p.y>=hh)return false;
        out=heights[(size_t)p.y*(size_t)hw+(size_t)p.x];
        return true;
    }

    bool inside(Cell p)const{return p.x>=0&&p.x<w&&p.y>=0&&p.y<h;}
    bool walk(Cell p)const{
        return inside(p)&&((data[(p.y*w+p.x)/2]>>((p.x&1)*4))&15);
    }

    bool coarseInside(Cell c)const{return coarse&&c.x>=0&&c.x<cw&&c.y>=0&&c.y<ch;}
    bool coarseWalk(Cell c)const{return coarseInside(c)&&(coarse[c.y*cw+c.x]&1)!=0;}
    bool coarseClear(Cell c)const{return coarseInside(c)&&(coarse[c.y*cw+c.x]&2)!=0;}

    bool coarseAllowed(Cell a,Cell b)const{
        return coarseWalk(b)&&(a.x==b.x||a.y==b.y||(coarseWalk({a.x,b.y})&&coarseWalk({b.x,a.y})));
    }

    void buildCoarse(){
        cw=w/2;ch=h/2;
        if(cw<1||ch<1)return;
        coarse=(unsigned char*)calloc((size_t)cw*(size_t)ch,1);
        if(!coarse){cw=ch=0;return;}
        for(int cy=0;cy<ch;++cy){
            const int y0=cy*2,y1=y0+1;
            const unsigned char* r0=data+(size_t)y0*(size_t)(w/2);
            const unsigned char* r1=data+(size_t)y1*(size_t)(w/2);
            unsigned char* dst=coarse+(size_t)cy*(size_t)cw;
            for(int cx=0;cx<cw;++cx){
                // Packed 4-bit layout: byte cx holds even x=cx*2 (low nibble) and odd x=cx*2+1 (high nibble).
                unsigned char b0=r0[cx],b1=r1[cx];
                if((b0&0x0F)&&(b0&0xF0)&&(b1&0x0F)&&(b1&0xF0))dst[cx]=1;
            }
        }
        // Pass 2: mark interior cells whose 4 cardinal coarse neighbors are also walkable.
        for(int cy=1;cy<ch-1;++cy){
            for(int cx=1;cx<cw-1;++cx){
                int idx=cy*cw+cx;
                if((coarse[idx]&1)&&(coarse[idx-1]&1)&&(coarse[idx+1]&1)&&
                   (coarse[idx-cw]&1)&&(coarse[idx+cw]&1))
                    coarse[idx]|=2;
            }
        }
    }

    void buildVisited(){
        vw=(w+15)/16;vh=(h+15)/16;
        if(vw<1||vh<1)return;
        visited=(unsigned char*)calloc((size_t)vw*(size_t)vh,1);
        if(!visited){vw=vh=0;return;}
        const int rowBytes=w/2;
        for(int cy=0;cy<vh;++cy){
            const int y0=cy*16,y1=low(h-1,y0+15);
            for(int cx=0;cx<vw;++cx){
                const int x0=cx*16,x1=low(w-1,x0+15);
                const int bx0=x0/2,bx1=x1/2;
                const unsigned char lastMask=(x1&1)?0xFFu:0x0Fu;
                bool anyWalkable=false;
                for(int y=y0;y<=y1&&!anyWalkable;++y){
                    const unsigned char* row=data+(size_t)y*(size_t)rowBytes;
                    for(int bx=bx0;bx<=bx1;++bx){
                        unsigned char v=(bx<bx1)?row[bx]:(row[bx]&lastMask);
                        if(v){anyWalkable=true;break;}
                    }
                }
                if(!anyWalkable)visited[cy*vw+cx]=3;
            }
        }
    }

    void markVisited(Cell p,int radiusCells=62){
        if(!visited)return;
        int cr=high(1,(radiusCells+15)/16);
        int cx0=high(0,p.x/16-cr),cx1=low(vw-1,p.x/16+cr);
        int cy0=high(0,p.y/16-cr),cy1=low(vh-1,p.y/16+cr);
        int r2=radiusCells*radiusCells;
        for(int cy=cy0;cy<=cy1;++cy){
            int wy=cy*16+8;
            for(int cx=cx0;cx<=cx1;++cx){
                int wx=cx*16+8;
                if(dist(p,{wx,wy})<=r2){
                    unsigned char& v=visited[cy*vw+cx];
                    if(v==0)v=1;
                }
            }
        }
    }

    void markAvoided(Cell p){
        if(!visited)return;
        int cx=p.x/16,cy=p.y/16;
        if(cx>=0&&cx<vw&&cy>=0&&cy<vh)visited[cy*vw+cx]=2;
    }

    bool chunkAvoided(Cell p)const{
        return visited&&inside(p)&&visited[(p.y/16)*vw+p.x/16]==2;
    }

    bool chunkVisited(Cell p)const{
        if(!visited)return false;
        int cx=p.x/16,cy=p.y/16;
        return cx>=0&&cx<vw&&cy>=0&&cy<vh&&visited[cy*vw+cx]!=0;
    }

    // Find best unvisited walkable frontier chunk while minimizing backtracking:
    // prefers large unexplored regions (more unvisited neighbor chunks) and chunks ahead of the
    // player's current travel heading rather than U-turning for tiny 1-chunk slivers behind them.
    bool findFrontier(Cell player,Cell& out,float headX=0.f,float headY=0.f)const{
        return findFrontier(player,out,headX,headY,[](Cell){return true;});
    }

    template<class Accept>
    bool findFrontier(Cell player,Cell& out,float headX,float headY,Accept accept)const{
        if(!visited||!data)return false;
        float bestScore=1e18f;
        Cell best{};
        bool found=false;
        int px=player.x/16,py=player.y/16;
        float hLen=sqrtf(headX*headX+headY*headY);
        bool hasHeading=(hLen>0.25f);
        float hnx=hasHeading?(headX/hLen):0.f;
        float hny=hasHeading?(headY/hLen):0.f;

        for(int cy=0;cy<vh;++cy){
            for(int cx=0;cx<vw;++cx){
                if(visited[cy*vw+cx]!=0)continue;
                int dcx=cx-px,dcy=cy-py;
                int d2=sq(dcx)+sq(dcy);
                if(d2<4)continue; // skip chunks already inside immediate reveal radius
                float dChunk=sqrtf((float)d2);
                // Quick lower-bound prune before checking chunk walkability
                if(found&&dChunk*0.42f>=bestScore)continue;

                // Count unvisited neighbor chunks in 3x3 ring (large open frontier vs isolated 1-chunk sliver)
                int unvisNbr=0;
                for(int ny=high(0,cy-1);ny<=low(vh-1,cy+1);++ny){
                    for(int nx=high(0,cx-1);nx<=low(vw-1,cx+1);++nx){
                        if((nx!=cx||ny!=cy)&&visited[ny*vw+nx]==0)++unvisNbr;
                    }
                }

                // Prefer real unexplored regions over tiny 1-chunk corner slivers, and prefer moving forward
                float score=dChunk;
                if(unvisNbr>=5)score*=0.62f;
                else if(unvisNbr>=3)score*=0.78f;
                else if(unvisNbr==0)score*=1.75f; // isolated edge sliver: only visit last!

                if(hasHeading){
                    float dot=((float)dcx*hnx+(float)dcy*hny)/dChunk; // -1 (behind) .. +1 (ahead)
                    // Strong preference for continuing forward, penalty for U-turning back into explored space
                    score*=(1.0f-0.32f*dot);
                }

                if(score>=bestScore)continue;
                Cell c{low(w-1,cx*16+8),low(h-1,cy*16+8)};
                if((walk(c)||snapChunk(cx*16,cy*16,c))&&accept(c)){
                    bestScore=score;best=c;found=true;
                }
            }
        }
        if(found)out=best;
        return found;
    }

    bool snapChunk(int x0,int y0,Cell& out)const{
        int x1=low(w-1,x0+15),y1=low(h-1,y0+15);
        for(int y=y0+2;y<=y1;y+=3){
            for(int x=x0+2;x<=x1;x+=3){
                if(walk({x,y})){out={x,y};return true;}
            }
        }
        for(int y=y0;y<=y1;++y){
            for(int x=x0;x<=x1;++x){
                if(walk({x,y})){out={x,y};return true;}
            }
        }
        return false;
    }

    // Expanding ring search: exits as soon as the nearest ring finds a walkable cell.
    bool snap(Cell& p,int radius)const{
        if(!inside(p))return false;
        if(walk(p))return true;
        int best=radius*radius+1;
        Cell result=p;
        bool found=false;
        for(int r=1;r<=radius;++r){
            if(found&&r*r>=best)break;
            int yTop=p.y-r,yBot=p.y+r,xL=p.x-r,xR=p.x+r;
            for(int x=xL;x<=xR;++x){
                Cell q1{x,yTop};
                if(walk(q1)){int d=dist(p,q1);if(d<best){best=d;result=q1;found=true;}}
                Cell q2{x,yBot};
                if(walk(q2)){int d=dist(p,q2);if(d<best){best=d;result=q2;found=true;}}
            }
            for(int y=yTop+1;y<=yBot-1;++y){
                Cell q1{xL,y};
                if(walk(q1)){int d=dist(p,q1);if(d<best){best=d;result=q1;found=true;}}
                Cell q2{xR,y};
                if(walk(q2)){int d=dist(p,q2);if(d<best){best=d;result=q2;found=true;}}
            }
        }
        if(!found)return false;
        p=result;return true;
    }

    bool snapCoarse(Cell& c,int radius)const{
        if(!coarseInside(c))return false;
        if(coarseWalk(c))return true;
        int best=radius*radius+1;
        Cell result=c;
        bool found=false;
        for(int r=1;r<=radius;++r){
            if(found&&r*r>=best)break;
            for(int dy=-r;dy<=r;++dy)for(int dx=-r;dx<=r;++dx){
                if(ab(dx)!=r&&ab(dy)!=r)continue;
                Cell q{c.x+dx,c.y+dy};
                if(coarseWalk(q)){int d=dist(c,q);if(d<best){best=d;result=q;found=true;}}
            }
        }
        if(!found)return false;
        c=result;return true;
    }

    bool allowed(Cell p,Cell q)const{
        return walk(q)&&(p.x==q.x||p.y==q.y||(walk({p.x,q.y})&&walk({q.x,p.y})));
    }

    // Strict movement LOS (never cuts wall corners).
    bool clearLine(Cell p,Cell q)const{
        int dx=ab(p.x-q.x),dy=ab(p.y-q.y),sx=p.x<q.x?1:-1,sy=p.y<q.y?1:-1,err=dx-dy;
        while(!same(p,q)){
            Cell a=p;int e=err*2;
            if(e>-dy){err-=dy;p.x+=sx;}
            if(e<dx){err+=dx;p.y+=sy;}
            if(!allowed(a,p))return false;
        }
        return true;
    }

    // Combat spell/projectile LOS: tolerates monsters standing 1-2 cells onto a wall/ledge
    // and allows grazing diagonal corners where projectiles still pass.
    bool clearSpellLine(Cell p,Cell q)const{
        int dx=ab(p.x-q.x),dy=ab(p.y-q.y),sx=p.x<q.x?1:-1,sy=p.y<q.y?1:-1,err=dx-dy;
        int blockedStreak=0;
        while(!same(p,q)){
            int e=err*2;
            if(e>-dy){err-=dy;p.x+=sx;}
            if(e<dx){err+=dx;p.y+=sy;}
            if(dist(p,q)<=4)return true; // target cell tolerance
            if(!walk(p)){
                if(++blockedStreak>=2)return false;
            }else blockedStreak=0;
        }
        return true;
    }

    // Step from an embedded prop center straight toward the player until hitting the
    // first walkable floor cell (guarantees exit on the player's side of a large wagon/cart).
    bool snapToward(Cell target,Cell player,int maxR,Cell& out)const{
        if(!inside(target))return false;
        if(walk(target)){out=target;return true;}
        int maxR2=maxR*maxR;
        Cell cur=target;
        int dx=ab(cur.x-player.x),dy=ab(cur.y-player.y);
        int sx=cur.x<player.x?1:-1,sy=cur.y<player.y?1:-1,err=dx-dy;
        while(!same(cur,player)){
            int e=err*2;
            if(e>-dy){err-=dy;cur.x+=sx;}
            if(e<dx){err+=dx;cur.y+=sy;}
            if(dist(target,cur)>maxR2)break;
            if(walk(cur)){out=cur;return true;}
        }
        return false;
    }

    // Interactable LOS & stand-point: large world props (Rare Supplies, wagons, Strongboxes,
    // Shrines, Effigies) often sit 3-10+ cells inside an unwalkable collision footprint.
    // Ray-exit toward the player first, then fall back to nearest walkable floor cell.
    bool clearInteractLine(Cell player,Cell target,Cell& approachOut)const{
        if(walk(target)){
            approachOut=target;
            return clearSpellLine(player,target);
        }
        Cell edge{};
        if(snapToward(target,player,20,edge)&&clearSpellLine(player,edge)){
            approachOut=edge;
            return true;
        }
        Cell stand=target;
        if(!snap(stand,20))return false;
        if(!clearSpellLine(player,stand))return false;
        approachOut=stand;
        return true;
    }
};

// Bounded, incremental, generation-stamped eight-way Weighted A*.
// Runs 2x2 coarse A* with wall-clearance preference first (10-20x faster on huge maps)
// and automatically falls back to 1x1 fine A* for narrow 1-cell gaps.
struct Route{
    static constexpr int cap=131072,table=262144;
    struct Node {Cell p;int cost,score,prev,slot;};
    Node nodes[cap+1];
    int hash[table];
    unsigned hashGen[table];
    int heap[cap+1];
    Cell pathCells[16384];
    unsigned gen=1;
    int used=0,open=0,length=0,index=0,state=0;
    bool coarseMode=false,triedFine=false;
    Cell startFine{},goalFine{},goal{};

    void clearTable(){
        used=open=0;
        if(++gen==0){
            memset(hashGen,0,sizeof(hashGen));
            gen=1;
        }
    }

    void reset(){
        clearTable();
        length=index=state=0;
        coarseMode=triedFine=false;
    }

    int get(Cell p){
        unsigned key=((unsigned)p.x*2654435761u ^ (unsigned)p.y*1597334677u)&(table-1);
        while(hashGen[key]==gen){
            int idx=hash[key];
            if(same(nodes[idx].p,p))return idx;
            key=(key+1)&(table-1);
        }
        if(used==cap)return 0;
        nodes[++used]={p,0x3fffffff,0,0,0};
        hash[key]=used;
        hashGen[key]=gen;
        return used;
    }

    bool less(int a,int b)const{
        const Node &x=nodes[a],&y=nodes[b];
        return x.score==y.score?x.cost>y.cost:x.score<y.score;
    }

    void put(int slot,int id){heap[slot]=id;nodes[id].slot=slot;}

    void push(int id,int prev,int cost){
        Node& n=nodes[id];n.cost=cost;n.prev=prev;
        int dx=ab(n.p.x-goal.x),dy=ab(n.p.y-goal.y);
        // 1.2x weighted octile heuristic: fast convergence with near-optimal paths.
        n.score=cost+12*high(dx,dy)+5*low(dx,dy);
        int i=n.slot?n.slot:++open;
        while(i>1&&less(id,heap[i/2])){put(i,heap[i/2]);i/=2;}
        put(i,id);
    }

    int pop(){
        int first=heap[1],last=heap[open--],i=1;
        while(i*2<=open){
            int j=i*2;if(j<open&&less(heap[j+1],heap[j]))++j;
            if(!less(heap[j],last))break;
            put(i,heap[j]);i=j;
        }
        if(open)put(i,last);
        nodes[first].slot=-1;return first;
    }

    void beginFine(){
        clearTable();
        coarseMode=false;triedFine=true;
        goal=goalFine;state=1;
        int s=get(startFine);
        if(s)push(s,0,0); else state=-2;
    }

    void begin(const Grid& map,Cell start,Cell end){
        reset();
        startFine=start;goalFine=end;
        // Short distances (<48 cells) or missing coarse grid: run 1x1 fine directly.
        if(map.coarse&&dist(start,end)>48*48){
            Cell cs{start.x/2,start.y/2},cg{end.x/2,end.y/2};
            if(map.snapCoarse(cs,3)&&map.snapCoarse(cg,3)&&!same(cs,cg)){
                coarseMode=true;triedFine=false;
                goal=cg;state=1;
                int s=get(cs);
                if(s){push(s,0,0);return;}
            }
        }
        beginFine();
    }

    // Backwards-compatible overload for direct fine-grid tests.
    void begin(Cell start,Cell end){
        reset();
        startFine=start;goalFine=end;
        beginFine();
    }

    void extractPath(int id){
        length=0;
        // Walk parent chain from goal -> start (stored in reverse, index = length-1 is start).
        if(coarseMode){
            if(length<16384)pathCells[length++]=goalFine;
            for(int i=id;i&&length<16384;i=nodes[i].prev){
                Cell c=nodes[i].p;
                pathCells[length++]={c.x*2+1,c.y*2+1};
            }
            if(length<16384)pathCells[length++]=startFine;
        }else{
            for(int i=id;i&&length<16384;i=nodes[i].prev){
                pathCells[length++]=nodes[i].p;
            }
        }
        index=length>0?length-1:0;
        state=2;
    }

    void advance(const Grid& map,int budget){
        while(state==1&&budget-->0){
            if(!open){
                if(coarseMode&&!triedFine){beginFine();continue;}
                state=-1;return;
            }
            int id=pop();const auto& n=nodes[id];
            if(same(n.p,goal)){extractPath(id);return;}
            if(coarseMode){
                for(int y=-1;y<=1;y++)for(int x=-1;x<=1;x++){
                    if(!x&&!y)continue;
                    Cell q{n.p.x+x,n.p.y+y};
                    if(!map.coarseAllowed(n.p,q))continue;
                    int next=get(q);
                    if(!next){if(!triedFine){beginFine();return;} state=-2;return;}
                    // Small +4 penalty on wall-adjacent coarse cells keeps routes centered in corridors.
                    int stepCost=(x&&y?14:10)+(map.coarseClear(q)?0:4);
                    int cost=n.cost+stepCost;
                    if(nodes[next].slot>=0&&cost<nodes[next].cost)push(next,id,cost);
                }
            }else{
                for(int y=-1;y<=1;y++)for(int x=-1;x<=1;x++){
                    if(!x&&!y)continue;
                    Cell q{n.p.x+x,n.p.y+y};
                    if(!map.allowed(n.p,q))continue;
                    int next=get(q);
                    if(!next){state=-2;return;}
                    int cost=n.cost+(x&&y?14:10);
                    if(nodes[next].slot>=0&&cost<nodes[next].cost)push(next,id,cost);
                }
            }
        }
    }

    // Find next clear walkable look-ahead waypoint along the planned path.
    bool step(const Grid& map,Cell player,int range,Cell& next){
        if(state!=2||length<=0)return false;
        // Search around current progress index (both ahead and slightly behind in case of knockback/blink).
        int lo=high(0,index-128),hi=low(length-1,index+32);
        int best=0x3fffffff,at=index;
        for(int i=hi;i>=lo;--i){
            int d=dist(player,pathCells[i]);
            if(d<best){best=d;at=i;}
        }
        // If player dashed far ahead along the path, scan whole path before giving up.
        if(best>24*24){
            for(int i=length-1;i>=0;--i){
                int d=dist(player,pathCells[i]);
                if(d<best){best=d;at=i;}
            }
        }
        if(best>28*28)return false;
        index=at;

        // String-pull forward up to `range` cells using strict movement LOS.
        int scanLo=high(0,index-range-20);
        for(int i=scanLo;i<=index;++i){
            Cell p=pathCells[i];
            int d=dist(p,player);
            if(d>0&&d<=range*range&&map.clearLine(player,p)){next=p;return true;}
        }
        // Fallback: if player grazed a corner so strict LOS failed, aim at a nearby ahead path node.
        for(int i=high(0,index-8);i<index;++i){
            Cell p=pathCells[i];
            if(map.walk(p)&&dist(p,player)>0){next=p;return true;}
        }
        return false;
    }

    int pathCount()const{return state==2?length:0;}
    Cell pathCell(int i)const{return pathCells[i];}
};
