#pragma once

#include <kisEngine/kisWorld.h>
#include <kisRail/kisTrackLayout.h>
#include <kisRail/kisSignalling.h>

const uint32_t k_kisTrainFleetMaxTrains = 8;

//--------------------------------------------------------------------------
// The trains in the world, on a layout's track, each vehicle an entity: the locomotive or a carriage
// (data/train/), drawn on the rails between its bogies. The tools:
// - Select drives them: the primary button on a train starts or stops it (see kisTrainToggle), and on a
//   switch sets it the other way, unless a train is on it. What a click would act on shows it: the train
//   lifts, or the switch's arrow does (kisTrackLayoutHighlightSwitch);
// - Train places them: over track, a train floats where the primary button would place it, its
//   locomotive at the pointer, facing along the track ('r' turns it round);
// - with any tool, the secondary button on a train removes it, and so does the primary in Remove mode.
// A train whose track is removed goes too. Trains stop at red signals and before switches closed to them
// (kisTrainStopDistance).
//--------------------------------------------------------------------------
struct kisTrainFleet
{
    kisTrain m_trains[k_kisTrainFleetMaxTrains];         // An unused one has no vehicles.
    bool m_bActive[k_kisTrainFleetMaxTrains] = {};
    kisEntityHandle m_entities[k_kisTrainFleetMaxTrains][k_kisTrainMaxVehicles];
    kisTrain m_preview;
    kisEntityHandle m_previewEntities[k_kisTrainMaxVehicles];
    uint32_t m_nPreviewEntities = 0;
    uint32_t m_nPreviewCarriages = 0;
    bool m_bPreviewReversed = false;
};

//--------------------------------------------------------------------------
// What the fleet does with the pointer this frame.
//--------------------------------------------------------------------------
enum class kisTrainFleetMode : uint8_t
{
    Select,         // The Select tool: starts and stops trains, sets switches.
    Train,          // The Train tool: places trains.
    Remove,         // The Remove tool: the primary button removes a train too.
    Other           // Another tool: only the secondary button, removing a train.
};

//--------------------------------------------------------------------------
// Acts on this frame's input, then moves the trains on by dt seconds, stopping at red signals (an
// unused entry of signals has no slot), and puts their vehicles where they are. A click it uses captures the pointer (kisInput::m_bPointerCaptured), so the track builder leaves
// it alone: update the fleet before the builder.
//--------------------------------------------------------------------------
void kisTrainFleetUpdate(kisWorld& world, kisTrainFleet& fleet, kisTrackLayout& layout, kisTrainFleetMode mode, uint32_t nCarriages, const kisTrackPosition* signals, uint32_t nSignals, float dt);

//--------------------------------------------------------------------------
// Adds a train, already placed on the layout's network (kisTrainPlace). Returns false if the fleet is
// full.
//--------------------------------------------------------------------------
bool kisTrainFleetAdd(kisWorld& world, kisTrainFleet& fleet, const kisTrackNetwork& network, const kisTrain& train);

//--------------------------------------------------------------------------
// Keeps the trains where they are once the junction's switch has taken the place of its piece.
//--------------------------------------------------------------------------
void kisTrainFleetFollowJunction(kisTrainFleet& fleet, const kisTrackJunction& junction);

//--------------------------------------------------------------------------
// Removes every train, and the preview.
//--------------------------------------------------------------------------
void kisTrainFleetDestroy(kisWorld& world, kisTrainFleet& fleet);
