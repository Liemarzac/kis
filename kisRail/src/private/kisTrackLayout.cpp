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
    return index;
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisTrackLayoutRemove(kisWorld& world, kisTrackLayout& layout, uint32_t index)
{
    kisTrackNetworkRemove(layout.m_network, index);
    kisWorldRemoveEntity(world, layout.m_entities[index]);
    layout.m_entities[index] = k_kisInvalidEntity;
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
