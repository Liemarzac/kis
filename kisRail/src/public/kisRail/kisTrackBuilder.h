#pragma once

#include <kisEngine/kisWorld.h>
#include <kisRail/kisTrackLayout.h>

//--------------------------------------------------------------------------
// Building track with the pointer. In Lay mode the piece that would go where the pointer is floats
// above the ground (kisTrackNetworkPieceAt):
// - the primary button (click, tap) lays it;
// - the secondary button (right click, long press) removes the piece under the pointer;
// - 'r' (two-finger tap) turns a free piece by 45 degrees.
// In Switch mode the piece is a switch (kisTrackNetworkSwitchAt), in Station mode a station
// (kisTrackNetworkStationAt). In Remove mode the piece under the pointer lifts, and the primary button
// removes it too.
//--------------------------------------------------------------------------
struct kisTrackBuilder
{
    kisEntityHandle m_preview = k_kisInvalidEntity;
    kisTrackPieceType m_previewType = kisTrackPieceType::Straight;
    uint32_t m_lifted = UINT32_MAX;         // The layout's piece lifted in Remove mode.
    uint8_t m_freeDirection = 0;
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
// What Switch and Station mode lay: which switch, and how many tracks a station has.
//--------------------------------------------------------------------------
struct kisTrackBuilderChoice
{
    kisTrackPieceType m_switch = kisTrackPieceType::SwitchLeft;
    uint32_t m_nStationTracks = 1;
};

//--------------------------------------------------------------------------
// Acts on this frame's input: lays or removes pieces of the layout, and moves the preview.
//--------------------------------------------------------------------------
void kisTrackBuilderUpdate(kisWorld& world, kisTrackBuilder& builder, kisTrackLayout& layout, kisTrackBuilderMode mode, const kisTrackBuilderChoice& choice);
