#include "UnitCpp/UnitCpp.h"
#include <kisRail/kisRailDemo.h>
#include <kisRail/kisStation.h>
#include <kisRail/kisTrackNetwork.h>

//--------------------------------------------------------------------------
// A station's tracks run side by side, a track spacing apart to the left, each starting a stagger
// further along than the last and ending as much before; its footprint reaches across its platforms to
// its building, beyond its last track.
//--------------------------------------------------------------------------
TEST(Station, TracksAndFootprint)
{
    const float length = k_kisTrackUnit * (float)k_kisStationUnits;
    for(uint32_t nTracks = 1; nTracks <= k_kisStationMaxPlatformTracks; ++nTracks)
    {
        kisTrackPiece station;
        station.m_type = kisStationPieceType(nTracks);
        TEST_EQUAL(kisStationPlatformTracks(station.m_type), nTracks);

        kisTrackEnd ends[k_kisTrackPieceMaxEnds];
        TEST_EQUAL(kisTrackPieceEnds(station, ends), 2 * nTracks);
        for(uint32_t i = 0; i < nTracks; ++i)
        {
            const kisVec2 start = kisTrackPointWorld(ends[2 * i].m_point);
            const kisVec2 end = kisTrackPointWorld(ends[2 * i + 1].m_point);
            TEST_APPROX_EQUAL(start.x, -(float)i * k_kisStationTrackSpacing, 1e-3f);
            TEST_APPROX_EQUAL(end.x, start.x, 1e-3f);
            TEST_APPROX_EQUAL(start.y, (float)i * k_kisStationTrackStagger, 1e-3f);
            TEST_APPROX_EQUAL(end.y, length - (float)i * k_kisStationTrackStagger, 1e-3f);
            TEST_EQUAL((uint32_t)ends[2 * i].m_direction, 4u);
            TEST_EQUAL((uint32_t)ends[2 * i + 1].m_direction, 0u);

            // Its line runs between its ends.
            TEST_APPROX_EQUAL(glm::distance(kisTrackPieceLinePoint(station.m_type, i, 0.0f), start), 0.0f, 1e-3f);
            TEST_APPROX_EQUAL(glm::distance(kisTrackPieceLinePoint(station.m_type, i, kisTrackPieceLineLength(station.m_type, i)), end), 0.0f, 1e-3f);
        }

        kisVec2 points[k_kisTrackMaxSamples];
        const uint32_t n = kisTrackPieceFootprint(station, points);
        float xMin = 0.0f, xMax = 0.0f;
        for(uint32_t i = 0; i < n; ++i)
        {
            xMin = points[i].x < xMin ? points[i].x : xMin;
            xMax = points[i].x > xMax ? points[i].x : xMax;
            TEST_TRUE(points[i].y > -1e-3f && points[i].y < length + 1e-3f);
        }
        TEST_APPROX_EQUAL(xMax, 0.0f, 1e-3f);
        TEST_APPROX_EQUAL(xMin, kisStationTrackX(nTracks - 1) - k_kisStationSideWidth, 1e-3f);
    }
}

//--------------------------------------------------------------------------
// From a switch, its arc, a diagonal straight and an arc back reach a station's second track exactly.
//--------------------------------------------------------------------------
TEST(Station, SecondTrackFromSwitch)
{
    const kisTrackPiece points = {kisTrackPieceType::SwitchLeft, kisTrackPoint(), 0};
    const kisTrackPiece station = {kisTrackPieceType::Station2, kisTrackPoint{{0, 0}, {2, 0}}, 0};
    kisTrackEnd switchEnds[k_kisTrackPieceMaxEnds];
    kisTrackPieceEnds(points, switchEnds);
    kisTrackEnd afterDiagonal;
    const kisTrackPiece diagonal = kisTrackContinue(switchEnds[2], kisTrackTurn::Ahead, afterDiagonal);
    kisTrackEnd afterArc;
    const kisTrackPiece arc = kisTrackContinue(afterDiagonal, kisTrackTurn::Right, afterArc);
    kisTrackEnd stationEnds[k_kisTrackPieceMaxEnds];
    kisTrackPieceEnds(station, stationEnds);
    TEST_TRUE(afterArc.m_point == stationEnds[2].m_point);
    TEST_EQUAL((uint32_t)afterArc.m_direction, 0u);

    // All of it goes in, with a straight from the switch to the station's first track.
    kisTrackNetwork network;
    const kisTrackPiece pieces[] = {points, {kisTrackPieceType::Straight, switchEnds[1].m_point, 0}, diagonal, arc, station};
    for(const kisTrackPiece& piece : pieces)
    {
        TEST_TRUE(kisTrackNetworkCanAdd(network, piece));
        kisTrackNetworkAdd(network, piece);
    }
    kisTrackEnd open[8];
    TEST_EQUAL(kisTrackNetworkOpenEnds(network, open, 8), 3u);      // The switch's start and the station's far ends.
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
    const kisVec2 middle = kisStationLocalMiddle(kisTrackPieceType::Station2);
    TEST_TRUE(kisTrackNetworkStationAt(network, kisVec2(middle.x, 20.0f + middle.y), 2, 0, station));
    TEST_TRUE(station.m_type == kisTrackPieceType::Station2);
    TEST_TRUE(station.m_origin == (kisTrackPoint{{0, 0}, {1, 0}}));
    TEST_EQUAL((uint32_t)station.m_direction, 0u);

    TEST_TRUE(kisTrackNetworkStationAt(network, kisVec2(-middle.x, 20.0f + middle.y), 2, 0, station));
    TEST_TRUE(station.m_origin == (kisTrackPoint{{0, 0}, {1 + k_kisStationUnits, 0}}));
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
    TEST_TRUE(next.m_origin == (kisTrackPoint{{0, 0}, {1 + k_kisStationUnits, 0}}));
    TEST_TRUE(kisTrackNetworkCanAdd(network, next));

    // Nothing goes across its platform, and pointing at it finds it.
    kisTrackPiece across;
    across.m_origin = kisTrackPoint{{-1, 0}, {2, 0}};
    across.m_direction = 6;
    TEST_FALSE(kisTrackNetworkCanAdd(network, across));
    TEST_EQUAL(kisTrackNetworkPieceNear(network, kisVec2(-12.0f, 50.0f), 4.0f), 1u);
}

//--------------------------------------------------------------------------
// Away from track, a free station starts a unit before the cell, heading the free direction.
//--------------------------------------------------------------------------
TEST(Station, FreeStation)
{
    kisTrackNetwork network;
    kisTrackPiece station;
    TEST_TRUE(kisTrackNetworkStationAt(network, kisVec2(200.0f, 200.0f), 1, 2, station));
    TEST_EQUAL((uint32_t)station.m_direction, 2u);
    TEST_TRUE(station.m_origin == (kisTrackPoint{{11, 0}, {10, 0}}));     // Heading west, from east of the cell.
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
        kisTrackNetworkAdd(network, pieces[i]);
    }
    kisTrackEnd ends[8];
    TEST_EQUAL(kisTrackNetworkOpenEnds(network, ends, 8), 0u);
}
