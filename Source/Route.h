#pragma once
#include "Targets.h"
struct Grid{
    unsigned char* data;
    int w,h;
    void clear(){free(data);data=nullptr;w=h=0;}
    bool set(const WalkableGridHandleAbi& g){
        clear();
        if(!g.data||g.width<2||g.height<2||(g.width&1)||g.width>8192||g.height>8192)return false;
        int bytes=(g.width/2)*g.height;
        data=(unsigned char*)malloc(bytes);
        if(!data)return false;
        memcpy(data,g.data,bytes); w=g.width;h=g.height;return true;
    }
    bool inside(Cell p)const{return p.x>=0&&p.x<w&&p.y>=0&&p.y<h;}
    bool walk(Cell p)const {
        return inside(p)&&((data[(p.y*w+p.x)/2]>>((p.x&1)*4))&15);
    }
    bool snap(Cell& p,int radius)const {
        if(!inside(p))return false;
        if(walk(p))return true;
        int best=radius*radius+1; Cell result=p;
        for(int y=p.y-radius;y<=p.y+radius;y++)for(int x=p.x-radius;x<=p.x+radius;x++){
            Cell q{x,y};int d=dist(p,q);if(d<best&&walk(q)){best=d;result=q;}
        }
        if(best>radius*radius)return false;
        p=result;return true;
    }
    bool allowed(Cell p,Cell q)const{
        return walk(q)&&(p.x==q.x||p.y==q.y||(walk({p.x,q.y})&&walk({q.x,p.y})));
    }
    bool clearLine(Cell p,Cell q)const{
        int dx=ab(p.x-q.x),dy=ab(p.y-q.y),sx=p.x<q.x?1:-1,sy=p.y<q.y?1:-1,err=dx-dy;
        while(!same(p,q)){
            Cell a=p;int e=err*2;
            if(e>-dy){err-=dy;p.x+=sx;}
            if(e<dx){err+=dx;p.y+=sy;}
            if(!allowed(a,p))return false;
        }return true;
    }
};
// Bounded, incremental eight-way A*. The open set is a binary min-heap.
// Sparse storage limits memory use even for large, mostly blocked maps.
struct Route{
    static constexpr int cap=280000,table=524288;
    struct Node {Cell p;int cost,score,prev,slot;};
    Node nodes[cap+1];int hash[table],heap[cap+1],path[cap+1];
    int used,open,length,index,state;
    Cell goal;
    void reset(){used=open=length=index=state=0;memset(hash,0,sizeof(hash));}
    int get(Cell p){
        unsigned key=((unsigned)p.x*2654435761u ^ (unsigned)p.y*1597334677u)&(table-1);
        while(hash[key]){
            if(same(nodes[hash[key]].p,p))return hash[key];
            key=(key+1)&(table-1);
        }
        if(used==cap)return 0;
        nodes[++used]={p,0x3fffffff,0,0,0};hash[key]=used;return used;
    }
    bool less(int a,int b)const{
        const Node &x=nodes[a],&y=nodes[b];
        return x.score==y.score?x.cost>y.cost:x.score<y.score;
    }
    void put(int slot,int id){heap[slot]=id;nodes[id].slot=slot;}
    void push(int id,int prev,int cost){
        Node& n=nodes[id];n.cost=cost;n.prev=prev;
        int dx=ab(n.p.x-goal.x),dy=ab(n.p.y-goal.y);
        n.score=cost+10*high(dx,dy)+4*low(dx,dy);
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
    void begin(Cell start,Cell end){reset();goal=end;state=1;push(get(start),0,0);}
    void advance(const Grid& map,int budget){
        while(state==1&&budget-->0){
            if(!open){state=-1;return;}
            int id=pop();const auto& n=nodes[id];
            if(same(n.p,goal)){
                for(int i=id;i;i=nodes[i].prev)path[length++]=i;
                index=length-1;state=2;return;
            }
            for(int y=-1;y<=1;y++)for(int x=-1;x<=1;x++){
                if(!x&&!y)continue;
                Cell q{n.p.x+x,n.p.y+y};if(!map.allowed(n.p,q))continue;
                int next=get(q);if(!next){state=-2;return;}
                int cost=n.cost+(x&&y?14:10);
                if(nodes[next].slot>=0&&cost<nodes[next].cost)push(next,id,cost);
            }
        }
    }
    bool step(const Grid& map,Cell player,int range,Cell& next){
        if(state!=2)return false;
        int best=0x3fffffff,at=index;
        for(int i=index;i>=high(0,index-96);--i){
            int d=dist(player,nodes[path[i]].p);if(d<best){best=d;at=i;}
        }
        if(best>16*16)return false;
        index=at;
        for(int i=high(0,index-range-16);i<=index;i++){
            Cell p=nodes[path[i]].p;int d=dist(p,player);
            if(d>0&&d<=range*range&&map.clearLine(player,p)){next=p;return true;}
        }
        return false;
    }
};

