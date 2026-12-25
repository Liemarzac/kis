#include "UnitCpp/UnitCpp.h"
#include <kisRail/kisRailDemo.h>
#include <kisRail/kisTrain.h>

//--------------------------------------------------------------------------
// Lays the turns from the origin heading north into the network.
//--------------------------------------------------------------------------
static void addTurns(kisTrackNetwork& network, const char* text)
{
    kisTrackTurn turns[64];
    kisTrackPiece pieces[64];
    const uint32_t n = kisTrackParseTurns(text, turns, 64);
    kisTrackLay(kisTrackEnd(), turns, n, pieces);
    for(uint32_t i = 0; i < n; ++i)
    {
        kisTrackNetworkAdd(network, pieces[i]);
    }
}

//--------------------------------------------------------------------------
// A position moves from piece to joined piece, and stops at an open end.
//--------------------------------------------------------------------------
TEST(Train, AdvanceAlongTrack)
{
    kisTrackNetwork network;
    addTurns(network, "AA");
    kisTrackPosition position{0, 0, 5.0f, 1};
    TEST_APPROX_EQUAL(kisTrackAdvance(network, position, 30.0f), 30.0f, 1e-4f);
    TEST_EQUAL(position.m_slot, 1u);
    TEST_APPROX_EQUAL(position.m_s, 15.0f, 1e-4f);
    TEST_APPROX_EQUAL(kisTrackPositionWorld(network, position).y, 35.0f, 1e-3f);

    TEST_APPROX_EQUAL(kisTrackAdvance(network, position, 30.0f), 5.0f, 1e-4f);      // To the far end.
    kisTrackPosition back = kisTrackPositionReversed(position);
    TEST_APPROX_EQUAL(kisTrackAdvance(network, back, 100.0f), 40.0f, 1e-4f);         // Back to the start.
    TEST_EQUAL(back.m_slot, 0u);
}

//--------------------------------------------------------------------------
// From its origin, a train takes a switch the way it is set; from either other end it goes through to
// the origin.
//--------------------------------------------------------------------------
TEST(Train, ThroughSwitch)
{
    kisTrackNetwork network;
    const kisTrackPiece points = {kisTrackPieceType::SwitchLeft, kisTrackPoint(), 0};
    kisTrackNetworkAdd(network, points);
    kisTrackEnd ends[k_kisTrackPieceMaxEnds];
    kisTrackPieceEnds(points, ends);
    kisTrackEnd next;
    kisTrackNetworkAdd(network, kisTrackContinue(ends[1], kisTrackTurn::Ahead, next));     // Slot 1.
    kisTrackNetworkAdd(network, kisTrackContinue(ends[2], kisTrackTurn::Ahead, next));     // Slot 2.

    kisTrackPosition position{0, 0, 0.0f, 1};
    kisTrackAdvance(network, position, 25.0f);
    TEST_EQUAL(position.m_slot, 1u);

    network.m_slots[0].m_bDiverging = true;
    position = kisTrackPosition{0, 0, 0.0f, 1};
    kisTrackEnd origin = {kisTrackPoint(), 4};
    uint32_t slot, iEnd;
    TEST_FALSE(kisTrackNetworkJoinedEnd(network, origin, slot, iEnd));
    position = kisTrackEnterPiece(network, 0, 0);
    TEST_EQUAL(position.m_line, 1u);
    kisTrackAdvance(network, position, 25.0f);
    TEST_EQUAL(position.m_slot, 2u);

    // Back from the straight branch: through to the origin, where the track ends.
    position = kisTrackPosition{1, 0, 10.0f, -1};
    const float moved = kisTrackAdvance(network, position, 100.0f);
    TEST_APPROX_EQUAL(moved, 30.0f, 1e-3f);
    TEST_EQUAL(position.m_slot, 0u);
    TEST_EQUAL(position.m_line, 0u);
    TEST_APPROX_EQUAL(position.m_s, 0.0f, 1e-4f);
}

//--------------------------------------------------------------------------
// A train placed on the demo layout runs round it without stopping, its bogies keeping their spacing,
// through the station's second track when the switches are set to it.
//--------------------------------------------------------------------------
TEST(Train, RunsRoundTheDemoLayout)
{
    kisTrackPiece pieces[k_kisRailDemoMaxPieces];
    const uint32_t n = kisRailDemoLayout(pieces);
    kisTrackNetwork network;
    for(uint32_t i = 0; i < n; ++i)
    {
        kisTrackNetworkAdd(network, pieces[i]);
    }
    network.m_slots[0].m_bDiverging = true;
    network.m_slots[k_kisRailDemoExitSwitch].m_bDiverging = true;

    kisTrain train;
    TEST_TRUE(kisTrainPlace(network, kisTrackPosition{k_kisRailDemoSecondSide + 3, 0, 10.0f, 1}, 4, train));
    TEST_EQUAL(train.m_nVehicles, 5u);
    TEST_FALSE(train.m_bRunning);
    kisTrainToggle(train);
    bool bUsedSecondTrack = false;
    for(uint32_t frame = 0; frame < 60 * 120; ++frame)
    {
        kisTrainUpdate(network, train, 1.0f / 60.0f);
        TEST_TRUE(train.m_bRunning);
        bUsedSecondTrack |= train.m_vehicles[0].m_front.m_slot == 2 && train.m_vehicles[0].m_front.m_line == 1;
        for(uint32_t i = 0; i < train.m_nVehicles; ++i)
        {
            const kisTrainVehicle& vehicle = train.m_vehicles[i];
            const float spacing = glm::distance(kisTrackPositionWorld(network, vehicle.m_front), kisTrackPositionWorld(network, vehicle.m_back));
            const float expected = kisTrainVehicleLength(vehicle) - 2.0f * k_kisTrainBogieInset;
            TEST_TRUE(spacing > expected - 0.3f && spacing < expected + 1e-3f);
        }
    }
    TEST_TRUE(bUsedSecondTrack);
    TEST_APPROX_EQUAL(train.m_speed, k_kisTrainMaxSpeed, 1e-4f);
}

//--------------------------------------------------------------------------
// A train stops at an open end, its front end at it; clicked, it turns round and goes back.
//--------------------------------------------------------------------------
TEST(Train, StopsAtTheEnd)
{
    kisTrackNetwork network;
    addTurns(network, "AAAA");
    kisTrain train;
    TEST_FALSE(kisTrainPlace(network, kisTrackPosition{0, 0, 10.0f, 1}, 4, train));     // Too little track behind.
    TEST_TRUE(kisTrainPlace(network, kisTrackPosition{1, 0, 15.0f, 1}, 1, train));
    kisTrainToggle(train);
    for(uint32_t frame = 0; frame < 60 * 20; ++frame)
    {
        kisTrainUpdate(network, train, 1.0f / 60.0f);
    }
    TEST_TRUE(train.m_bAtEnd);
    TEST_FALSE(train.m_bRunning);
    const kisVec2 front = kisTrackPositionWorld(network, train.m_vehicles[0].m_front);
    TEST_APPROX_EQUAL(front.y, 80.0f - k_kisTrainBogieInset, 1e-3f);

    // Turned round: the carriage leads now, and the locomotive is turned too.
    kisTrainToggle(train);
    TEST_TRUE(train.m_bRunning);
    TEST_FALSE(train.m_vehicles[0].m_bLocomotive);
    TEST_TRUE(train.m_vehicles[1].m_bTurned);
    for(uint32_t frame = 0; frame < 60; ++frame)
    {
        kisTrainUpdate(network, train, 1.0f / 60.0f);
    }
    TEST_TRUE(kisTrackPositionWorld(network, train.m_vehicles[0].m_front).y < 60.0f);
    TEST_TRUE(kisTrainIsOnPiece(train, 3));
    TEST_TRUE(kisTrainIsOnTrack(network, train));
}
