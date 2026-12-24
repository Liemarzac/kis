#include <kisRail/kisTrackLayout.h>

#include <kisCore/kisCore.h>

//--------------------------------------------------------------------------
// The model of each kisTrackPieceType, built from data/track/track.blend and data/station/station.blend.
//--------------------------------------------------------------------------
static const char* const s_kisTrackPieceModels[(uint32_t)kisTrackPieceType::Count] = {
    "track/track_straight.kmesh",
    "track/track_arc_left.kmesh",
    "track/track_arc_right.kmesh",
    "track/track_switch_left.kmesh",
    "track/track_switch_right.kmesh",
    "station/station_1.kmesh",
    "station/station_2.kmesh",
    "station/station_3.kmesh",
    "station/station_4.kmesh",
};

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
const char* kisTrackPieceModel(kisTrackPieceType type)
{
    return s_kisTrackPieceModels[(uint32_t)type];
}

const float k_kisTrackLayoutArrowS = 13.5f;     // How far along a switch's route its arrow lies, where its two routes are well apart.

//--------------------------------------------------------------------------
// Where a switch's arrow lies: on the route it is set to, pointing away from its origin.
//--------------------------------------------------------------------------
static kisTransform kisTrackLayoutArrowTransform(const kisTrackNetwork::Slot& slot)
{
    const kisTrackPiece& piece = slot.m_piece;
    const uint32_t line = slot.m_bDiverging ? 1 : 0;
    const kisVec2 point = kisTrackPieceLocalToWorld(piece, kisTrackPieceLinePoint(piece.m_type, line, k_kisTrackLayoutArrowS));
    const kisVec2 ahead = kisTrackPieceLocalToWorld(piece, kisTrackPieceLinePoint(piece.m_type, line, k_kisTrackLayoutArrowS + 0.1f));
    const kisVec2 heading = ahead - point;
    kisTransform transform;
    transform.m_position = kisVec3(point, 0.0f);
    transform.m_rotation = kisQuatFromYaw(atan2f(-heading.x, heading.y));
    return transform;
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
uint32_t kisTrackLayoutAdd(kisWorld& world, kisTrackLayout& layout, const kisTrackPiece& piece)
{
    if(!kisTrackNetworkCanAdd(layout.m_network, piece))
    {
        return k_kisTrackInvalidPiece;
    }

    const uint32_t index = kisTrackNetworkAdd(layout.m_network, piece);
    if(index == k_kisTrackInvalidPiece)
    {
        kisLogError("kisTrackLayout: no room for another piece, the layout has %u", k_kisTrackNetworkMaxPieces);
        return k_kisTrackInvalidPiece;
    }

    const kisEntityHandle entity = kisWorldAddModel(world, kisTrackPieceModel(piece.m_type), kisTrackPieceTransform(piece));
    if(entity.m_index == k_kisInvalidEntity.m_index)
    {
        kisTrackNetworkRemove(layout.m_network, index);
        return k_kisTrackInvalidPiece;
    }
    layout.m_entities[index] = entity;
    layout.m_arrows[index] = k_kisInvalidEntity;
    if(kisTrackPieceIsSwitch(piece.m_type))
    {
        layout.m_arrows[index] = kisWorldAddModel(world, "track/switch_arrow.kmesh", kisTrackLayoutArrowTransform(layout.m_network.m_slots[index]));
    }
    return index;
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisTrackLayoutRemove(kisWorld& world, kisTrackLayout& layout, uint32_t index)
{
    kisTrackNetworkRemove(layout.m_network, index);
    kisWorldRemoveEntity(world, layout.m_entities[index]);
    layout.m_entities[index] = k_kisInvalidEntity;
    if(layout.m_arrows[index].m_index != k_kisInvalidEntity.m_index)
    {
        kisWorldRemoveEntity(world, layout.m_arrows[index]);
        layout.m_arrows[index] = k_kisInvalidEntity;
    }
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisTrackLayoutSetDiverging(kisWorld& world, kisTrackLayout& layout, uint32_t index, bool bDiverging)
{
    KIS_ASSERT(kisTrackNetworkIsActive(layout.m_network, index) && kisTrackPieceIsSwitch(layout.m_network.m_slots[index].m_piece.m_type));
    layout.m_network.m_slots[index].m_bDiverging = bDiverging;
    if(layout.m_arrows[index].m_index != k_kisInvalidEntity.m_index)
    {
        kisWorldGetTransform(world, layout.m_arrows[index]) = kisTrackLayoutArrowTransform(layout.m_network.m_slots[index]);
    }
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisTrackLayoutClear(kisWorld& world, kisTrackLayout& layout)
{
    for(uint32_t i = 0; i < layout.m_network.m_slots.num(); ++i)
    {
        if(kisTrackNetworkIsActive(layout.m_network, i))
        {
            kisTrackLayoutRemove(world, layout, i);
        }
    }
}
