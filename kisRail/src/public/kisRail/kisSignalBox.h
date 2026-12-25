#pragma once

#include <kisEngine/kisWorld.h>
#include <kisRail/kisSignal.h>
#include <kisRail/kisSignalling.h>
#include <kisRail/kisTrackLayout.h>

//--------------------------------------------------------------------------
// The signals on a layout's track: their track positions (kisSignalling.h) and their models, standing
// on the driver's left of the trains they govern, lamps towards them, showing what the trains on the
// track make them show. The Signal tool places them:
// - over track, a signal floats where the primary button would place it, beside the nearest point of
//   track, facing along it the way that turns its lamps most towards the camera ('r' turns it round,
//   until it is placed or the tool is left);
// - with any tool, the secondary button on a signal removes it, and so does the primary in Remove mode.
// A signal whose track is removed goes too.
//--------------------------------------------------------------------------
struct kisSignalBox
{
    kisTrackPosition m_positions[k_kisSignalMax];       // An unused entry has no slot.
    kisSignal m_signals[k_kisSignalMax];
    kisEntityHandle m_preview = k_kisInvalidEntity;
    bool m_bPreviewReversed = false;                    // Turned away from the camera, by 'r'.
};

//--------------------------------------------------------------------------
// What the signal box does with the pointer this frame.
//--------------------------------------------------------------------------
enum class kisSignalBoxMode : uint8_t
{
    Signal,         // The Signal tool.
    Remove,         // The Remove tool: the primary button removes a signal too.
    Other           // Another tool: only the secondary button, removing a signal.
};

//--------------------------------------------------------------------------
// Adds a signal at the position. Returns false if the box is full or its model cannot be loaded.
//--------------------------------------------------------------------------
bool kisSignalBoxAdd(kisWorld& world, kisSignalBox& box, const kisTrackNetwork& network, const kisTrackPosition& position);

//--------------------------------------------------------------------------
// Acts on this frame's input, removes signals whose track went, and shows each signal's aspect for the
// trains (an entry with no vehicles is not a train). A click it uses captures the pointer: update it
// before the track builder.
//--------------------------------------------------------------------------
void kisSignalBoxUpdate(kisWorld& world, kisSignalBox& box, const kisTrackLayout& layout, kisSignalBoxMode mode, const kisTrain* trains, uint32_t nTrains);

//--------------------------------------------------------------------------
// Keeps the signals where they are once the junction's switch has taken the place of its piece.
//--------------------------------------------------------------------------
void kisSignalBoxFollowJunction(kisSignalBox& box, const kisTrackJunction& junction);

//--------------------------------------------------------------------------
// Removes every signal, and the preview.
//--------------------------------------------------------------------------
void kisSignalBoxDestroy(kisWorld& world, kisSignalBox& box);
