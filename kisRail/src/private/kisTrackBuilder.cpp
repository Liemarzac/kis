#include <kisRail/kisTrackBuilder.h>

#include <kisCore/kisCore.h>

const float k_kisTrackBuilderPreviewZ = 0.6f;          // How high the preview floats over the ground.
const float k_kisTrackBuilderLiftZ = 1.2f;             // How high a piece about to be removed lifts.
const float k_kisTrackBuilderRemoveDistance = 4.0f;    // From a piece's footprint, in metres.

//--------------------------------------------------------------------------
// Puts the lifted piece back down.
//--------------------------------------------------------------------------
static void kisTrackBuilderLift(kisWorld& world, kisTrackBuilder& builder, kisTrackLayout& layout, uint32_t index)
{
    if(builder.m_lifted == index)
    {
        return;
    }
    if(kisTrackNetworkIsActive(layout.m_network, builder.m_lifted))
    {
        kisWorldGetTransform(world, layout.m_entities[builder.m_lifted]) = kisTrackPieceTransform(layout.m_network.m_slots[builder.m_lifted].m_piece);
    }
    builder.m_lifted = index;
    if(kisTrackNetworkIsActive(layout.m_network, index))
    {
        kisWorldGetTransform(world, layout.m_entities[index]) = kisTrackPieceTransform(layout.m_network.m_slots[index].m_piece, k_kisTrackBuilderLiftZ);
    }
}

//--------------------------------------------------------------------------
// Shows the piece floating where it would go, or nothing.
//--------------------------------------------------------------------------
static void kisTrackBuilderShowPreview(kisWorld& world, kisTrackBuilder& builder, const kisTrackPiece* piece)
{
    const bool bShown = builder.m_preview.m_index != k_kisInvalidEntity.m_index;
    if(bShown && (piece == nullptr || piece->m_type != builder.m_previewType))
    {
        kisWorldRemoveEntity(world, builder.m_preview);
        builder.m_preview = k_kisInvalidEntity;
    }
    if(piece == nullptr)
    {
        return;
    }

    const kisTransform transform = kisTrackPieceTransform(*piece, k_kisTrackBuilderPreviewZ);
    if(builder.m_preview.m_index == k_kisInvalidEntity.m_index)
    {
        builder.m_preview = kisWorldAddModel(world, kisTrackPieceModel(piece->m_type), transform);
        builder.m_previewType = piece->m_type;
    }
    else
    {
        kisWorldGetTransform(world, builder.m_preview) = transform;
    }
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisTrackBuilderDestroy(kisWorld& world, kisTrackBuilder& builder, kisTrackLayout& layout)
{
    kisTrackBuilderShowPreview(world, builder, nullptr);
    kisTrackBuilderLift(world, builder, layout, UINT32_MAX);
}

//--------------------------------------------------------------------------
// The piece the mode lays where the pointer is.
//--------------------------------------------------------------------------
static bool kisTrackBuilderPieceAt(const kisTrackLayout& layout, kisTrackBuilderMode mode, const kisTrackBuilderChoice& choice, kisVec2 point, uint8_t freeDirection, kisTrackPiece& piece_out)
{
    switch(mode)
    {
        case kisTrackBuilderMode::Switch:
            return kisTrackNetworkSwitchAt(layout.m_network, point, choice.m_switch, freeDirection, piece_out);
        case kisTrackBuilderMode::Station:
            return kisTrackNetworkStationAt(layout.m_network, point, choice.m_nStationTracks, freeDirection, piece_out);
        default:
            return kisTrackNetworkPieceAt(layout.m_network, point, freeDirection, piece_out);
    }
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisTrackBuilderUpdate(kisWorld& world, kisTrackBuilder& builder, kisTrackLayout& layout, kisTrackBuilderMode mode, const kisTrackBuilderChoice& choice)
{
    const kisInput& input = kisWorldGetInput(world);
    kisVec3 origin, direction, hit;
    kisWorldViewRay(world, input.m_pointer, origin, direction);
    if(mode == kisTrackBuilderMode::Off || !kisInputPointerForGame(input) || !kisRayHitHorizontalPlane(origin, direction, 0.0f, hit))
    {
        kisTrackBuilderDestroy(world, builder, layout);
        return;
    }
    if(kisInputKeyPressed(input, 'r'))
    {
        builder.m_freeDirection = kisTrackTurnDirection(builder.m_freeDirection, 1);
    }

    const kisVec2 point(hit);
    const bool bRemove = mode == kisTrackBuilderMode::Remove;
    const uint32_t under = kisTrackNetworkPieceNear(layout.m_network, point, k_kisTrackBuilderRemoveDistance);
    if(under != k_kisTrackInvalidPiece && (kisInputButtonPressed(input, kisPointerButton::Secondary) || (bRemove && kisInputButtonPressed(input, kisPointerButton::Primary))))
    {
        kisTrackBuilderLift(world, builder, layout, UINT32_MAX);
        kisTrackLayoutRemove(world, layout, under);
    }

    if(bRemove)
    {
        kisTrackBuilderLift(world, builder, layout, kisTrackNetworkPieceNear(layout.m_network, point, k_kisTrackBuilderRemoveDistance));
        kisTrackBuilderShowPreview(world, builder, nullptr);
        return;
    }
    kisTrackBuilderLift(world, builder, layout, UINT32_MAX);

    // What a click would lay there; once it is laid, what the next click would.
    kisTrackPiece piece;
    bool bCanLay = kisTrackBuilderPieceAt(layout, mode, choice, point, builder.m_freeDirection, piece);
    if(bCanLay && kisInputButtonPressed(input, kisPointerButton::Primary))
    {
        kisTrackLayoutAdd(world, layout, piece);
        bCanLay = kisTrackBuilderPieceAt(layout, mode, choice, point, builder.m_freeDirection, piece);
    }
    kisTrackBuilderShowPreview(world, builder, bCanLay ? &piece : nullptr);
}
