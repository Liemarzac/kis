#include "UnitCpp/UnitCpp.h"
#include <kisEngine/kisCamera.h>
#include <kisRail/kisTrackNetwork.h>

//--------------------------------------------------------------------------
// Lays the turns from the origin heading north into the network, checking each piece can go in.
//--------------------------------------------------------------------------
static bool addTurns(kisTrackNetwork& network, const char* text)
{
    kisTrackTurn turns[64];
    kisTrackPiece pieces[64];
    const uint32_t n = kisTrackParseTurns(text, turns, 64);
    kisTrackLay(kisTrackEnd(), turns, n, pieces);
    for(uint32_t i = 0; i < n; ++i)
    {
        if(!kisTrackNetworkCanAdd(network, pieces[i]))
        {
            return false;
        }
        kisTrackNetworkAdd(network, pieces[i]);
    }
    return true;
}

//--------------------------------------------------------------------------
// A piece's ends face out of it: an arc's two, a switch's three.
//--------------------------------------------------------------------------
TEST(TrackNetwork, PieceEnds)
{
    kisTrackPiece arc;
    arc.m_type = kisTrackPieceType::ArcLeft;
    arc.m_direction = 2;        // West: it turns to south-west.
    kisTrackEnd ends[k_kisTrackPieceMaxEnds];
    TEST_EQUAL(kisTrackPieceEnds(arc, ends), 2u);
    TEST_TRUE(ends[0].m_point == kisTrackPoint());
    TEST_EQUAL((uint32_t)ends[0].m_direction, 6u);
    TEST_TRUE(ends[1].m_point == (kisTrackPoint{-2, -1}));
    TEST_EQUAL((uint32_t)ends[1].m_direction, 3u);

    kisTrackPiece points;
    points.m_type = kisTrackPieceType::SwitchRight;
    TEST_EQUAL(kisTrackPieceEnds(points, ends), 3u);
    TEST_TRUE(ends[1].m_point == (kisTrackPoint{0, 2}));
    TEST_EQUAL((uint32_t)ends[1].m_direction, 0u);
    TEST_TRUE(ends[2].m_point == (kisTrackPoint{1, 2}));
    TEST_EQUAL((uint32_t)ends[2].m_direction, 7u);

    // Joined by its arc's end to an open end heading south-west, it is turned and moved to meet it.
    const kisTrackEnd open = {kisTrackPoint{4, 6}, 3};
    const kisTrackPiece joining = kisTrackPieceJoining(kisTrackPieceType::SwitchRight, 2, open);
    kisTrackPieceEnds(joining, ends);
    TEST_TRUE(ends[2].m_point == open.m_point);
    TEST_EQUAL((uint32_t)ends[2].m_direction, 7u);
}

//--------------------------------------------------------------------------
// The switch laid where the pointer is: facing on from an open end, or trailing (its straight's end, or
// its arc's, joining it); the two pieces going on from it both fit.
//--------------------------------------------------------------------------
TEST(TrackNetwork, SwitchAtFollowsPointer)
{
    kisTrackNetwork network;
    kisTrackNetworkAdd(network, kisTrackPiece());       // From the origin to (0, 20), heading north.

    const kisVec2 middle = kisTrackPieceLocalMiddle(kisTrackPiece{kisTrackPieceType::SwitchLeft, kisTrackPoint(), 0});
    kisTrackPiece points;
    TEST_TRUE(kisTrackNetworkSwitchAt(network, kisVec2(0.0f, 20.0f) + middle, kisTrackPieceType::SwitchLeft, 0, points));
    TEST_TRUE(points.m_origin == (kisTrackPoint{0, 2}));
    TEST_EQUAL((uint32_t)points.m_direction, 0u);

    // Trailing: heading south from 40 m, its straight's end joining the straight.
    kisTrackPiece trailing;
    TEST_TRUE(kisTrackNetworkSwitchAt(network, kisVec2(0.0f, 40.0f) - middle, kisTrackPieceType::SwitchLeft, 0, trailing));
    TEST_TRUE(trailing.m_origin == (kisTrackPoint{0, 4}));
    TEST_EQUAL((uint32_t)trailing.m_direction, 4u);
    TEST_TRUE(kisTrackNetworkCanAdd(network, trailing));

    // Laid facing, a straight goes on from both its ends.
    kisTrackNetworkAdd(network, points);
    kisTrackEnd ends[k_kisTrackPieceMaxEnds];
    kisTrackPieceEnds(points, ends);
    kisTrackEnd next;
    const kisTrackPiece ahead = kisTrackContinue(ends[1], kisTrackTurn::Ahead, next);
    const kisTrackPiece diverging = kisTrackContinue(ends[2], kisTrackTurn::Ahead, next);
    TEST_TRUE(kisTrackNetworkCanAdd(network, ahead));
    kisTrackNetworkAdd(network, ahead);
    TEST_TRUE(kisTrackNetworkCanAdd(network, diverging));
}

//--------------------------------------------------------------------------
// In every direction, any of the three pieces goes on from each of a switch's branches, whatever goes on
// from the other: they part at once. A branch turned towards the other runs into it.
//--------------------------------------------------------------------------
TEST(TrackNetwork, SwitchBranchesPart)
{
    for(uint8_t d = 0; d < k_kisTrackDirections; ++d)
    {
        kisTrackNetwork network;
        const kisTrackPiece points = {kisTrackPieceType::SwitchLeft, kisTrackCellStart(kisGridCell(), d), d};
        kisTrackNetworkAdd(network, points);
        kisTrackEnd ends[k_kisTrackPieceMaxEnds];
        kisTrackPieceEnds(points, ends);
        const kisTrackTurn fromStraight[2] = {kisTrackTurn::Ahead, kisTrackTurn::Right};
        for(kisTrackTurn turn : fromStraight)
        {
            kisTrackEnd next;
            const uint32_t added = kisTrackNetworkAdd(network, kisTrackContinue(ends[1], turn, next));
            const kisTrackTurn fromArc[3] = {kisTrackTurn::Ahead, kisTrackTurn::Left, kisTrackTurn::Right};
            for(kisTrackTurn arcTurn : fromArc)
            {
                TEST_TRUE(kisTrackNetworkCanAdd(network, kisTrackContinue(ends[2], arcTurn, next)));
            }
            kisTrackNetworkRemove(network, added);
        }
    }
}

//--------------------------------------------------------------------------
// Parallel tracks in neighbouring cells fit, along the grid and diagonally.
//--------------------------------------------------------------------------
TEST(TrackNetwork, NeighbouringCells)
{
    kisTrackNetwork network;
    kisTrackNetworkAdd(network, kisTrackPiece{kisTrackPieceType::Straight, kisTrackCellStart(kisGridCell{0, 0}, 0), 0});
    TEST_TRUE(kisTrackNetworkCanAdd(network, kisTrackPiece{kisTrackPieceType::Straight, kisTrackCellStart(kisGridCell{1, 0}, 0), 0}));
    TEST_TRUE(kisTrackNetworkCanAdd(network, kisTrackPiece{kisTrackPieceType::Straight, kisTrackCellStart(kisGridCell{1, 0}, 7), 7}));
    TEST_FALSE(kisTrackNetworkCanAdd(network, kisTrackPiece{kisTrackPieceType::Straight, kisTrackCellStart(kisGridCell{0, 0}, 7), 7}));

    kisTrackNetwork diagonal;
    kisTrackNetworkAdd(diagonal, kisTrackPiece{kisTrackPieceType::Straight, kisTrackCellStart(kisGridCell{0, 0}, 7), 7});
    TEST_TRUE(kisTrackNetworkCanAdd(diagonal, kisTrackPiece{kisTrackPieceType::Straight, kisTrackCellStart(kisGridCell{1, 0}, 7), 7}));
}

//--------------------------------------------------------------------------
// Every piece of a closed loop goes in, and leaves no open end.
//--------------------------------------------------------------------------
TEST(TrackNetwork, LoopHasNoOpenEnd)
{
    kisTrackNetwork network;
    TEST_TRUE(addTurns(network, "AAALLALAL AAALLALAL"));
    kisTrackEnd ends[4];
    TEST_EQUAL(kisTrackNetworkOpenEnds(network, ends, 4), 0u);

    kisTrackNetwork octagon;
    TEST_TRUE(addTurns(octagon, "AL AL AL AL AL AL AL AL"));
    TEST_EQUAL(kisTrackNetworkOpenEnds(octagon, ends, 4), 0u);
}

//--------------------------------------------------------------------------
// Pieces clash where they cross, overlap, or meet without joining.
//--------------------------------------------------------------------------
TEST(TrackNetwork, Clashes)
{
    kisTrackNetwork network;
    kisTrackPiece north;
    kisTrackNetworkAdd(network, north);

    // The same piece again, or turned round on top of it.
    TEST_FALSE(kisTrackNetworkCanAdd(network, north));
    kisTrackPiece back;
    back.m_origin = kisTrackPoint{0, 2};
    back.m_direction = 4;
    TEST_FALSE(kisTrackNetworkCanAdd(network, back));

    // Meeting its start heading east, not joining.
    kisTrackPiece east;
    east.m_origin = kisTrackPoint{-2, 0};
    east.m_direction = 6;
    TEST_FALSE(kisTrackNetworkCanAdd(network, east));

    // Crossing a diagonal.
    kisTrackNetwork diagonals;
    kisTrackPiece northEast;
    northEast.m_direction = 7;
    kisTrackNetworkAdd(diagonals, northEast);
    kisTrackPiece northWest;
    northWest.m_origin = kisTrackPoint{2, 0};
    northWest.m_direction = 1;
    TEST_FALSE(kisTrackNetworkCanAdd(diagonals, northWest));

    // Joining it, straight on or with an arc either way.
    kisTrackPiece next;
    next.m_origin = kisTrackPoint{0, 2};
    TEST_TRUE(kisTrackNetworkCanAdd(network, next));
    next.m_type = kisTrackPieceType::ArcLeft;
    TEST_TRUE(kisTrackNetworkCanAdd(network, next));
    next.m_type = kisTrackPieceType::ArcRight;
    TEST_TRUE(kisTrackNetworkCanAdd(network, next));
}

//--------------------------------------------------------------------------
// The piece laid where the pointer is: on from the open end whose new piece's middle is nearest, or a
// free piece away from track, or nothing near an open end.
//--------------------------------------------------------------------------
TEST(TrackNetwork, PieceAtFollowsPointer)
{
    kisTrackNetwork network;
    kisTrackPiece north;
    kisTrackNetworkAdd(network, north);

    kisTrackPiece piece;
    TEST_TRUE(kisTrackNetworkPieceAt(network, kisVec2(0.0f, 30.0f), 0, piece));
    TEST_TRUE(piece.m_type == kisTrackPieceType::Straight);
    TEST_TRUE(piece.m_origin == (kisTrackPoint{0, 2}));

    kisTrackPiece arc;
    arc.m_type = kisTrackPieceType::ArcLeft;
    arc.m_origin = kisTrackPoint{0, 2};
    TEST_TRUE(kisTrackNetworkPieceAt(network, kisTrackPieceMiddle(arc), 0, piece));
    TEST_TRUE(piece.m_type == kisTrackPieceType::ArcLeft);

    // A gap in a loop: the straight closing it, even pointing nearer an arc's middle.
    kisTrackNetwork loop;
    TEST_TRUE(addTurns(loop, "AAALLALAL AAALLALAL"));
    kisTrackNetworkRemove(loop, 1);
    TEST_TRUE(kisTrackNetworkPieceAt(loop, kisVec2(-1.5f, 32.0f), 0, piece));
    TEST_TRUE(piece.m_type == kisTrackPieceType::Straight);
    TEST_TRUE(kisTrackNetworkCanAdd(loop, piece));

    // Behind the start: the piece going south from it.
    TEST_TRUE(kisTrackNetworkPieceAt(network, kisVec2(0.0f, -10.0f), 0, piece));
    TEST_EQUAL((uint32_t)piece.m_direction, 4u);

    // Near the track but not near a piece's middle: a near miss.
    TEST_FALSE(kisTrackNetworkPieceAt(network, kisVec2(25.0f, 30.0f), 0, piece));

    // Far away: a free piece across the cell.
    TEST_TRUE(kisTrackNetworkPieceAt(network, kisVec2(205.0f, 195.0f), 3, piece));
    TEST_TRUE(piece.m_origin == kisTrackCellStart(kisGridCell{10, 10}, 3));
    TEST_EQUAL((uint32_t)piece.m_direction, 3u);
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
TEST(TrackNetwork, PieceNearAndRemove)
{
    kisTrackNetwork network;
    TEST_TRUE(addTurns(network, "AL"));
    TEST_EQUAL(kisTrackNetworkPieceNear(network, kisVec2(1.0f, 10.0f), 4.0f), 0u);
    TEST_EQUAL(kisTrackNetworkPieceNear(network, kisTrackPieceMiddle(network.m_slots[1].m_piece), 4.0f), 1u);
    TEST_EQUAL(kisTrackNetworkPieceNear(network, kisVec2(30.0f, 10.0f), 4.0f), k_kisTrackInvalidPiece);

    kisTrackNetworkRemove(network, 0);
    TEST_FALSE(kisTrackNetworkIsActive(network, 0));
    kisTrackEnd ends[4];
    TEST_EQUAL(kisTrackNetworkOpenEnds(network, ends, 4), 2u);
    TEST_EQUAL(kisTrackNetworkAdd(network, kisTrackPiece()), 0u);      // The free slot again.
}

//--------------------------------------------------------------------------
// The ray through the middle of the view hits the ground at the camera's target.
//--------------------------------------------------------------------------
TEST(TrackNetwork, CameraRayHitsTarget)
{
    kisCamera camera;
    camera.m_position = kisVec3(10.0f, -160.0f, 150.0f);
    camera.m_target = kisVec3(-80.0f, 25.0f, 0.0f);
    kisVec3 origin, direction, hit;
    kisCameraRay(camera, 1.6f, kisVec2(0.5f, 0.5f), origin, direction);
    TEST_TRUE(kisRayHitHorizontalPlane(origin, direction, 0.0f, hit));
    TEST_APPROX_EQUAL(hit.x, -80.0f, 1e-2f);
    TEST_APPROX_EQUAL(hit.y, 25.0f, 1e-2f);

    // Lower in the view is nearer the camera.
    kisVec3 lowerHit;
    kisCameraRay(camera, 1.6f, kisVec2(0.5f, 0.9f), origin, direction);
    TEST_TRUE(kisRayHitHorizontalPlane(origin, direction, 0.0f, lowerHit));
    TEST_TRUE(glm::distance(lowerHit, camera.m_position) < glm::distance(hit, camera.m_position));
}
