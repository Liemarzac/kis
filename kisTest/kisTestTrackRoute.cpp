#include "UnitCpp/UnitCpp.h"
#include <kisRail/kisRailDemo.h>
#include <kisRail/kisTrackRoute.h>
#include <kisRail/kisTrain.h>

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
    if(route.m_junction.m_slot != k_kisTrackInvalidPiece)
    {
        if(!kisTrackNetworkCanAdd(network, route.m_junction.m_switch, route.m_junction.m_slot))
        {
            return false;
        }
        kisTrackNetworkPlaceJunction(network, route.m_junction);
    }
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

//--------------------------------------------------------------------------
// The switches that can take the place of a piece have a line exactly along it, and a position on the
// piece stays in place, heading the same way, on that line.
//--------------------------------------------------------------------------
TEST(TrackRoute, JunctionsOfPieces)
{
    const kisTrackPieceType types[] = {kisTrackPieceType::Straight, kisTrackPieceType::ArcLeft, kisTrackPieceType::ArcRight, kisTrackPieceType::SwitchLeft, kisTrackPieceType::Station1};
    const uint32_t counts[] = {4, 2, 2, 0, 0};
    for(uint32_t iType = 0; iType < 5; ++iType)
    {
        for(uint8_t d = 0; d < k_kisTrackDirections; ++d)
        {
            kisTrackNetwork network;
            kisTrackNetworkAdd(network, kisTrackPiece{types[iType], kisTrackCellStart(kisGridCell{2, -1}, d), d});
            kisTrackJunction junctions[k_kisTrackPieceMaxJunctions];
            const uint32_t n = kisTrackNetworkJunctions(network, 0, junctions);
            TEST_EQUAL(n, counts[iType]);
            for(uint32_t i = 0; i < n; ++i)
            {
                kisTrackNetwork after = network;
                kisTrackNetworkPlaceJunction(after, junctions[i]);
                for(float s = 1.0f; s < 20.0f; s += 6.0f)
                {
                    const kisTrackPosition position{0, 0, s, 1};
                    kisVec2 heading, headingAfter;
                    const kisVec2 point = kisTrackPositionWorld(network, position, &heading);
                    const kisVec2 pointAfter = kisTrackPositionWorld(after, kisTrackPositionAfterJunction(position, junctions[i]), &headingAfter);
                    TEST_TRUE(glm::length(point - pointAfter) < 0.01f);
                    TEST_TRUE(glm::dot(heading, headingAfter) > 0.999f);
                }
            }
        }
    }
}

//--------------------------------------------------------------------------
// Drawn onto the side of a straight, whichever way it is laid, a route joins it by a switch, set the
// way the straight ran, without other open ends.
//--------------------------------------------------------------------------
TEST(TrackRoute, JoinsSideOfTrack)
{
    for(uint8_t d = 0; d < k_kisTrackDirections; ++d)
    {
        kisTrackNetwork network;
        kisTrackEnd end = {kisTrackCellStart(kisGridCell(), d), d};
        for(uint32_t i = 0; i < 9; ++i)
        {
            kisTrackNetworkAdd(network, kisTrackContinue(end, kisTrackTurn::Ahead, end));
        }
        // A piece heading at the track, along each direction that meets it, from a way off.
        const kisVec2 middle = kisTrackPieceMiddle(network.m_slots[4].m_piece);
        for(int32_t turn = 1; turn <= 3; ++turn)
        {
            const uint8_t towards = kisTrackTurnDirection(d, turn);
            const kisGridCell cell = kisGridCellAt(middle - kisVec2(kisTrackPointWorld(kisTrackDirectionStep(towards))) * 4.0f);
            kisTrackNetwork joined = network;
            const kisTrackPiece from = {kisTrackPieceType::Straight, kisTrackCellStart(cell, towards), towards};
            TEST_TRUE(kisTrackNetworkCanAdd(joined, from));
            kisTrackNetworkAdd(joined, from);
            kisTrackRoute route;
            kisVec2 pointer = kisTrackPointWorld(kisTrackPieceFarEnd(from).m_point);
            TEST_TRUE(kisTrackRouteBegin(joined, pointer, route));
            dragTo(joined, route, pointer, middle);
            TEST_TRUE(route.m_junction.m_slot != k_kisTrackInvalidPiece);
            TEST_TRUE(layRoute(joined, route));
            TEST_EQUAL(openEnds(joined), 3u);
        }
    }
}

//--------------------------------------------------------------------------
// A station laid diagonally inside the starting loop is connected to it at both ends, by a drag from
// each. Pulling back drops the switch, and a drag that stays by its own end makes none.
//--------------------------------------------------------------------------
TEST(TrackRoute, ConnectsDiagonalStation)
{
    for(const uint8_t d : {(uint8_t)7, (uint8_t)1})
    {
        kisTrackNetwork network;
        kisTrackPiece pieces[k_kisRailDemoMaxPieces];
        const uint32_t n = kisRailDemoLayout(pieces);
        for(uint32_t i = 0; i < n; ++i)
        {
            kisTrackNetworkAdd(network, pieces[i]);
        }
        // Straight on from its ends the loop has straights or arcs, not its own switches or station.
        const kisGridCell cell = d == 7 ? kisGridCell{2, 1} : kisGridCell{3, 2};
        const kisTrackPiece station = {kisTrackPieceType::Station1, kisTrackCellStart(cell, d), d};
        TEST_TRUE(kisTrackNetworkCanAdd(network, station));
        kisTrackNetworkAdd(network, station);
        TEST_EQUAL(openEnds(network), 2u);

        kisTrackEnd ends[k_kisTrackPieceMaxEnds];
        kisTrackPieceEnds(station, ends);
        for(uint32_t i = 0; i < 2; ++i)
        {
            const kisVec2 start = kisTrackPointWorld(ends[i].m_point);
            const kisVec2 out = kisTrackPointWorld(kisTrackDirectionHalfStep(ends[i].m_direction));
            // Straight on until it is over the loop.
            kisVec2 onLoop = start + out;
            uint32_t reached = k_kisTrackInvalidPiece;
            while(glm::length(onLoop - start) < 200.0f && (reached = kisTrackNetworkPieceNear(network, onLoop, 1.0f)) == k_kisTrackInvalidPiece)
            {
                onLoop += out * 0.05f;
            }
            TEST_TRUE(reached < n);
            kisTrackRoute route;
            kisVec2 pointer = start;
            TEST_TRUE(kisTrackRouteBegin(network, pointer, route));
            dragTo(network, route, pointer, start + out * 0.3f);
            TEST_TRUE(route.m_junction.m_slot == k_kisTrackInvalidPiece);
            dragTo(network, route, pointer, onLoop);
            TEST_TRUE(route.m_junction.m_slot != k_kisTrackInvalidPiece);
            dragTo(network, route, pointer, start);
            TEST_TRUE(route.m_junction.m_slot == k_kisTrackInvalidPiece);
            TEST_EQUAL(route.m_nPieces, 0u);
            dragTo(network, route, pointer, onLoop);
            TEST_TRUE(route.m_junction.m_slot != k_kisTrackInvalidPiece);
            TEST_TRUE(layRoute(network, route));
        }
        TEST_EQUAL(openEnds(network), 0u);
    }
}

//--------------------------------------------------------------------------
// Track drawn alongside other track, a cell away, does not join it.
//--------------------------------------------------------------------------
TEST(TrackRoute, AlongsideStaysApart)
{
    kisTrackNetwork network;
    for(int32_t y = 0; y < 8; ++y)
    {
        kisTrackNetworkAdd(network, kisTrackPiece{kisTrackPieceType::Straight, kisTrackCellStart(kisGridCell{0, y}, 0), 0});
    }
    kisTrackNetworkAdd(network, kisTrackPiece{kisTrackPieceType::Straight, kisTrackCellStart(kisGridCell{1, 0}, 0), 0});
    kisTrackRoute route;
    kisVec2 pointer(20.0f, 10.0f);
    TEST_TRUE(kisTrackRouteBegin(network, pointer, route));
    dragTo(network, route, pointer, kisVec2(17.0f, 90.0f));
    TEST_TRUE(route.m_junction.m_slot == k_kisTrackInvalidPiece);
    TEST_EQUAL(route.m_nPieces, 4u);
}
