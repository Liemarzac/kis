#include <kisRail/kisTrackBuilder.h>

#include <kisCore/kisCore.h>

const float k_kisTrackBuilderPreviewZ = 0.6f;          // How high the preview floats over the ground.
const float k_kisTrackBuilderLiftZ = 1.2f;             // How high a piece about to be removed lifts.
const float k_kisTrackBuilderRemoveDistance = 4.0f;    // From a piece's footprint, in metres.
const float k_kisTrackBuilderDrawDistance = 4.0f;      // How far the mouse moves, in metres, before a click becomes a drag.
const float k_kisTrackBuilderRouteStep = 0.5f;         // How far the pointer moves, in metres, before the route follows.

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
    if(bShown && (piece == nullptr || kisTrackPieceModel(*piece) != builder.m_previewModel))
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
        builder.m_preview = kisWorldAddModel(world, kisTrackPieceModel(*piece), transform);
        builder.m_previewModel = kisTrackPieceModel(*piece);
    }
    else
    {
        kisWorldGetTransform(world, builder.m_preview) = transform;
    }
}

//--------------------------------------------------------------------------
// Shows the route's pieces floating, the first n of them.
//--------------------------------------------------------------------------
static void kisTrackBuilderShowRoute(kisWorld& world, kisTrackBuilder& builder, uint32_t n)
{
    // The pieces from the first with another model on are replaced: most often only the last few change.
    uint32_t nSame = 0;
    while(nSame < n && nSame < builder.m_nRouteEntities && builder.m_routeModels[nSame] == kisTrackPieceModel(builder.m_route.m_pieces[nSame]))
    {
        ++nSame;
    }
    while(builder.m_nRouteEntities > nSame)
    {
        kisWorldRemoveEntity(world, builder.m_routeEntities[--builder.m_nRouteEntities]);
    }
    for(uint32_t i = 0; i < n; ++i)
    {
        const kisTrackPiece& piece = builder.m_route.m_pieces[i];
        const kisTransform transform = kisTrackPieceTransform(piece, k_kisTrackBuilderPreviewZ);
        if(i < nSame)
        {
            kisWorldGetTransform(world, builder.m_routeEntities[i]) = transform;
            continue;
        }
        const kisEntityHandle entity = kisWorldAddModel(world, kisTrackPieceModel(piece), transform);
        if(entity.m_index == k_kisInvalidEntity.m_index)
        {
            return;
        }
        builder.m_routeEntities[i] = entity;
        builder.m_routeModels[i] = kisTrackPieceModel(piece);
        builder.m_nRouteEntities = i + 1;
    }
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisTrackBuilderDestroy(kisWorld& world, kisTrackBuilder& builder, kisTrackLayout& layout)
{
    kisTrackBuilderShowPreview(world, builder, nullptr);
    kisTrackBuilderShowRoute(world, builder, 0);
    builder.m_bRouting = false;
    kisTrackBuilderLift(world, builder, layout, UINT32_MAX);
}

//--------------------------------------------------------------------------
// Where a point of the view is on the ground.
//--------------------------------------------------------------------------
static bool kisTrackBuilderGroundAt(const kisWorld& world, kisVec2 viewPoint, kisVec2& point_out)
{
    kisVec3 origin, direction, hit;
    kisWorldViewRay(world, viewPoint, origin, direction);
    if(!kisRayHitHorizontalPlane(origin, direction, 0.0f, hit))
    {
        return false;
    }
    point_out = kisVec2(hit);
    return true;
}

//--------------------------------------------------------------------------
// Starts drawing track if a drag, or the mouse's primary button going down, begins where it can.
//--------------------------------------------------------------------------
static void kisTrackBuilderBeginRoute(const kisWorld& world, kisTrackBuilder& builder, const kisTrackLayout& layout, const kisInput& input, bool bDragFromInterface)
{
    const bool bDragBegins = input.m_bDragging && !builder.m_bDragSeen && !bDragFromInterface;
    // A tap's button goes down and up at once; it lays a piece.
    const bool bMouseDown = kisInputButtonPressed(input, kisPointerButton::Primary) && input.m_bButtonDown[(uint32_t)kisPointerButton::Primary] && kisInputPointerForGame(input);
    kisVec2 start;
    if((!bDragBegins && !bMouseDown) || !kisTrackBuilderGroundAt(world, bDragBegins ? input.m_dragStart : input.m_pointer, start))
    {
        return;
    }
    builder.m_bRouting = kisTrackRouteBegin(layout.m_network, start, builder.m_route);
    builder.m_bRouteMoved = bDragBegins;
    builder.m_routeStart = start;
    builder.m_routePoint = start;
}

//--------------------------------------------------------------------------
// Takes the route to the pointer, and lays it when the finger or the button lifts.
//--------------------------------------------------------------------------
static void kisTrackBuilderUpdateRoute(kisWorld& world, kisTrackBuilder& builder, kisTrackLayout& layout, const kisInput& input)
{
    kisVec2 point;
    const bool bOnGround = kisInputPointerForGame(input) && kisTrackBuilderGroundAt(world, input.m_pointer, point);
    if(bOnGround && (builder.m_bRouteMoved || glm::length(point - builder.m_routeStart) > k_kisTrackBuilderDrawDistance))
    {
        builder.m_bRouteMoved = true;
        if(glm::length(point - builder.m_routePoint) > k_kisTrackBuilderRouteStep)
        {
            builder.m_routePoint = point;
            kisTrackRouteUpdate(layout.m_network, builder.m_routeSearch, builder.m_route, point);
        }
    }

    const bool bCancelled = input.m_bDragCancelled || kisInputButtonPressed(input, kisPointerButton::Secondary);
    const bool bHeld = (input.m_bDragging && !input.m_bDragEnded) || input.m_bButtonDown[(uint32_t)kisPointerButton::Primary];
    if(!bCancelled && bHeld)
    {
        kisTrackBuilderShowRoute(world, builder, bOnGround ? builder.m_route.m_nPieces : 0);
        const kisTrackJunction& junction = builder.m_route.m_junction;
        kisTrackBuilderShowPreview(world, builder, bOnGround && junction.m_slot != k_kisTrackInvalidPiece ? &junction.m_switch : nullptr);
        return;
    }

    kisTrackBuilderShowRoute(world, builder, 0);
    kisTrackBuilderShowPreview(world, builder, nullptr);
    builder.m_bRouting = false;
    if(bCancelled || !bOnGround)
    {
        return;
    }
    if(!builder.m_bRouteMoved)
    {
        // A click after all.
        kisTrackPiece piece;
        if(kisTrackNetworkPieceAt(layout.m_network, point, builder.m_freeDirection, piece))
        {
            kisTrackLayoutAdd(world, layout, piece);
        }
        return;
    }
    // The switch first: the piece it replaces may be too near the route's last one.
    if(builder.m_route.m_junction.m_slot != k_kisTrackInvalidPiece && kisTrackLayoutPlaceJunction(world, layout, builder.m_route.m_junction))
    {
        builder.m_placedJunction = builder.m_route.m_junction;
    }
    for(uint32_t i = 0; i < builder.m_route.m_nPieces; ++i)
    {
        if(kisTrackLayoutAdd(world, layout, builder.m_route.m_pieces[i]) == k_kisTrackInvalidPiece)
        {
            break;
        }
    }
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
    builder.m_placedJunction = kisTrackJunction();
    if(mode != kisTrackBuilderMode::Lay)
    {
        kisTrackBuilderShowRoute(world, builder, 0);
        builder.m_bRouting = false;
    }
    else if(!builder.m_bRouting)
    {
        kisTrackBuilderBeginRoute(world, builder, layout, input, choice.m_bDragFromInterface);
    }
    builder.m_bDragSeen = input.m_bDragging && !input.m_bDragEnded;
    if(builder.m_bRouting)
    {
        kisTrackBuilderLift(world, builder, layout, UINT32_MAX);
        kisTrackBuilderUpdateRoute(world, builder, layout, input);
        return;
    }

    kisVec2 point;
    if(mode == kisTrackBuilderMode::Off || !kisInputPointerForGame(input) || !kisTrackBuilderGroundAt(world, input.m_pointer, point))
    {
        kisTrackBuilderDestroy(world, builder, layout);
        return;
    }
    if(kisInputKeyPressed(input, 'r'))
    {
        builder.m_freeDirection = kisTrackTurnDirection(builder.m_freeDirection, 1);
    }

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
