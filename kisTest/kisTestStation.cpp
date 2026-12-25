#include "UnitCpp/UnitCpp.h"
#include <kisRail/kisRailDemo.h>
#include <kisRail/kisStation.h>
#include <kisRail/kisTrackNetwork.h>

//--------------------------------------------------------------------------
// A station's tracks run side by side and start and end level, a cell apart along the grid, a cell's
// diagonal apart laid diagonally; its footprint reaches across its platforms to its building, beyond its
// last track.
//--------------------------------------------------------------------------
TEST(Station, TracksAndFootprint)
{
    for(uint32_t i = 0; i < 2 * k_kisStationMaxPlatformTracks; ++i)
    {
        const bool bDiagonal = i % 2 != 0;
        const uint32_t nTracks = i / 2 + 1;
        const float spacing = bDiagonal ? 28.2843f : 20.0f;
        const float length = bDiagonal ? 56.5685f : 60.0f;
        kisTrackPiece station;
        station.m_type = kisStationPieceType(nTracks);
        station.m_direction = bDiagonal ? 1 : 0;
        TEST_EQUAL(kisStationPlatformTracks(station.m_type), nTracks);

        kisTrackEnd ends[k_kisTrackPieceMaxEnds];
        TEST_EQUAL(kisTrackPieceEnds(station, ends), 2 * nTracks);
        const kisVec2 ahead = glm::normalize(kisTrackPointWorld(kisTrackDirectionStep(station.m_direction)));
        const kisVec2 left(-ahead.y, ahead.x);
        for(uint32_t iTrack = 0; iTrack < nTracks; ++iTrack)
        {
            const kisVec2 start = left * ((float)iTrack * spacing);
            TEST_APPROX_EQUAL(glm::distance(kisTrackPointWorld(ends[2 * iTrack].m_point), start), 0.0f, 1e-3f);
            TEST_APPROX_EQUAL(glm::distance(kisTrackPointWorld(ends[2 * iTrack + 1].m_point), start + ahead * length), 0.0f, 1e-3f);
            TEST_EQUAL((uint32_t)ends[2 * iTrack].m_direction, station.m_direction + 4u);
            TEST_EQUAL((uint32_t)ends[2 * iTrack + 1].m_direction, (uint32_t)station.m_direction);
        }

        kisVec2 points[k_kisTrackMaxSamples];
        const uint32_t n = kisTrackPieceFootprint(station, points);
        float leftMin = 0.0f, leftMax = 0.0f;
        for(uint32_t iPoint = 0; iPoint < n; ++iPoint)
        {
            leftMin = glm::min(leftMin, glm::dot(points[iPoint], left));
            leftMax = glm::max(leftMax, glm::dot(points[iPoint], left));
            const float along = glm::dot(points[iPoint], ahead);
            TEST_TRUE(along > -1e-3f && along < length + 1e-3f);
        }
        TEST_APPROX_EQUAL(leftMin, 0.0f, 1e-3f);
        TEST_APPROX_EQUAL(leftMax, (float)(nTracks - 1) * spacing + k_kisStationSideWidth, 1e-3f);
    }
}

//--------------------------------------------------------------------------
// From a switch, its arc and an arc back reach a station's second track exactly, in the 4 directions
// along the grid; in the diagonal ones, with a straight between them.
//--------------------------------------------------------------------------
TEST(Station, SecondTrackFromSwitch)
{
    for(uint8_t d = 0; d < k_kisTrackDirections; ++d)
    {
        const kisTrackPiece points = {kisTrackPieceType::SwitchLeft, kisTrackCellStart(kisGridCell(), d), d};
        kisTrackEnd switchEnds[k_kisTrackPieceMaxEnds];
        kisTrackPieceEnds(points, switchEnds);
        kisTrackTurn turns[2];
        kisTrackPiece branch[2];
        const uint32_t nBranch = kisTrackParseTurns(kisTrackDirectionIsDiagonal(d) ? "AR" : "R", turns, 2);
        const kisTrackEnd branchEnd = kisTrackLay(switchEnds[2], turns, nBranch, branch);

        const kisTrackPiece straight = {kisTrackPieceType::Straight, switchEnds[1].m_point, d};
        const kisTrackPiece station = {kisTrackPieceType::Station2, kisTrackPieceFarEnd(straight).m_point, d};
        kisTrackEnd stationEnds[k_kisTrackPieceMaxEnds];
        kisTrackPieceEnds(station, stationEnds);
        TEST_TRUE(branchEnd.m_point == stationEnds[2].m_point);
        TEST_EQUAL((uint32_t)branchEnd.m_direction, (uint32_t)d);

        // All of it goes in.
        kisTrackNetwork network;
        const kisTrackPiece pieces[] = {points, straight, station, branch[0], branch[1]};
        for(uint32_t i = 0; i < 3 + nBranch; ++i)
        {
            TEST_TRUE(kisTrackNetworkCanAdd(network, pieces[i]));
            kisTrackNetworkAdd(network, pieces[i]);
        }
        kisTrackEnd open[8];
        TEST_EQUAL(kisTrackNetworkOpenEnds(network, open, 8), 3u);      // The switch's start and the station's far ends.
    }
}

//--------------------------------------------------------------------------
// Pointing beyond an open end places the station on from it, its platforms on the side pointed at:
// pointing to the right lays it the other way round. Track goes on from its tracks' far ends, and nothing
// else goes on it.
//--------------------------------------------------------------------------
TEST(Station, PlacedFromOpenEnd)
{
    kisTrackNetwork network;
    kisTrackNetworkAdd(network, kisTrackPiece());       // A straight from the origin heading north.

    kisTrackPiece station;
    const kisVec2 middle = kisStationLocalMiddle(kisTrackPiece{kisTrackPieceType::Station2, kisTrackPoint(), 0});
    TEST_TRUE(kisTrackNetworkStationAt(network, kisVec2(middle.x, 20.0f + middle.y), 2, 0, station));
    TEST_TRUE(station.m_type == kisTrackPieceType::Station2);
    TEST_TRUE(station.m_origin == (kisTrackPoint{0, 2}));
    TEST_EQUAL((uint32_t)station.m_direction, 0u);

    TEST_TRUE(kisTrackNetworkStationAt(network, kisVec2(-middle.x, 20.0f + middle.y), 2, 0, station));
    TEST_TRUE(station.m_origin == (kisTrackPoint{0, 2 * (1 + k_kisStationUnits)}));
    TEST_EQUAL((uint32_t)station.m_direction, 4u);

    // Laid, it joins the straight, and track goes on from its far ends.
    TEST_TRUE(kisTrackNetworkStationAt(network, kisVec2(middle.x, 20.0f + middle.y), 2, 0, station));
    TEST_TRUE(kisTrackNetworkCanAdd(network, station));
    kisTrackNetworkAdd(network, station);
    kisTrackEnd ends[k_kisTrackPieceMaxEnds];
    kisTrackPieceEnds(station, ends);
    TEST_TRUE(kisTrackNetworkIsJoined(network, ends[0]));
    TEST_FALSE(kisTrackNetworkIsJoined(network, ends[1]));
    kisTrackEnd open[8];
    TEST_EQUAL(kisTrackNetworkOpenEnds(network, open, 8), 4u);

    kisTrackPiece next;
    TEST_TRUE(kisTrackNetworkPieceAt(network, kisVec2(0.0f, 90.0f), 0, next));
    TEST_TRUE(next.m_origin == (kisTrackPoint{0, 2 * (1 + k_kisStationUnits)}));
    TEST_TRUE(kisTrackNetworkCanAdd(network, next));

    // Nothing goes across its platform, and pointing at it finds it.
    kisTrackPiece across;
    across.m_origin = kisTrackPoint{-1, 5};
    across.m_direction = 6;
    TEST_FALSE(kisTrackNetworkCanAdd(network, across));
    TEST_EQUAL(kisTrackNetworkPieceNear(network, kisVec2(-12.0f, 50.0f), 4.0f), 1u);
}

//--------------------------------------------------------------------------
// Away from track, a free station starts a straight before the cell, heading the free direction, any of 8.
//--------------------------------------------------------------------------
TEST(Station, FreeStation)
{
    for(uint8_t d = 0; d < k_kisTrackDirections; ++d)
    {
        kisTrackNetwork network;
        kisTrackPiece station;
        TEST_TRUE(kisTrackNetworkStationAt(network, kisVec2(200.0f, 200.0f), 1, d, station));
        TEST_EQUAL((uint32_t)station.m_direction, (uint32_t)d);
        TEST_TRUE(station.m_origin + kisTrackDirectionStep(d) == kisTrackCellStart(kisGridCell{10, 10}, d));
        TEST_TRUE(kisTrackEndIsOnGrid(kisTrackPieceFarEnd(station)));
    }
}

//--------------------------------------------------------------------------
// The game's demo layout: every piece goes in, and no end is left open.
//--------------------------------------------------------------------------
TEST(Station, DemoLayout)
{
    kisTrackPiece pieces[k_kisRailDemoMaxPieces];
    const uint32_t n = kisRailDemoLayout(pieces);
    kisTrackNetwork network;
    for(uint32_t i = 0; i < n; ++i)
    {
        TEST_TRUE(kisTrackNetworkCanAdd(network, pieces[i]));
        TEST_TRUE(kisTrackEndIsOnGrid(kisTrackPieceFarEnd(pieces[i])));
        kisTrackNetworkAdd(network, pieces[i]);
    }
    TEST_EQUAL((uint32_t)pieces[k_kisRailDemoSecondSide].m_direction, 4u);
    kisTrackEnd ends[8];
    TEST_EQUAL(kisTrackNetworkOpenEnds(network, ends, 8), 0u);
}
