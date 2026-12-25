#pragma once

#include <kisEngine/kisWorld.h>
#include <kisRail/kisTrackNetwork.h>

//--------------------------------------------------------------------------
// Track in the world: the network, and for each of its pieces an entity drawing its model,
// which every piece alike shares; for a switch, a two-headed arrow on the route it is set to, open both ways.
//--------------------------------------------------------------------------
struct kisTrackLayout
{
    kisTrackNetwork m_network;
    kisEntityHandle m_entities[k_kisTrackNetworkMaxPieces];     // Per network slot.
    kisEntityHandle m_arrows[k_kisTrackNetworkMaxPieces][2];    // Per network slot, for switches: the arrow's two heads.
    uint32_t m_highlightedSwitch = k_kisTrackInvalidPiece;      // Its arrow is raised and enlarged.
};

//--------------------------------------------------------------------------
// The model drawing a piece: track/track_straight.kmesh, or track/track_straight_diagonal.kmesh, ... It is
// the same pointer for every piece drawn with the same model.
//--------------------------------------------------------------------------
const char* kisTrackPieceModel(const kisTrackPiece& piece);

//--------------------------------------------------------------------------
// Where a piece is drawn: at its origin, turned to its direction, z above the ground.
//--------------------------------------------------------------------------
inline kisTransform kisTrackPieceTransform(const kisTrackPiece& piece, float z = 0.0f)
{
    kisTransform transform;
    transform.m_position = kisVec3(kisTrackPointWorld(piece.m_origin), z);
    transform.m_rotation = kisQuatFromYaw(kisTrackDirectionAngle(piece.m_direction));
    return transform;
}

//--------------------------------------------------------------------------
// Adds the piece to the network and the world, if kisTrackNetworkCanAdd allows it. Returns its index in
// the network, or k_kisTrackInvalidPiece, logging why if it is not a clash.
//--------------------------------------------------------------------------
uint32_t kisTrackLayoutAdd(kisWorld& world, kisTrackLayout& layout, const kisTrackPiece& piece);

//--------------------------------------------------------------------------
// Puts the junction's switch in the place, and the slot, of its piece, if it fits. Returns whether it did;
// trains and signals on it must then follow (kisTrackPositionAfterJunction).
//--------------------------------------------------------------------------
bool kisTrackLayoutPlaceJunction(kisWorld& world, kisTrackLayout& layout, const kisTrackJunction& junction);

//--------------------------------------------------------------------------
// Sets a switch straight or diverging, and moves its arrow.
//--------------------------------------------------------------------------
void kisTrackLayoutSetDiverging(kisWorld& world, kisTrackLayout& layout, uint32_t index, bool bDiverging);

//--------------------------------------------------------------------------
// Raises and enlarges the arrow of a switch, to show that a click would set it the other way, and puts
// the one highlighted before back. k_kisTrackInvalidPiece highlights none.
//--------------------------------------------------------------------------
void kisTrackLayoutHighlightSwitch(kisWorld& world, kisTrackLayout& layout, uint32_t index);

//--------------------------------------------------------------------------
// Removes the piece from the network and the world.
//--------------------------------------------------------------------------
void kisTrackLayoutRemove(kisWorld& world, kisTrackLayout& layout, uint32_t index);

//--------------------------------------------------------------------------
// Removes every piece.
//--------------------------------------------------------------------------
void kisTrackLayoutClear(kisWorld& world, kisTrackLayout& layout);
