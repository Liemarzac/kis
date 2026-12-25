#include <kisRail/kisTrackLayout.h>

#include <kisCore/kisCore.h>

//--------------------------------------------------------------------------
// The models of each kisTrackPieceType, laid along the grid and diagonally, built from
// data/track/track.blend and data/station/station.blend.
//--------------------------------------------------------------------------
static const char* const s_kisTrackPieceModels[(uint32_t)kisTrackPieceType::Count][2] = {
    {"track/track_straight.kmesh", "track/track_straight_diagonal.kmesh"},
    {"track/track_arc_left.kmesh", "track/track_arc_left_diagonal.kmesh"},
    {"track/track_arc_right.kmesh", "track/track_arc_right_diagonal.kmesh"},
    {"track/track_switch_left.kmesh", "track/track_switch_left_diagonal.kmesh"},
    {"track/track_switch_right.kmesh", "track/track_switch_right_diagonal.kmesh"},
    {"station/station_1.kmesh", "station/station_1_diagonal.kmesh"},
    {"station/station_2.kmesh", "station/station_2_diagonal.kmesh"},
    {"station/station_3.kmesh", "station/station_3_diagonal.kmesh"},
    {"station/station_4.kmesh", "station/station_4_diagonal.kmesh"},
};

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
const char* kisTrackPieceModel(const kisTrackPiece& piece)
{
    return s_kisTrackPieceModels[(uint32_t)piece.m_type][kisTrackPieceIsDiagonal(piece) ? 1 : 0];
}

const float k_kisTrackLayoutArrowS = 0.65f;         // How far along a switch's route the middle of its arrow lies, of its length.
const float k_kisTrackLayoutArrowHalf = 2.0f;       // From the arrow model's centre to its tail (make_track.py).
const float k_kisTrackLayoutHighlightZ = 1.5f;      // How high a highlighted switch's arrow rises.
const float k_kisTrackLayoutHighlightScale = 1.5f;

//--------------------------------------------------------------------------
// Puts a switch's arrow on the route it is set to: two arrows tail to tail, one pointing away from its
// origin and one to it, as trains go both ways. It is raised and larger when highlighted.
//--------------------------------------------------------------------------
static void kisTrackLayoutPlaceArrow(kisWorld& world, kisTrackLayout& layout, uint32_t index)
{
    const kisTrackNetwork::Slot& slot = layout.m_network.m_slots[index];
    const kisTrackPiece& piece = slot.m_piece;
    const uint32_t line = slot.m_bDiverging ? 1 : 0;
    const bool bHighlighted = layout.m_highlightedSwitch == index;
    const float scale = bHighlighted ? k_kisTrackLayoutHighlightScale : 1.0f;
    for(uint32_t i = 0; i < 2; ++i)
    {
        if(layout.m_arrows[index][i].m_index == k_kisInvalidEntity.m_index)
        {
            continue;
        }
        const float way = i == 0 ? 1.0f : -1.0f;
        const float s = k_kisTrackLayoutArrowS * kisTrackPieceLineLength(piece, line) + way * k_kisTrackLayoutArrowHalf * scale;
        const kisVec2 point = kisTrackPieceLocalToWorld(piece, kisTrackPieceLinePoint(piece, line, s));
        const kisVec2 heading = kisTrackPieceLocalToWorld(piece, kisTrackPieceLinePoint(piece, line, s + way * 0.1f)) - point;
        kisTransform& transform = kisWorldGetTransform(world, layout.m_arrows[index][i]);
        transform.m_position = kisVec3(point, bHighlighted ? k_kisTrackLayoutHighlightZ : 0.0f);
        transform.m_scale = kisVec3(scale);
        transform.m_rotation = kisQuatFromYaw(atan2f(-heading.x, heading.y));
    }
}

//--------------------------------------------------------------------------
// Gives a piece just added its arrow, if it is a switch.
//--------------------------------------------------------------------------
static void kisTrackLayoutCreateArrow(kisWorld& world, kisTrackLayout& layout, uint32_t index)
{
    const bool bSwitch = kisTrackPieceIsSwitch(layout.m_network.m_slots[index].m_piece.m_type);
    for(kisEntityHandle& arrow : layout.m_arrows[index])
    {
        arrow = bSwitch ? kisWorldAddModel(world, "track/switch_arrow.kmesh", kisTransform()) : k_kisInvalidEntity;
    }
    kisTrackLayoutPlaceArrow(world, layout, index);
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

    const kisEntityHandle entity = kisWorldAddModel(world, kisTrackPieceModel(piece), kisTrackPieceTransform(piece));
    if(entity.m_index == k_kisInvalidEntity.m_index)
    {
        kisTrackNetworkRemove(layout.m_network, index);
        return k_kisTrackInvalidPiece;
    }
    layout.m_entities[index] = entity;
    kisTrackLayoutCreateArrow(world, layout, index);
    return index;
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
bool kisTrackLayoutPlaceJunction(kisWorld& world, kisTrackLayout& layout, const kisTrackJunction& junction)
{
    const uint32_t index = junction.m_slot;
    if(!kisTrackNetworkIsActive(layout.m_network, index) || !kisTrackNetworkCanAdd(layout.m_network, junction.m_switch, index))
    {
        return false;
    }
    const kisEntityHandle entity = kisWorldAddModel(world, kisTrackPieceModel(junction.m_switch), kisTrackPieceTransform(junction.m_switch));
    if(entity.m_index == k_kisInvalidEntity.m_index)
    {
        return false;
    }
    kisWorldRemoveEntity(world, layout.m_entities[index]);
    layout.m_entities[index] = entity;
    kisTrackNetworkPlaceJunction(layout.m_network, junction);
    kisTrackLayoutCreateArrow(world, layout, index);
    return true;
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisTrackLayoutRemove(kisWorld& world, kisTrackLayout& layout, uint32_t index)
{
    if(layout.m_highlightedSwitch == index)
    {
        layout.m_highlightedSwitch = k_kisTrackInvalidPiece;
    }
    kisTrackNetworkRemove(layout.m_network, index);
    kisWorldRemoveEntity(world, layout.m_entities[index]);
    layout.m_entities[index] = k_kisInvalidEntity;
    for(kisEntityHandle& arrow : layout.m_arrows[index])
    {
        if(arrow.m_index != k_kisInvalidEntity.m_index)
        {
            kisWorldRemoveEntity(world, arrow);
            arrow = k_kisInvalidEntity;
        }
    }
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisTrackLayoutSetDiverging(kisWorld& world, kisTrackLayout& layout, uint32_t index, bool bDiverging)
{
    KIS_ASSERT(kisTrackNetworkIsActive(layout.m_network, index) && kisTrackPieceIsSwitch(layout.m_network.m_slots[index].m_piece.m_type));
    layout.m_network.m_slots[index].m_bDiverging = bDiverging;
    kisTrackLayoutPlaceArrow(world, layout, index);
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisTrackLayoutHighlightSwitch(kisWorld& world, kisTrackLayout& layout, uint32_t index)
{
    const uint32_t previous = layout.m_highlightedSwitch;
    if(previous == index)
    {
        return;
    }
    layout.m_highlightedSwitch = index;
    const uint32_t changed[2] = {previous, index};
    for(const uint32_t i : changed)
    {
        if(i != k_kisTrackInvalidPiece)
        {
            kisTrackLayoutPlaceArrow(world, layout, i);
        }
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
