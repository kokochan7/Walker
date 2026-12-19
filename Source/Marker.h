#pragma once
#include "imgui_internal.h"
#include "Logic.h"
#include "Hotkeys.h"

// Bounded, zero-growth foreground crosshair primitive (preserves strict no-reallocation
// safety when drawing directly into the host's active foreground draw list).
static bool marker(ImGuiContext* g,float x,float y,ImU32 color){
    if(!g||!g->WithinFrameScope||!g->Viewports.Size)return false;
    auto* v=g->Viewports[0];
    if(!v||v->BgFgDrawListsLastFrameActive[1]!=g->FrameCount)return false;
    ImDrawList* d=v->BgFgDrawLists[1];
    if(!d||!d->CmdBuffer.Size||!d->IdxBuffer.Data||!d->VtxBuffer.Data||
       d->VtxBuffer.Capacity-d->VtxBuffer.Size<16||d->IdxBuffer.Capacity-d->IdxBuffer.Size<24||
       d->_VtxCurrentIdx>=65536-16||d->CmdBuffer.back().UserCallback)return false;
    d->PrimReserve(24,16);
    d->PrimRect({x-13,y-1},{x-5,y+1},color);
    d->PrimRect({x+5,y-1},{x+13,y+1},color);
    d->PrimRect({x-1,y-13},{x+1,y-5},color);
    d->PrimRect({x-1,y+5},{x+1,y+13},color);
    return true;
}

// Draw live planned A* route and destination pin on the Large Map or Minimap
// via RenderService::grid_to_large_map / grid_to_mini_map using published route points.
static void drawMapRoute(const PublishedFrame& b,const HostAbi* h){
    if(!h||!b.inMap||b.nRoutePts<2)return;
    bool useLarge=b.snap.large_map.is_visible!=0&&h->render.grid_to_large_map!=nullptr;
    bool useMini=!useLarge&&b.snap.mini_map.is_visible!=0&&h->render.grid_to_mini_map!=nullptr;
    if(!useLarge&&!useMini)return;

    ImGuiContext* g=ImGui::GetCurrentContext();
    if(!g||!g->WithinFrameScope)return;
    ImDrawList* dl=ImGui::GetBackgroundDrawList();
    if(!dl)return;

    auto proj=[&](Cell c,float z,float& sx,float& sy)->bool{
        return useLarge?
            (h->render.grid_to_large_map((float)c.x,(float)c.y,z,&sx,&sy)!=0):
            (h->render.grid_to_mini_map((float)c.x,(float)c.y,z,&sx,&sy)!=0);
    };

    const ImU32 routeCol=IM_COL32(98,231,203,220);

    bool hasPrev=false;
    float px=0,py=0;
    for(int i=0;i<b.nRoutePts;++i){
        float sx=0,sy=0;
        if(proj(b.routePts[i].p,b.routePts[i].z,sx,sy)){
            if(hasPrev)dl->AddLine({px,py},{sx,sy},routeCol,useLarge?2.2f:1.6f);
            px=sx;py=sy;hasPrev=true;
        }else hasPrev=false;
    }

    float gx=0,gy=0;
    if(b.hasGoal&&proj(b.goal,b.goalZ,gx,gy)){
        float r=useLarge?7.f:5.f;
        ImU32 pinCol=IM_COL32(255,176,78,255);
        dl->AddQuadFilled({gx,gy-r},{gx+r,gy},{gx,gy+r},{gx-r,gy},pinCol);
        dl->AddQuad({gx,gy-r-1},{gx+r+1,gy},{gx,gy+r+1},{gx-r-1,gy},IM_COL32(0,0,0,220),1.5f);
    }
}

static void formatRangeLabel(char (&out)[32],const char* prefix,int cells){
    int i=0;
    while(prefix&&prefix[i]&&i<20){out[i]=prefix[i];++i;}
    if(i<28)out[i++]=' ';
    char digits[12]={};
    int d=0,v=cells<0?0:cells;
    do{digits[d++]=char('0'+v%10);v/=10;}while(v&&d<10);
    while(d>0&&i<30)out[i++]=digits[--d];
    if(i<31)out[i++]='c';
    out[i]=0;
}

// Draw toggleable world-space isometric ground rings showing exact cell radii around the player
// for Combat range, Kiting spacing, and Auto-Interact range (local matrix projection: zero ABI calls!).
static void drawRangeRings(const PublishedFrame& b,const HostAbi* h){
    if(!h||!b.snap.player.is_valid)return;
    if(b.localProjMode==0&&!h->render.world_to_screen)return;
    ImGuiContext* g=ImGui::GetCurrentContext();
    if(!g||!g->WithinFrameScope)return;
    ImDrawList* dl=ImGui::GetBackgroundDrawList();
    if(!dl)return;

    const float scale=(b.cachedScale>=1.f&&b.cachedScale<50.f)?b.cachedScale:10.87f;
    const float px=b.snap.player.world_x;
    const float py=b.snap.player.world_y;
    const float pz=b.snap.player.world_z;

    static float kCos[40]={},kSin[40]={};
    static bool trigReady=false;
    if(!trigReady){
        constexpr float kStep=6.2831853f/40.f;
        for(int i=0;i<40;++i){float a=(float)i*kStep;kCos[i]=cosf(a);kSin[i]=sinf(a);}
        trigReady=true;
    }

    auto drawRing=[&](int cells,ImU32 lineCol,ImU32 textCol,const char* name,float labelAngle){
        if(cells<=0)return;
        const float rWorld=(float)cells*scale;
        constexpr int kSegs=40;
        bool hasPrev=false,hasFirst=false;
        float firstX=0,firstY=0,prevX=0,prevY=0;

        for(int i=0;i<kSegs;++i){
            float sx=0,sy=0;
            if(b.worldToScreenFast(h,px+kCos[i]*rWorld,py+kSin[i]*rWorld,pz,sx,sy)){
                if(hasPrev)dl->AddLine({prevX,prevY},{sx,sy},lineCol,1.6f);
                if(!hasFirst){firstX=sx;firstY=sy;hasFirst=true;}
                prevX=sx;prevY=sy;hasPrev=true;
            }else{
                hasPrev=false;
            }
        }
        if(hasPrev&&hasFirst){
            dl->AddLine({prevX,prevY},{firstX,firstY},lineCol,1.6f);
        }

        float lx=0,ly=0;
        if(b.worldToScreenFast(h,px+cosf(labelAngle)*rWorld,py+sinf(labelAngle)*rWorld,pz,lx,ly)){
            char lbl[32]={};
            formatRangeLabel(lbl,name,cells);
            dl->AddText({lx+5.f,ly-7.f},IM_COL32(0,0,0,220),lbl);
            dl->AddText({lx+4.f,ly-8.f},textCol,lbl);
        }
    };

    // Draw outer -> inner with non-overlapping label angles.
    drawRing(b.radius,IM_COL32(255,165,90,135),IM_COL32(255,185,120,235),"Combat",-0.78f);
    if(b.kiteEnabled){
        drawRing(b.kiteRange,IM_COL32(95,215,255,165),IM_COL32(130,230,255,245),"Kite",-2.35f);
    }
    if(b.interactEnabled){
        drawRing(b.interactRange,IM_COL32(255,220,95,160),IM_COL32(255,230,125,245),"Interact",0.78f);
    }
    if(b.lootYieldEnabled){
        drawRing(b.lootRange,IM_COL32(115,245,190,125),IM_COL32(135,250,205,235),"Loot",2.35f);
    }
}

// Draw detected Ground Effect hazard rings, kiting vector, and target crosshair.
static void drawWorldMarker(ImGuiContext* g,const PublishedFrame& b,const HostAbi* h){
    if(!g||!g->WithinFrameScope)return;
    ImDrawList* dl=ImGui::GetBackgroundDrawList();

    // 1. Visual warning rings for detected Ground Effect / Delirium Bomb hazards.
    if(dl&&b.avoidGroundEffects&&b.nHazard>0&&h&&(b.localProjMode!=0||h->render.world_to_screen)){
        float scale=(b.cachedScale>=1.f&&b.cachedScale<50.f)?b.cachedScale:10.87f;
        for(int i=0;i<b.nHazard;++i){
            const auto& hz=b.hazards[i];
            float cx=0,cy=0,ex=0,ey=0;
            if(!b.worldToScreenFast(h,hz.wx,hz.wy,hz.wz,cx,cy))continue;
            float rPx=38.f;
            if(b.worldToScreenFast(h,hz.wx+hz.radius*scale,hz.wy,hz.wz,ex,ey)){
                float d=sqrtf((ex-cx)*(ex-cx)+(ey-cy)*(ey-cy));
                if(d>=14.f&&d<=240.f)rPx=d;
            }
            dl->AddCircleFilled({cx,cy},rPx,IM_COL32(255,64,64,34),24);
            dl->AddCircle({cx,cy},rPx,IM_COL32(255,88,88,165),24,1.6f);
        }
    }

    // 2. Kiting / strafing / hazard evasion direction line during combat.
    if(dl&&b.hasPlayerScreen&&b.hasKiteAim&&(b.needKite||b.inHazard||b.combatStrafe)){
        ImU32 kCol=b.inHazard?IM_COL32(255,110,90,190):IM_COL32(110,215,255,155);
        dl->AddLine({b.playerScreenX,b.playerScreenY},{b.kiteAimX,b.kiteAimY},kCol,1.8f);
        dl->AddCircleFilled({b.kiteAimX,b.kiteAimY},4.f,kCol,12);
    }

    if(!b.intent||b.intent==4)return;
    ImU32 combatCol=(b.aimTier==0)?IM_COL32(255,130,55,255):
                    (b.aimTier==1)?IM_COL32(255,235,95,255):
                    (b.aimTier==2)?IM_COL32(130,175,255,255):IM_COL32(240,215,185,255);
    ImU32 col=b.intent==1?combatCol:
              b.intent==3?IM_COL32(255,215,90,255):
              b.intent==5?IM_COL32(255,155,65,255):
              b.inHazard?IM_COL32(255,100,90,255):IM_COL32(98,231,203,255);
    if(!marker(g,b.aimX,b.aimY,col)&&dl){
        dl->AddRectFilled({b.aimX-13,b.aimY-1},{b.aimX-5,b.aimY+1},col);
        dl->AddRectFilled({b.aimX+5,b.aimY-1},{b.aimX+13,b.aimY+1},col);
        dl->AddRectFilled({b.aimX-1,b.aimY-13},{b.aimX+1,b.aimY-5},col);
        dl->AddRectFilled({b.aimX-1,b.aimY+5},{b.aimX+1,b.aimY+13},col);
    }
    if((b.intent==3||b.intent==5)&&dl){
        const float r=10.f;
        dl->AddQuad({b.aimX,b.aimY-r},{b.aimX+r,b.aimY},{b.aimX,b.aimY+r},{b.aimX-r,b.aimY},col,1.8f);
        if(b.hasPlayerScreen){
            dl->AddLine({b.playerScreenX,b.playerScreenY},{b.aimX,b.aimY},
                b.intent==5?IM_COL32(255,155,65,140):IM_COL32(255,215,90,130),1.5f);
        }
    }else if(b.intent==2&&b.hasPlayerScreen&&dl){
        dl->AddLine({b.playerScreenX,b.playerScreenY},{b.aimX,b.aimY},IM_COL32(98,231,203,115),1.5f);
    }
}

// Start ImGui's own move operation so the grab offset, mouse capture and
// host position tracking work even with title-bar-only movement enabled.
static void hudGrip(bool interactive){
    ImGuiWindow* window=ImGui::GetCurrentWindow();
    const bool movable=interactive&&
        !((window->Flags|window->RootWindow->Flags)&(ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoMouseInputs));
    const ImVec2 top=ImGui::GetCursorScreenPos();
    const float line=ImGui::GetTextLineHeight();
    const float unit=line/6.f;
    const bool hovered=movable&&ImGui::IsWindowHovered()&&
        ImGui::IsMouseHoveringRect(top,{window->Pos.x+window->Size.x,window->Pos.y+window->Size.y});
    if(hovered&&!ImGui::IsAnyItemActive()&&ImGui::IsMouseClicked(ImGuiMouseButton_Left))
        ImGui::StartMouseMovingWindow(window);
    const bool moving=ImGui::GetCurrentContext()->MovingWindow==window;
    if(hovered||moving)ImGui::SetMouseCursor(ImGuiMouseCursor_ResizeAll);
    ImU32 color=ImGui::GetColorU32((hovered||moving)?ImGuiCol_Text:ImGuiCol_TextDisabled);
    auto* draw=ImGui::GetWindowDrawList();
    for(int y=0;y<3;y++)for(int x=0;x<2;x++){
        float px=top.x+unit*2*x,py=top.y+unit*(.5f+2*y);
        draw->AddRectFilled({px,py},{px+unit,py+unit},color);
    }
    ImGui::Dummy({unit*3,line});
    ImGui::SameLine();
}

// Compact live HUD window using POEFixer 366+ InfoWindow (native gear menu, lock,
// detachable out-of-game placement, host-persisted position) with plain ImGui fallback.
static void drawHudWindow(void* pluginToken,const PublishedFrame& b,const HostAbi* h,WalkerConfig& cfg,bool& fallbackMoving,bool armed,
                          bool running,bool toggleMode,bool toggledOn,bool recentlyDodged,
                          const char* holdReason,const char* runKeyName,const char* moveTag=nullptr){
    if(!cfg.showHud||!h)return;
    const int flags=ImGuiWindowFlags_AlwaysAutoResize|ImGuiWindowFlags_NoFocusOnAppearing|ImGuiWindowFlags_NoNav;
    const bool native=HAS_HOST_TAIL(h,info_window_begin)&&HAS_HOST_TAIL(h,info_window_end);
    bool visible=false,interactive=true,detached=false;
    uint8_t open8=1;

    ImGui::SetNextWindowBgAlpha(0.78f);
    if(native){
        InfoWindowDescAbi desc{};
        desc.size_bytes=(uint32_t)sizeof(desc);
        desc.window_id="hud";
        desc.title="Walker";
        desc.imgui_flags=flags;
        desc.default_x=24.f;
        desc.default_y=120.f;
        desc.legacy_x=(float)cfg.hudX;
        desc.legacy_y=(float)cfg.hudY;
        desc.legacy_collapsed=-1;
        InfoWindowFrameAbi frame{};
        frame.size_bytes=(uint32_t)sizeof(frame);
        if(!h->info_window_begin(pluginToken,&desc,&open8,&frame)){
            ImGui::GetCurrentContext()->NextWindowData.ClearFlags();
            return;
        }
        visible=frame.visible!=0;
        interactive=frame.interactive!=0;
        detached=frame.detached!=0;
    }else{
        if(cfg.hudX>=0&&cfg.hudY>=0){
            const auto* vp=ImGui::GetMainViewport();
            float x=clampf((float)cfg.hudX,0.f,vp->WorkSize.x-48.f);
            float y=clampf((float)cfg.hudY,0.f,vp->WorkSize.y-48.f);
            ImGui::SetNextWindowPos({vp->WorkPos.x+x,vp->WorkPos.y+y},ImGuiCond_Once);
        }else ImGui::SetNextWindowPos({24.f,120.f},ImGuiCond_FirstUseEver);
        visible=ImGui::Begin("Walker###Walker.hud",&cfg.showHud,flags);
    }

    if(visible){
        if(!detached)hudGrip(interactive);
        ImVec4 pillCol=!armed?ImVec4(0.95f,0.35f,0.35f,1.f):
                        recentlyDodged?ImVec4(0.98f,0.85f,0.30f,1.f):
                        (running&&b.intent==4)?ImVec4(0.32f,0.96f,0.88f,1.f):
                        (running&&b.intent==5)?ImVec4(1.0f,0.62f,0.28f,1.f):
                        (running&&b.intent==3)?ImVec4(1.0f,0.84f,0.35f,1.f):
                        running?ImVec4(0.32f,0.94f,0.55f,1.f):
                        holdReason?ImVec4(0.95f,0.72f,0.25f,1.f):
                        ImVec4(0.38f,0.86f,0.95f,1.f);
        const char* stateText=!armed?"DISARMED":
                               recentlyDodged?"DODGE ROLL":
                               running?(b.intent==4?"LOOTING":
                                        b.intent==5?"EXPEDITION":
                                        b.intent==3?"INTERACTING":
                                        b.intent==1?(b.needKite||b.inHazard||b.combatStrafe?"KITING":"COMBAT"):
                                        b.intent==2?(b.inHazard?"EVADING":"WALKING"):"ACTIVE"):
                               holdReason?"PAUSED":"STANDBY";
        if(running&&moveTag&&moveTag[0]){
            ImGui::TextColored(pillCol,"%s [%s]",stateText,moveTag);
        }else{
            ImGui::TextColored(pillCol,"%s",stateText);
        }
        ImGui::SameLine();
        if(toggleMode){
            ImGui::TextDisabled(toggledOn?"[ON - %s to stop]":"[Press %s]",runKeyName?runKeyName:"F8");
        }else{
            ImGui::TextDisabled("[Hold %s]",runKeyName?runKeyName:"F8");
        }

        if(holdReason&&armed){
            ImGui::TextColored({0.95f,0.75f,0.32f,1.f},"%s",holdReason);
        }else if(!running&&!toggledOn){
            ImGui::TextDisabled("Preview only - no input");
        }else if(b.status){
            ImGui::TextUnformatted(b.status);
        }
        if(running&&b.intent==2&&b.contentSkip&&
           (b.goalKind==GoalAreaRoom||b.goalKind==GoalTile||b.goalKind==GoalLiveBoss)){
            ImGui::TextColored({0.95f,0.75f,0.32f,1.f},"Skipped content - %s",b.contentSkip);
        }
        if(b.inMap&&b.hasGoal){
            int cellDist=(int)sqrtf((float)dist(b.player,b.goal));
            ImGui::TextDisabled("%s (%d cells)",b.goalLabel(),cellDist);
        }
        if(b.inMap&&b.nHazard>0){
            ImGui::TextColored(b.inHazard?ImVec4(1.f,0.38f,0.38f,1.f):ImVec4(0.95f,0.75f,0.35f,1.f),
                "Hazards nearby: %d%s",b.nHazard,b.inHazard?" (AVOIDING!)":"");
        }
    }

    if(native){
        h->info_window_end(pluginToken);
        if(open8==0)cfg.showHud=false;
    }else{
        bool moving=ImGui::GetCurrentContext()->MovingWindow==ImGui::GetCurrentWindow();
        if(fallbackMoving&&!moving){
            ImVec2 pos=ImGui::GetWindowPos(),origin=ImGui::GetMainViewport()->WorkPos;
            cfg.hudX=high(0,int(pos.x-origin.x));
            cfg.hudY=high(0,int(pos.y-origin.y));
        }
        fallbackMoving=moving;
        ImGui::End();
    }
}
