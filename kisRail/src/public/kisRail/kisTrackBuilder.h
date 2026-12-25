#pragma once

#include <kisEngine/kisWorld.h>
#include <kisRail/kisTrackLayout.h>
#include <kisRail/kisTrackRoute.h>

//--------------------------------------------------------------------------
// Building track with the pointer. In Lay mode the piece that would go where the pointer is floats
// above the ground (kisTrackNetworkPieceAt):
// - the primary button (click, tap) lays it;
// - the secondary button (right click, long press) removes the piece under the pointer;
// - 'r' (two-finger tap) turns a free piece by 45 degrees.
// Dragged (a finger, or the mouse with the primary button) from an open end, or from the bare ground, it
// draws track instead: the pieces leading to the pointer float (kisTrackRouteUpdate), and are laid when it
// lifts. On a straight or an arc, the switch that would take its place floats too, and does when it
// lifts (m_placedJunction). Another finger, the secondary button, another tool or lifting over a button drops them.
// In Switch mode the piece is a switch (kisTrackNetworkSwitchAt), in Station mode a station
// (kisTrackNetworkStationAt). In Remove mode the piece under the pointer lifts, and the primary button
// removes it too.
//--------------------------------------------------------------------------
struct kisTrackBuilder
{
    kisEntityHandle m_preview = k_kisInvalidEntity;
    const char* m_previewModel = nullptr;
    uint32_t m_lifted = UINT32_MAX;         // The layout's piece lifted in Remove mode.
    uint8_t m_freeDirection = 0;

    bool m_bRouting = false;                // Track is being drawn.
    bool m_bRouteMoved = false;             // Until the mouse moves, it may be a click.
    bool m_bDragSeen = false;               // The finger's drag, if any, already had its chance to draw.
    kisVec2 m_routeStart = kisVec2(0.0f);   // Where the pointer was, on the ground, when it began,
    kisVec2 m_routePoint = kisVec2(0.0f);   // and when the route was last taken to it.
    kisTrackRoute m_route;
    kisTrackJunction m_placedJunction;      // With a slot if this update put a switch in the place of a piece.
    kisTrackRouteSearch m_routeSearch;
    kisEntityHandle m_routeEntities[k_kisTrackRouteMaxPieces];      // The first m_nRouteEntities.
    const char* m_routeModels[k_kisTrackRouteMaxPieces];
    uint32_t m_nRouteEntities = 0;
};

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
enum class kisTrackBuilderMode : uint8_t
{
    Lay,
    Switch,
    Station,
    Remove,
    Off         // Shows nothing and does nothing: another tool has the pointer.
};

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisTrackBuilderDestroy(kisWorld& world, kisTrackBuilder& builder, kisTrackLayout& layout);

//--------------------------------------------------------------------------
// What Switch and Station mode lay: which switch, and how many tracks a station has; and whether Lay
// mode may draw.
//--------------------------------------------------------------------------
struct kisTrackBuilderChoice
{
    kisTrackPieceType m_switch = kisTrackPieceType::SwitchLeft;
    uint32_t m_nStationTracks = 1;
    bool m_bDragFromInterface = false;      // The finger's drag began on a button: it draws no track.
};

//--------------------------------------------------------------------------
// Acts on this frame's input: lays or removes pieces of the layout, and moves the preview.
//--------------------------------------------------------------------------
void kisTrackBuilderUpdate(kisWorld& world, kisTrackBuilder& builder, kisTrackLayout& layout, kisTrackBuilderMode mode, const kisTrackBuilderChoice& choice);
