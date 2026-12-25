#include <kisRail/kisSignalBox.h>

const float k_kisSignalBoxOffset = 7.5f;            // From the track's centre line, on the driver's left.
const float k_kisSignalBoxScale = 2.5f;             // To stand beside the chunky track.
const float k_kisSignalBoxTrackDistance = 14.0f;    // From the pointer to the track, to place a signal.
const float k_kisSignalBoxPickDistance = 5.0f;      // From the pointer to a signal's foot.
const float k_kisSignalBoxMinSpacing = 6.0f;        // Between two signals' points of track.
const float k_kisSignalBoxPreviewZ = 1.0f;          // How high a signal about to be placed floats.

//--------------------------------------------------------------------------
// Where a signal at the position stands: beside the track on the left of the trains it governs, its
// lamps (the model's +Y) towards them.
//--------------------------------------------------------------------------
static kisTransform kisSignalBoxTransform(const kisTrackNetwork& network, const kisTrackPosition& position, float z = 0.0f)
{
    kisVec2 heading;
    const kisVec2 point = kisTrackPositionWorld(network, position, &heading);
    const kisVec2 left(-heading.y, heading.x);
    kisTransform transform;
    transform.m_position = kisVec3(point + left * k_kisSignalBoxOffset, z);
    transform.m_rotation = kisQuatFromYaw(atan2f(heading.x, -heading.y));
    transform.m_scale = kisVec3(k_kisSignalBoxScale);
    return transform;
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
bool kisSignalBoxAdd(kisWorld& world, kisSignalBox& box, const kisTrackNetwork& network, const kisTrackPosition& position)
{
    for(uint32_t i = 0; i < k_kisSignalMax; ++i)
    {
        if(kisSignalIsPlaced(box.m_positions[i]))
        {
            continue;
        }
        if(!kisSignalCreate(world, kisSignalBoxTransform(network, position), box.m_signals[i]))
        {
            return false;
        }
        box.m_positions[i] = position;
        return true;
    }
    return false;
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
static void kisSignalBoxRemove(kisWorld& world, kisSignalBox& box, uint32_t index)
{
    kisSignalDestroy(world, box.m_signals[index]);
    box.m_positions[index] = kisTrackPosition();
}

//--------------------------------------------------------------------------
// The signal whose foot is nearest the point, within k_kisSignalBoxPickDistance, or k_kisSignalNone.
//--------------------------------------------------------------------------
static uint32_t kisSignalBoxSignalAt(const kisSignalBox& box, const kisTrackNetwork& network, kisVec2 point)
{
    uint32_t nearest = k_kisSignalNone;
    float best = k_kisSignalBoxPickDistance;
    for(uint32_t i = 0; i < k_kisSignalMax; ++i)
    {
        if(!kisSignalIsPlaced(box.m_positions[i]))
        {
            continue;
        }
        const float distance = glm::length(kisVec2(kisSignalBoxTransform(network, box.m_positions[i]).m_position) - point);
        if(distance < best)
        {
            best = distance;
            nearest = i;
        }
    }
    return nearest;
}

//--------------------------------------------------------------------------
// The position the Signal tool would place a signal at, for the pointer at point: the nearest point of
// track, its lamps towards the viewer (the camera's point of the ground) or, if the preview is turned
// round, away from it, clear of other signals.
//--------------------------------------------------------------------------
static bool kisSignalBoxPositionAt(const kisSignalBox& box, const kisTrackNetwork& network, kisVec2 point, kisVec2 viewer, kisTrackPosition& position_out)
{
    kisTrackPosition position;
    if(!kisTrackNetworkPositionNear(network, point, k_kisSignalBoxTrackDistance, position))
    {
        return false;
    }
    const kisVec2 trackPoint = kisTrackPositionWorld(network, position);
    position = kisSignalPositionFacing(network, position, viewer);
    if(box.m_bPreviewReversed)
    {
        position = kisTrackPositionReversed(position);
    }
    for(uint32_t i = 0; i < k_kisSignalMax; ++i)
    {
        if(kisSignalIsPlaced(box.m_positions[i]) && glm::length(kisTrackPositionWorld(network, box.m_positions[i]) - trackPoint) < k_kisSignalBoxMinSpacing)
        {
            return false;
        }
    }
    position_out = position;
    return true;
}

//--------------------------------------------------------------------------
// Shows a signal floating where it would be placed, or nothing.
//--------------------------------------------------------------------------
static void kisSignalBoxShowPreview(kisWorld& world, kisSignalBox& box, const kisTrackNetwork& network, const kisTrackPosition* position)
{
    if(position == nullptr)
    {
        if(box.m_preview.m_index != k_kisInvalidEntity.m_index)
        {
            kisWorldRemoveEntity(world, box.m_preview);
            box.m_preview = k_kisInvalidEntity;
        }
        return;
    }
    const kisTransform transform = kisSignalBoxTransform(network, *position, k_kisSignalBoxPreviewZ);
    if(box.m_preview.m_index == k_kisInvalidEntity.m_index)
    {
        box.m_preview = kisWorldAddModel(world, "signal/signal.kmesh", transform);
    }
    else
    {
        kisWorldGetTransform(world, box.m_preview) = transform;
    }
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisSignalBoxUpdate(kisWorld& world, kisSignalBox& box, const kisTrackLayout& layout, kisSignalBoxMode mode, const kisTrain* trains, uint32_t nTrains)
{
    const kisTrackNetwork& network = layout.m_network;

    // Signals whose track went.
    for(uint32_t i = 0; i < k_kisSignalMax; ++i)
    {
        if(kisSignalIsPlaced(box.m_positions[i]) && !kisTrackNetworkIsActive(network, box.m_positions[i].m_slot))
        {
            kisSignalBoxRemove(world, box, i);
        }
    }

    // The pointer.
    kisInput& input = kisWorldGetInput(world);
    if(mode != kisSignalBoxMode::Signal)
    {
        box.m_bPreviewReversed = false;
    }
    else if(kisInputKeyPressed(input, 'r'))
    {
        box.m_bPreviewReversed = !box.m_bPreviewReversed;
    }
    kisVec3 origin, direction, hit;
    kisWorldViewRay(world, input.m_pointer, origin, direction);
    kisTrackPosition preview;
    bool bShowPreview = false;
    if(kisInputPointerForGame(input) && kisRayHitHorizontalPlane(origin, direction, 0.0f, hit))
    {
        const kisVec2 point(hit);
        const kisVec2 viewer(kisWorldGetCamera(world).m_position);
        const bool bPrimary = kisInputButtonPressed(input, kisPointerButton::Primary);
        const bool bRemove = kisInputButtonPressed(input, kisPointerButton::Secondary) || (mode == kisSignalBoxMode::Remove && bPrimary);
        const uint32_t under = kisSignalBoxSignalAt(box, network, point);
        if(under != k_kisSignalNone)
        {
            if(bRemove)
            {
                kisSignalBoxRemove(world, box, under);
                input.m_bPointerCaptured = true;
            }
        }
        else if(mode == kisSignalBoxMode::Signal && kisSignalBoxPositionAt(box, network, point, viewer, preview))
        {
            if(bPrimary)
            {
                kisSignalBoxAdd(world, box, network, preview);
                box.m_bPreviewReversed = false;
            }
            else
            {
                bShowPreview = true;
            }
        }
    }
    kisSignalBoxShowPreview(world, box, network, bShowPreview ? &preview : nullptr);

    // What the signals show.
    kisSignalAspect aspects[k_kisSignalMax];
    kisSignallingAspects(network, box.m_positions, k_kisSignalMax, trains, nTrains, aspects);
    for(uint32_t i = 0; i < k_kisSignalMax; ++i)
    {
        if(kisSignalIsPlaced(box.m_positions[i]) && aspects[i] != box.m_signals[i].m_aspect)
        {
            kisSignalSetAspect(world, box.m_signals[i], aspects[i]);
        }
    }
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisSignalBoxFollowJunction(kisSignalBox& box, const kisTrackJunction& junction)
{
    for(kisTrackPosition& position : box.m_positions)
    {
        position = kisTrackPositionAfterJunction(position, junction);
    }
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisSignalBoxDestroy(kisWorld& world, kisSignalBox& box)
{
    for(uint32_t i = 0; i < k_kisSignalMax; ++i)
    {
        if(kisSignalIsPlaced(box.m_positions[i]))
        {
            kisSignalBoxRemove(world, box, i);
        }
    }
    kisSignalBoxShowPreview(world, box, kisTrackNetwork(), nullptr);
}
