#pragma once
#include "Win.h"

// Read-only client of POEFixer/PickMyLoot's PML1 cursor coordination
// protocol (Plugins/PickMyLoot/src/ipc/Coordination.h). Never create the
// channel or change another plugin's deadline.
struct LootCursor {
    struct Record {
        uint32_t magic;
        uint32_t reserved;
        U64 until;
    };
    static_assert(sizeof(Record)==16 && offsetof(Record,until)==8);
    static constexpr uint32_t magic=0x504D4C31;
    static constexpr U64 retryGapMs=600; // Picker retries the same item after 500 ms.
    const Record* record=nullptr;
    U64 probeAt=0,resumeAt=0;

    LootCursor()=default;
    LootCursor(const LootCursor&)=delete;
    LootCursor& operator=(const LootCursor&)=delete;
    ~LootCursor(){close();}

    void close(){
        if(record)UnmapViewOfFile(record);
        record=nullptr;
        probeAt=resumeAt=0;
    }

    bool linked()const{
        return record&&__atomic_load_n(&record->magic,__ATOMIC_ACQUIRE)==magic;
    }

    bool shouldYield(U64 now,const wchar_t* name=L"Local\\PoeFixer_PickMyLoot_Busy"){
        if(!record&&now>=probeAt){
            probeAt=now+500;
            constexpr DWORD readOnly=4; // FILE_MAP_READ
            HANDLE mapping=OpenFileMappingW(readOnly,0,name);
            if(mapping){
                record=(const Record*)MapViewOfFile(mapping,readOnly,0,0,sizeof(Record));
                CloseHandle(mapping); // the view keeps the mapping alive
            }
        }
        if(linked()){
            U64 until=__atomic_load_n(&record->until,__ATOMIC_ACQUIRE);
            if(until>now&&until-now<=2000)resumeAt=now+retryGapMs;
        }
        return now<resumeAt;
    }
};
