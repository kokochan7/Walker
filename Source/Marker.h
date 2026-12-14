#pragma once
#include "imgui_internal.h"
#include "Logic.h"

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
// via RenderService::grid_to_large_map / grid_to_mini_map.
static void drawMapRoute(const Logic& b){
    if(!b.h||!b.inMap||!b.route||b.route->pathCount()<2)return;
    bool useLarge=b.snap.large_map.is_visible!=0&&b.h->render.grid_to_large_map!=nullptr;
    bool useMini=!useLarge&&b.snap.mini_map.is_visible!=0&&b.h->render.grid_to_mini_map!=nullptr;
    if(!useLarge&&!useMini)return;

    ImGuiContext* g=ImGui::GetCurrentContext();
    if(!g||!g->WithinFrameScope)return;
    ImDrawList* dl=ImGui::GetBackgroundDrawList();
    if(!dl)return;

    auto proj=[&](Cell c,float& sx,float& sy)->bool{
        float z=b.terrainZ(c);
        return useLarge?
            (b.h->render.grid_to_large_map((float)c.x,(float)c.y,z,&sx,&sy)!=0):
            (b.h->render.grid_to_mini_map((float)c.x,(float)c.y,z,&sx,&sy)!=0);
    };

    const int n=b.route->pathCount();
    const int startIdx=low(b.route->index,n-1);
    const int stride=high(1,startIdx/48); // cap to ~48 line segments for zero overhead
    const ImU32 routeCol=b.goalKind==GoalFrontier?IM_COL32(110,195,255,190):IM_COL32(98,231,203,220);

    bool hasPrev=false;
    float px=0,py=0;
    for(int i=startIdx;i>=0;i-=stride){
        float sx=0,sy=0;
        if(proj(b.route->pathCell(i),sx,sy)){
            if(hasPrev)dl->AddLine({px,py},{sx,sy},routeCol,useLarge?2.2f:1.6f);
            px=sx;py=sy;hasPrev=true;
        }else hasPrev=false;
        if(i>0&&i<stride)i=stride; // ensure final goal node (i==0) is always drawn
    }

    // Draw destination diamond pin.
    float gx=0,gy=0;
    if(b.hasGoal&&proj(b.goal,gx,gy)){
        float r=useLarge?7.f:5.f;
        ImU32 pinCol=b.goalKind==GoalFrontier?IM_COL32(110,195,255,255):IM_COL32(255,176,78,255);
        dl->AddQuadFilled({gx,gy-r},{gx+r,gy},{gx,gy+r},{gx-r,gy},pinCol);
        dl->AddQuad({gx,gy-r-1},{gx+r+1,gy},{gx,gy+r+1},{gx-r-1,gy},IM_COL32(0,0,0,220),1.5f);
    }
}

// Draw world target crosshair + subtle direction line.
static void drawWorldMarker(ImGuiContext* g,const Logic& b){
    if(!g||!g->WithinFrameScope||!b.intent)return;
    ImU32 col=b.intent==1?IM_COL32(255,152,89,255):IM_COL32(98,231,203,255);
    // Prefer zero-growth foreground draw if already active, else draw via background draw list.
    if(!marker(g,b.aimX,b.aimY,col)){
        ImDrawList* dl=ImGui::GetBackgroundDrawList();
        if(!dl)return;
        dl->AddRectFilled({b.aimX-13,b.aimY-1},{b.aimX-5,b.aimY+1},col);
        dl->AddRectFilled({b.aimX+5,b.aimY-1},{b.aimX+13,b.aimY+1},col);
        dl->AddRectFilled({b.aimX-1,b.aimY-13},{b.aimX+1,b.aimY-5},col);
        dl->AddRectFilled({b.aimX-1,b.aimY+5},{b.aimX+1,b.aimY+13},col);
    }
    if(b.intent==2&&b.hasPlayerScreen){
        ImDrawList* dl=ImGui::GetBackgroundDrawList();
        if(dl)dl->AddLine({b.playerScreenX,b.playerScreenY},{b.aimX,b.aimY},IM_COL32(98,231,203,115),1.5f);
    }
}

// Compact live HUD window using POEFixer 366+ InfoWindow (native gear menu, lock,
// detachable out-of-game placement, host-persisted position) with plain ImGui fallback.
static void drawHudWindow(void* pluginToken,const Logic& b,bool* showHud,bool armed,
                          bool running,const char* holdReason,const char* runKeyName,
                          const char* moveTag=nullptr){
    if(!showHud||!*showHud||!b.h)return;
    const int flags=ImGuiWindowFlags_AlwaysAutoResize|ImGuiWindowFlags_NoFocusOnAppearing|ImGuiWindowFlags_NoNav;
    bool hostBegan=false,plainBegan=false,visible=false;
    uint8_t open8=1;

    ImGui::SetNextWindowBgAlpha(0.78f);
    if(b.sdkHasInfoWindow){
        InfoWindowDescAbi desc{};
        desc.size_bytes=(uint32_t)sizeof(desc);
        desc.window_id="hud";
        desc.title="Walker";
        desc.imgui_flags=flags;
        desc.default_x=24.f;
        desc.default_y=120.f;
        desc.legacy_x=-1.f;
        desc.legacy_y=-1.f;
        desc.legacy_collapsed=-1;
        InfoWindowFrameAbi frame{};
        frame.size_bytes=(uint32_t)sizeof(frame);
        hostBegan=b.h->info_window_begin(pluginToken,&desc,&open8,&frame)!=0;
        visible=hostBegan&&frame.visible!=0;
    }else{
        ImGui::SetNextWindowPos({24.f,120.f},ImGuiCond_FirstUseEver);
        visible=ImGui::Begin("Walker###Walker.hud",showHud,flags);
        plainBegan=true;
    }

    if(visible){
        ImVec4 pillCol=!armed?ImVec4(0.95f,0.35f,0.35f,1.f):
                        running?ImVec4(0.32f,0.94f,0.55f,1.f):
                        holdReason?ImVec4(0.95f,0.72f,0.25f,1.f):
                        ImVec4(0.38f,0.86f,0.95f,1.f);
        const char* stateText=!armed?"DISARMED":
                               running?(b.intent==1?"COMBAT":b.intent==2?"WALKING":"ACTIVE"):
                               holdReason?"PAUSED":"READY";
        if(running&&b.intent==2&&moveTag&&moveTag[0]){
            ImGui::TextColored(pillCol,"%s [%s]",stateText,moveTag);
        }else{
            ImGui::TextColored(pillCol,"%s",stateText);
        }
        ImGui::SameLine();
        ImGui::TextDisabled("[Hold %s]",runKeyName?runKeyName:"F8");

        if(holdReason&&armed){
            ImGui::TextColored({0.95f,0.75f,0.32f,1.f},"%s",holdReason);
        }else if(b.status){
            ImGui::TextUnformatted(b.status);
        }
        if(b.inMap&&b.hasGoal){
            int cellDist=(int)sqrtf((float)dist(b.player,b.goal));
            ImGui::TextDisabled("%s (%d cells)",b.goalLabel(),cellDist);
        }
    }

    if(hostBegan){
        b.h->info_window_end(pluginToken);
        if(open8==0)*showHud=false;
    }else if(plainBegan){
        ImGui::End();
    }
}
