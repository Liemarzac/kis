#include "UnitCpp/UnitCpp.h"
#include <kisRail/kisRailDemo.h>
#include <kisRail/kisSignalling.h>

//--------------------------------------------------------------------------
// A straight line north from the origin, 10 pieces (200 m), with four signals facing north at y = 45,
// 70, 130 and 170, and one facing south at y = 100.
//--------------------------------------------------------------------------
struct kisTestSignalLine
{
    kisTrackNetwork m_network;
    kisTrackPosition m_signals[5];
};

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
static void makeSignalLine(kisTestSignalLine& line)
{
    kisTrackTurn turns[16];
    kisTrackPiece pieces[16];
    const uint32_t n = kisTrackParseTurns("AAAAAAAAAA", turns, 16);
    kisTrackLay(kisTrackEnd(), turns, n, pieces);
    for(uint32_t i = 0; i < n; ++i)
    {
        kisTrackNetworkAdd(line.m_network, pieces[i]);
    }
    line.m_signals[0] = kisTrackPosition{2, 0, 5.0f, 1};
    line.m_signals[1] = kisTrackPosition{3, 0, 10.0f, 1};
    line.m_signals[2] = kisTrackPosition{6, 0, 10.0f, 1};
    line.m_signals[3] = kisTrackPosition{8, 0, 10.0f, 1};
    line.m_signals[4] = kisTrackPosition{5, 0, 0.0f, -1};
}

//--------------------------------------------------------------------------
// A signal's block runs to the next signal facing its way, or to an open end.
//--------------------------------------------------------------------------
TEST(Signalling, Blocks)
{
    kisTestSignalLine line;
    makeSignalLine(line);
    kisTrackWalk block;
    kisSignalBlock(line.m_network, line.m_signals, 5, 1, block);
    TEST_EQUAL(block.m_signal, 2u);
    TEST_APPROX_EQUAL(block.m_length, 60.0f, 1e-3f);
    TEST_EQUAL(block.m_nSpans, 4u);
    kisSignalBlock(line.m_network, line.m_signals, 5, 3, block);
    TEST_EQUAL(block.m_signal, k_kisSignalNone);
    TEST_TRUE(block.m_bOpenEnd);
    TEST_APPROX_EQUAL(block.m_length, 30.0f, 1e-3f);
    kisSignalBlock(line.m_network, line.m_signals, 5, 4, block);
    TEST_TRUE(block.m_bOpenEnd);
    TEST_APPROX_EQUAL(block.m_length, 100.0f, 1e-3f);
}

//--------------------------------------------------------------------------
// A signal is placed with its lamps towards the viewer, whichever way the position given heads.
//--------------------------------------------------------------------------
TEST(Signalling, FacesTheViewer)
{
    kisTestSignalLine line;
    makeSignalLine(line);
    const kisTrackPosition north = line.m_signals[2];
    const kisTrackPosition south = kisTrackPositionReversed(north);

    // Lamps look back along the track: seen from the south, the signal governs the trains going north.
    TEST_EQUAL((int32_t)kisSignalPositionFacing(line.m_network, north, kisVec2(40.0f, -150.0f)).m_direction, 1);
    TEST_EQUAL((int32_t)kisSignalPositionFacing(line.m_network, south, kisVec2(40.0f, -150.0f)).m_direction, 1);
    TEST_EQUAL((int32_t)kisSignalPositionFacing(line.m_network, north, kisVec2(-40.0f, 300.0f)).m_direction, -1);
    TEST_EQUAL((int32_t)kisSignalPositionFacing(line.m_network, south, kisVec2(-40.0f, 300.0f)).m_direction, -1);
    TEST_APPROX_EQUAL(kisSignalPositionFacing(line.m_network, south, kisVec2(40.0f, -150.0f)).m_s, north.m_s, 1e-3f);
}

//--------------------------------------------------------------------------
// Red over a train, then yellow and double yellow behind it; yellow before an open end.
//--------------------------------------------------------------------------
TEST(Signalling, Aspects)
{
    kisTestSignalLine line;
    makeSignalLine(line);
    kisSignalAspect aspects[5];
    kisSignallingAspects(line.m_network, line.m_signals, 5, nullptr, 0, aspects);
    TEST_EQUAL((uint32_t)aspects[0], (uint32_t)kisSignalAspect::Green);
    TEST_EQUAL((uint32_t)aspects[1], (uint32_t)kisSignalAspect::Green);
    TEST_EQUAL((uint32_t)aspects[2], (uint32_t)kisSignalAspect::DoubleYellow);
    TEST_EQUAL((uint32_t)aspects[3], (uint32_t)kisSignalAspect::Yellow);
    TEST_EQUAL((uint32_t)aspects[4], (uint32_t)kisSignalAspect::Yellow);

    kisTrain train;
    TEST_TRUE(kisTrainPlace(line.m_network, kisTrackPosition{7, 0, 15.0f, 1}, 1, train));     // Front at y = 155.
    kisSignallingAspects(line.m_network, line.m_signals, 5, &train, 1, aspects);
    TEST_EQUAL((uint32_t)aspects[0], (uint32_t)kisSignalAspect::DoubleYellow);
    TEST_EQUAL((uint32_t)aspects[1], (uint32_t)kisSignalAspect::Yellow);
    TEST_EQUAL((uint32_t)aspects[2], (uint32_t)kisSignalAspect::Red);
    TEST_EQUAL((uint32_t)aspects[3], (uint32_t)kisSignalAspect::Yellow);
    TEST_EQUAL((uint32_t)aspects[4], (uint32_t)kisSignalAspect::Yellow);
}

//--------------------------------------------------------------------------
// A train stops before a signal at red, still running, and goes on once the block ahead is clear.
// Signals facing the other way don't stop it.
//--------------------------------------------------------------------------
TEST(Signalling, TrainStopsAtRed)
{
    kisTestSignalLine line;
    makeSignalLine(line);
    kisTrain trains[2];
    TEST_TRUE(kisTrainPlace(line.m_network, kisTrackPosition{7, 0, 15.0f, 1}, 1, trains[0]));
    TEST_TRUE(kisTrainPlace(line.m_network, kisTrackPosition{1, 0, 19.0f, 1}, 2, trains[1]));
    kisTrainToggle(trains[1]);
    for(uint32_t frame = 0; frame < 60 * 30; ++frame)
    {
        const float stop = kisTrainStopDistance(line.m_network, trains[1], trains, 2, 1, line.m_signals, 5);
        kisTrainUpdate(line.m_network, trains[1], 1.0f / 60.0f, stop);
    }
    TEST_TRUE(trains[1].m_bRunning);
    TEST_APPROX_EQUAL(trains[1].m_speed, 0.0f, 1e-3f);
    kisVec2 front = kisTrackPositionWorld(line.m_network, trains[1].m_vehicles[0].m_front);
    TEST_APPROX_EQUAL(front.y, 130.0f - k_kisSignalStopMargin - k_kisTrainBogieInset, 0.05f);

    trains[0].m_nVehicles = 0;      // The train ahead goes.
    for(uint32_t frame = 0; frame < 60 * 30; ++frame)
    {
        const float stop = kisTrainStopDistance(line.m_network, trains[1], trains, 2, 1, line.m_signals, 5);
        kisTrainUpdate(line.m_network, trains[1], 1.0f / 60.0f, stop);
    }
    TEST_TRUE(trains[1].m_bAtEnd);
    front = kisTrackPositionWorld(line.m_network, trains[1].m_vehicles[0].m_front);
    TEST_APPROX_EQUAL(front.y, 200.0f - k_kisTrainBogieInset, 1e-3f);
}

//--------------------------------------------------------------------------
// On the demo loop, a train is never stopped by itself, even by a signal whose block runs round to it.
// Two trains in the loop's four blocks keep apart.
//--------------------------------------------------------------------------
TEST(Signalling, DemoLoop)
{
    kisTrackPiece pieces[k_kisRailDemoMaxPieces];
    const uint32_t n = kisRailDemoLayout(pieces);
    kisTrackNetwork network;
    for(uint32_t i = 0; i < n; ++i)
    {
        kisTrackNetworkAdd(network, pieces[i]);
    }
    kisTrackPosition signals[k_kisRailDemoMaxSignals];
    const uint32_t nSignals = kisRailDemoSignals(pieces, signals);
    TEST_TRUE(nSignals >= 3);

    // One train, one signal: round and round.
    kisTrain trains[2];
    TEST_TRUE(kisTrainPlace(network, kisTrackPosition{k_kisRailDemoSecondSide + 4, 0, 10.0f, 1}, 3, trains[0]));
    kisTrainToggle(trains[0]);
    for(uint32_t frame = 0; frame < 60 * 60; ++frame)
    {
        const float stop = kisTrainStopDistance(network, trains[0], trains, 1, 0, signals, 1);
        TEST_TRUE(stop == FLT_MAX);
        kisTrainUpdate(network, trains[0], 1.0f / 60.0f, stop);
    }

    // Two trains, every signal: they never share a block's track, and both keep going.
    TEST_TRUE(kisTrainPlace(network, kisTrackPosition{k_kisRailDemoSecondSide + 4, 0, 10.0f, 1}, 4, trains[0]));
    TEST_TRUE(kisTrainPlace(network, kisTrackPosition{k_kisRailDemoLoopLast, 0, 10.0f, 1}, 4, trains[1]));
    kisTrainToggle(trains[0]);
    kisTrainToggle(trains[1]);
    float travelled[2] = {0.0f, 0.0f};
    for(uint32_t frame = 0; frame < 60 * 180; ++frame)
    {
        for(uint32_t i = 0; i < 2; ++i)
        {
            const float stop = kisTrainStopDistance(network, trains[i], trains, 2, i, signals, nSignals);
            kisTrainUpdate(network, trains[i], 1.0f / 60.0f, stop);
            travelled[i] += trains[i].m_speed / 60.0f;
        }
        for(uint32_t a = 0; a < trains[0].m_nVehicles; ++a)
        {
            for(uint32_t b = 0; b < trains[1].m_nVehicles; ++b)
            {
                const float distance = glm::distance(kisTrackPositionWorld(network, trains[0].m_vehicles[a].m_front), kisTrackPositionWorld(network, trains[1].m_vehicles[b].m_front));
                TEST_TRUE(distance > 8.0f);
            }
        }
    }
    TEST_TRUE(travelled[0] > 600.0f);
    TEST_TRUE(travelled[1] > 600.0f);
}

//--------------------------------------------------------------------------
// A left switch heading north from the origin, 4 straights before its origin (slots 1 to 4), and 4 on
// from its straight branch (5 to 8) and from its side branch (9 to 12).
//--------------------------------------------------------------------------
static void makeJunction(kisTrackNetwork& network)
{
    const kisTrackPiece points = {kisTrackPieceType::SwitchLeft, kisTrackPoint(), 0};
    kisTrackNetworkAdd(network, points);
    kisTrackEnd ends[k_kisTrackPieceMaxEnds];
    kisTrackPieceEnds(points, ends);
    for(uint32_t iEnd = 0; iEnd < 3; ++iEnd)
    {
        kisTrackEnd end = ends[iEnd];
        for(uint32_t i = 0; i < 4; ++i)
        {
            kisTrackEnd next;
            const kisTrackPiece piece = kisTrackContinue(end, kisTrackTurn::Ahead, next);
            kisTrackNetworkAdd(network, piece);
            end = next;
        }
    }
}

//--------------------------------------------------------------------------
// Runs the train for a while, with no signals.
//--------------------------------------------------------------------------
static void runTrain(const kisTrackNetwork& network, kisTrain& train, uint32_t nSeconds)
{
    for(uint32_t frame = 0; frame < 60 * nSeconds; ++frame)
    {
        kisTrainUpdate(network, train, 1.0f / 60.0f, kisTrainStopDistance(network, train, &train, 1, 0, nullptr, 0));
    }
}

//--------------------------------------------------------------------------
// The route a switch is set to is open both ways. A train from the other branch is held short of the
// switch, still running, until the switch is set for it.
//--------------------------------------------------------------------------
TEST(Switch, HoldsTrainsFromTheClosedBranch)
{
    for(uint32_t iSetting = 0; iSetting < 2; ++iSetting)
    {
        for(uint32_t iEnd = 0; iEnd < 3; ++iEnd)
        {
            kisTrackNetwork network;
            makeJunction(network);
            network.m_slots[0].m_bDiverging = iSetting == 1;
            const bool bAdmits = iEnd == 0 || iEnd == iSetting + 1;
            TEST_EQUAL(kisTrackSwitchAdmits(network.m_slots[0], iEnd), bAdmits);

            // Every branch is laid outwards from the switch: a train on it heads back along its pieces.
            kisTrain train;
            TEST_TRUE(kisTrainPlace(network, kisTrackPosition{2 + iEnd * 4, 0, 10.0f, -1}, 1, train));
            kisTrainToggle(train);
            runTrain(network, train, 30);
            if(!bAdmits)
            {
                TEST_TRUE(train.m_bRunning);
                TEST_APPROX_EQUAL(train.m_speed, 0.0f, 1e-3f);
                TEST_EQUAL(train.m_vehicles[0].m_front.m_slot, 1 + iEnd * 4);
                TEST_APPROX_EQUAL(train.m_vehicles[0].m_front.m_s, k_kisSignalStopMargin + k_kisTrainBogieInset, 0.05f);
                network.m_slots[0].m_bDiverging = iEnd == 2;
                runTrain(network, train, 30);
            }
            TEST_TRUE(train.m_bAtEnd);
            const uint32_t last = iEnd != 0 ? 4u : iSetting == 0 ? 8u : 12u;
            TEST_EQUAL(train.m_vehicles[0].m_front.m_slot, last);
        }
    }
}

//--------------------------------------------------------------------------
// A train placed across a switch set the other way goes on whole, all of it to its own branch.
//--------------------------------------------------------------------------
TEST(Switch, TrainPlacedAcrossStaysWhole)
{
    kisTrackNetwork network;
    makeJunction(network);
    kisTrain train;
    TEST_TRUE(kisTrainPlace(network, kisTrackPosition{9, 0, 5.0f, 1}, 4, train));       // On the side branch.
    TEST_FALSE(network.m_slots[0].m_bDiverging);
    TEST_TRUE(kisTrainIsOnPiece(train, 0));
    TEST_TRUE(kisTrainIsOnPiece(train, 1));
    kisTrainToggle(train);
    runTrain(network, train, 20);
    TEST_TRUE(train.m_bAtEnd);
    for(uint32_t i = 0; i < train.m_nVehicles; ++i)
    {
        TEST_TRUE(train.m_vehicles[i].m_front.m_slot >= 9 && train.m_vehicles[i].m_back.m_slot >= 9);
    }
}

//--------------------------------------------------------------------------
// A signal's block ends before a switch closed to its trains, and it shows yellow.
//--------------------------------------------------------------------------
TEST(Switch, ClosedSwitchEndsBlock)
{
    kisTrackNetwork network;
    makeJunction(network);
    const kisTrackPosition signal = {10, 0, 10.0f, -1};     // On the side branch, towards the switch.
    kisTrackWalk block;
    kisSignalBlock(network, &signal, 1, 0, block);
    TEST_TRUE(block.m_bClosedSwitch);
    TEST_FALSE(block.m_bOpenEnd);
    TEST_APPROX_EQUAL(block.m_length, 10.0f + 20.0f * (float)M_SQRT2, 1e-3f);
    kisSignalAspect aspect;
    kisSignallingAspects(network, &signal, 1, nullptr, 0, &aspect);
    TEST_EQUAL((uint32_t)aspect, (uint32_t)kisSignalAspect::Yellow);

    network.m_slots[0].m_bDiverging = true;
    kisSignalBlock(network, &signal, 1, 0, block);
    TEST_FALSE(block.m_bClosedSwitch);
    TEST_TRUE(block.m_bOpenEnd);
}
