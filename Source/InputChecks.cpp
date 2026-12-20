// Exercise the real dispatch loop against a synthetic worker frame. No OS input.
#include "Win.h"
static int presses,clicks,steers;
static unsigned captureBatch(unsigned count,RGInput* batch,int){
    for(unsigned i=0;i<count;i++){
        auto& v=batch[i];
        if(v.type){if(!(v.k.flags&2))++presses;}
        else if(v.m.flags&2)++clicks;
        else if(v.m.flags&1)++steers;
    }
    return count;
}
static U64 clockMs=1000;
#define SendInput captureBatch
#define GetClientRect(hwnd,ptr) ((ptr)->r=1920,(ptr)->b=1080,1)
#define ClientToScreen(hwnd,ptr) 1
#define GetSystemMetrics(k) ((k)==78?1920:(k)==79?1080:0)
#define MapVirtualKeyW(k,m) (k)
#define GetTickCount64() clockMs
#define GetForegroundWindow() ((HWND)1)
#define GetAsyncKeyState(k) 0
#include "Walker.cpp"

extern "C" void InputChecks(){
    Initialize();
    HostAbi host{};
    host.game.get_snapshot=[](SnapshotAbi* s){
        s->screen_width=1920;s->screen_height=1080;
        s->vitals.current_hp=100;s->game_window=(HWND)1;s->process_id=123;
    };
    host.game.is_menu_visible=[](){return 0;};
    auto* w=static_cast<Walker*>(CreatePlugin());
    w->b.h=&host;
    w->live=w->armed=w->workerRunning=w->toggledOn=true;
    w->cfg.lootYieldEnabled=false;
    auto& f=w->sharedFrame;
    f.seq=1;f.activeFlag=true;f.intent=2;f.aimX=1400;f.aimY=500;
    f.hasPlayerScreen=true;f.playerScreenX=960;f.playerScreenY=500;
    SnapshotAbi live{};
    host.game.get_snapshot(&f.snap);
    auto tick=[&](U64 t){clockMs=t;f.updatedAt=f.scannedAt=t;w->tick(t,live);};

    tick(1000);
    if(!w->input.heldWasdMask)ExitProcess(1);
    clockMs=1300;w->tick(clockMs,live);
    if(w->input.heldWasdMask||w->runningNow)ExitProcess(2);
    w->cfg.navMode=NavCombatOnly;
    f.shouldDodge=true;tick(1400);
    if(w->input.heldWasdMask||presses!=1)ExitProcess(3);
    w->cfg.navMode=NavAuto;f.shouldDodge=false;

    f.intent=3;f.interactKind=InteractChest;f.interactId=79;
    f.interactDistSq=49;f.interactHasDirectScreen=f.interactHighValue=true;
    f.targetKnown=true;f.guardedChest=f.guards.suppressed=true;
    tick(1500);tick(1600);tick(1710);
    if(!steers||clicks)ExitProcess(4);
    f.targeted=true;tick(1900);tick(2000);
    if(clicks!=1)ExitProcess(5);
    f.guards.count=1;f.guards.marks[0]={1400,500};
    tick(2600);tick(2700);
    if(clicks!=1)ExitProcess(6);
    f.guards={};f.guardedChest=false;
    f.interactKind=InteractEssence;f.interactId=77;
    tick(2800);f.interactId=78;tick(2900);
    if(clicks!=1)ExitProcess(7);
    tick(3000);
    if(clicks!=2)ExitProcess(8);

    // No cast signal means repeat the opener. A new action advances once.
    f.intent=1;f.aimTier=0;f.aimId=50;f.targetX=1200;f.targetY=470;
    f.actionValid=true;
    tick(3500);
    if(w->input.pulsedKey!='E')ExitProcess(9);
    tick(3900);
    if(w->input.pulsedKey)ExitProcess(10);
    tick(4300);
    if(w->input.pulsedKey!='E')ExitProcess(11);
    f.lastAbilityStart=4340;f.playerUsingAbility=true;tick(4400);
    f.playerUsingAbility=false;tick(4700);
    if(w->input.pulsedKey!='R')ExitProcess(12);
    clockMs=5300;w->tick(clockMs,live);
    if(w->input.pulsedKey||w->runningNow)ExitProcess(13);

    f.intent=5;f.expAction=2;f.expTargetDistSq=60*60;
    tick(5500);tick(8600);
    if(w->cmd.expInput!=-1||clicks!=2)ExitProcess(14);
    f.intent=3;f.interactKind=InteractEssence;f.targetKnown=false;f.targeted=false;
    tick(9000);tick(9100);tick(9250);
    if(clicks!=2)ExitProcess(15);
    // Standby can show a selected container but must never move or click.
    f.interactId=71;f.interactKind=InteractChest;f.targetKnown=f.targeted=true;
    f.interactDistSq=18*18;f.interactApproachX=600;f.interactApproachY=500;
    f.hasInteractApproachScreen=true;
    w->toggledOn=false;
    int before=steers;
    tick(9500);
    if(w->runningNow||w->input.heldWasdMask||steers!=before||clicks!=2)ExitProcess(16);
    w->toggledOn=true;tick(9600);
    if(!w->input.heldWasdMask||clicks!=2)ExitProcess(17);
    f.interactDistSq=12*12;f.targeted=false;
    tick(9700);tick(9800);
    if(w->input.heldWasdMask||steers==before||clicks!=2)ExitProcess(18);
    f.targeted=true;tick(9850);
    if(clicks!=3)ExitProcess(19);
    f.interactId=79;tick(10300);
    if(clicks!=3)ExitProcess(20);
    tick(10400);
    if(clicks!=4)ExitProcess(21);
    f.intent=2;f.evading=f.shouldDodge=f.hasKiteAim=true;f.kiteAimX=960;f.kiteAimY=300;
    tick(11000);
    if(w->input.pulsedKey!=w->cfg.dodgeKey||w->input.heldWasdMask!=InputDriver::kWasdW)ExitProcess(22);
    f.intent=1;f.aimTier=3;f.evading=f.shouldDodge=false;
    tick(11090);
    if(w->input.heldCastKey||w->input.pulsedKey||w->input.heldWasdMask!=InputDriver::kWasdW)ExitProcess(23);
    f.intent=2;f.evading=f.shouldDodge=true;f.kiteAimY=750;
    tick(11200);
    if(w->input.heldWasdMask!=InputDriver::kWasdS||w->dodgeCount!=1)ExitProcess(24);
    w->cfg.inputMode=MoveClickToMove;
    tick(11300);
    if(!w->input.heldMoveKey||w->input.heldWasdMask||w->dodgeCount!=1)ExitProcess(25);
    f.hasKiteAim=false;f.intent=0;tick(13000);
    if(w->dodgeCount!=1||w->input.heldMoveKey)ExitProcess(26);
    f.hasKiteAim=true;f.intent=2;tick(13100);
    if(w->dodgeCount!=2||w->input.pulsedKey!=w->cfg.dodgeKey)ExitProcess(27);
    w->toggledOn=false;tick(13110);
    if(w->runningNow||w->input.pulsedKey||w->input.heldWasdMask)ExitProcess(28);
    // Delirium Mirror at 9 cells must keep walking onto the mirror rather than ignoring early.
    w->cfg.inputMode=MoveWasd;w->toggledOn=true;
    f.intent=3;f.interactKind=InteractDelirium;f.interactId=90;f.interactDistSq=9*9;
    f.interactApproachX=1300;f.interactApproachY=500;f.hasInteractApproachScreen=true;
    f.evading=f.shouldDodge=false;
    int prevCmds=w->cmd.nIntCmd;
    tick(13300);
    if(!w->input.heldWasdMask||w->cmd.nIntCmd!=prevCmds)ExitProcess(29);
    w->toggledOn=false;tick(13310);
    w->workerRunning=false;
    DestroyPlugin(w);ExitProcess(0);
}
