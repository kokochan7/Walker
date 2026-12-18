#pragma once

// Render-thread state. Keep separate progress for bosses that alternate targets.
struct BossRotation {
    struct Entry { unsigned id=0; int step=0; };
    static constexpr int capacity=16;
    Entry entries[capacity]{};
    int next=0;

    int keyFor(unsigned id,int primary)const{
        for(const auto& e:entries)if(e.id==id)return e.step==1?'R':primary;
        return 'E';
    }

    // Only called after the input driver accepts the key down.
    void sent(unsigned id){
        for(auto& e:entries)if(e.id==id){
            e.step=e.step==4?1:e.step+1;
            return;
        }
        entries[next]={id,1};
        next=(next+1)%capacity;
    }
};
