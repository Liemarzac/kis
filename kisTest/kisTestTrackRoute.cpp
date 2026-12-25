#include "UnitCpp/UnitCpp.h"
#include <kisRail/kisTrackRoute.h>

static kisTrackRouteSearch s_search;

//--------------------------------------------------------------------------
// Drags the route from where the pointer was to the point, a few metres at a time.
//--------------------------------------------------------------------------
static void dragTo(const kisTrackNetwork& network, kisTrackRoute& route, kisVec2& pointer, kisVec2 point)
{
    const kisVec2 from = pointer;
    const uint32_t n = (uint32_t)ceilf(glm::length(point - from) / 4.0f);
    for(uint32_t i = 1; i <= n; ++i)
    {
        pointer = glm::mix(from, point, (float)i / (float)n);
        kisTrackRouteUpdate(network, s_search, route, pointer);
    }
}

//--------------------------------------------------------------------------
// Lays the route in the network; false if a piece does not fit.
//--------------------------------------------------------------------------
static bool layRoute(kisTrackNetwork& network, const kisTrackRoute& route)
{
    for(uint32_t i = 0; i < route.m_nPieces; ++i)
    {
        if(!kisTrackNetworkCanAdd(network, route.m_pieces[i]))
        {
            return false;
        }
        kisTrackNetworkAdd(network, route.m_pieces[i]);
    }
    return true;
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
static float distanceLeft(const kisTrackRoute& route, kisVec2 point)
{
    return glm::length(kisTrackPointWorld(kisTrackRouteEnd(route, route.m_nPieces).m_point) - point);
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
static uint32_t openEnds(const kisTrackNetwork& network)
{
    kisTrackEnd ends[64];
    return kisTrackNetworkOpenEnds(network, ends, 64);
}

//--------------------------------------------------------------------------
// Drawn ahead, not quite straight, it is only straights; going back takes them up.
//--------------------------------------------------------------------------
TEST(TrackRoute, AheadAndBack)
{
    kisTrackNetwork network;
    kisTrackNetworkAdd(network, kisTrackPiece());
    kisTrackRoute route;
    kisVec2 pointer(3.0f, 24.0f);
    TEST_TRUE(kisTrackRouteBegin(network, pointer, route));
    TEST_FALSE(route.m_bFree);
    TEST_TRUE(route.m_start.m_point == kisTrackDirectionStep(0));

    dragTo(network, route, pointer, kisVec2(-5.0f, 80.0f));
    dragTo(network, route, pointer, kisVec2(4.0f, 140.0f));
    TEST_EQUAL(route.m_nPieces, 6u);
    for(uint32_t i = 0; i < route.m_nPieces; ++i)
    {
        TEST_TRUE(route.m_pieces[i].m_type == kisTrackPieceType::Straight);
    }

    dragTo(network, route, pointer, kisVec2(0.0f, 60.0f));
    TEST_EQUAL(route.m_nPieces, 2u);
    dragTo(network, route, pointer, kisVec2(0.0f, 20.0f));
    TEST_EQUAL(route.m_nPieces, 0u);
}

//--------------------------------------------------------------------------
// It gets near the pointer whichever way it goes, even in one jump, and what it lays fits.
//--------------------------------------------------------------------------
TEST(TrackRoute, ReachesPointer)
{
    const kisVec2 targets[] = {kisVec2(110.0f, 150.0f), kisVec2(-150.0f, 130.0f), kisVec2(90.0f, -60.0f), kisVec2(-60.0f, 20.0f)};
    for(const kisVec2 target : targets)
    {
        kisTrackNetwork network;
        kisTrackNetworkAdd(network, kisTrackPiece());
        kisTrackRoute route;
        TEST_TRUE(kisTrackRouteBegin(network, kisVec2(0.0f, 20.0f), route));
        kisTrackRouteUpdate(network, s_search, route, target);
        TEST_TRUE(distanceLeft(route, target) < 0.75f * k_kisTrackUnit);
        TEST_TRUE(layRoute(network, route));
    }
}

//--------------------------------------------------------------------------
// Track in the way is gone round.
//--------------------------------------------------------------------------
TEST(TrackRoute, GoesRoundTrack)
{
    kisTrackNetwork network;
    kisTrackNetworkAdd(network, kisTrackPiece());
    for(int32_t x = -2; x < 4; ++x)
    {
        kisTrackPiece wall;
        wall.m_origin = kisTrackPoint{2 * x + 1, 11};
        wall.m_direction = 6;
        kisTrackNetworkAdd(network, wall);
    }
    kisTrackRoute route;
    kisVec2 pointer(0.0f, 20.0f);
    TEST_TRUE(kisTrackRouteBegin(network, pointer, route));
    dragTo(network, route, pointer, kisVec2(0.0f, 160.0f));
    TEST_TRUE(distanceLeft(route, pointer) < 0.75f * k_kisTrackUnit);
    TEST_TRUE(layRoute(network, route));
}

//--------------------------------------------------------------------------
// Brought near an open end it joins it exactly: the far end of the track it started from, for a loop.
//--------------------------------------------------------------------------
TEST(TrackRoute, ClosesLoop)
{
    kisTrackNetwork network;
    kisTrackNetworkAdd(network, kisTrackPiece());
    kisTrackRoute route;
    kisVec2 pointer(0.0f, 20.0f);
    TEST_TRUE(kisTrackRouteBegin(network, pointer, route));
    const kisVec2 corners[] = {kisVec2(0.0f, 60.0f), kisVec2(80.0f, 60.0f), kisVec2(80.0f, -60.0f), kisVec2(5.0f, -60.0f), kisVec2(5.0f, -8.0f)};
    for(const kisVec2 corner : corners)
    {
        dragTo(network, route, pointer, corner);
    }
    TEST_TRUE(layRoute(network, route));
    TEST_EQUAL(openEnds(network), 0u);
}

//--------------------------------------------------------------------------
// On bare ground it starts across the cell towards the pointer, and can close on itself. It does
// not start on track away from its open ends.
//--------------------------------------------------------------------------
TEST(TrackRoute, FreeLoop)
{
    kisTrackNetwork network;
    kisTrackRoute route;
    kisVec2 pointer(62.0f, 1.0f);
    TEST_TRUE(kisTrackRouteBegin(network, pointer, route));
    TEST_TRUE(route.m_bFree);
    dragTo(network, route, pointer, kisVec2(110.0f, 1.0f));
    TEST_EQUAL((uint32_t)route.m_start.m_direction, 6u);
    TEST_TRUE(route.m_start.m_point == kisTrackCellStart(kisGridCell{3, 0}, 6));
    const kisVec2 corners[] = {kisVec2(140.0f, 80.0f), kisVec2(20.0f, 90.0f), kisVec2(0.0f, 10.0f), kisVec2(55.0f, 0.0f)};
    for(const kisVec2 corner : corners)
    {
        dragTo(network, route, pointer, corner);
    }
    TEST_TRUE(route.m_nPieces > 8);
    for(uint32_t i = 0; i < route.m_nPieces; ++i)
    {
        TEST_TRUE(kisTrackEndIsOnGrid(kisTrackPieceFarEnd(route.m_pieces[i])));
    }
    TEST_TRUE(layRoute(network, route));
    TEST_EQUAL(openEnds(network), 0u);
    TEST_FALSE(kisTrackRouteBegin(network, kisTrackPieceMiddle(route.m_pieces[3]), route));
}

//--------------------------------------------------------------------------
// Two open ends facing each other in any directions and cells a way apart are joined, exactly.
//--------------------------------------------------------------------------
TEST(TrackRoute, JoinsAnyEnd)
{
    for(uint8_t d = 0; d < k_kisTrackDirections; ++d)
    {
        for(int32_t x = -1; x <= 1; ++x)
        {
            kisTrackNetwork network;
            kisTrackNetworkAdd(network, kisTrackPiece{kisTrackPieceType::Straight, kisTrackCellStart(kisGridCell(), 0), 0});
            const kisTrackPiece far = {kisTrackPieceType::Straight, kisTrackCellStart(kisGridCell{x, 7}, d), d};
            kisTrackNetworkAdd(network, far);
            kisTrackRoute route;
            kisVec2 pointer(0.0f, 10.0f);
            TEST_TRUE(kisTrackRouteBegin(network, pointer, route));
            dragTo(network, route, pointer, kisTrackPointWorld(far.m_origin));
            TEST_TRUE(layRoute(network, route));
            TEST_EQUAL(openEnds(network), 2u);
        }
    }
}
