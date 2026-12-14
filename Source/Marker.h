#pragma once
#include "imgui_internal.h"
// Draw only into a foreground layer already active this frame. Never request
// an ImGui foreground list, allocate a new one, or grow the host's buffers.
// Each unrounded quad consumes four vertices and six indices, with no paths,
// additional draw commands, font lookups, text layout, or texture changes.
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
