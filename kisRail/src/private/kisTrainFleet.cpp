#include <kisRail/kisTrainFleet.h>

#include <kisCore/kisCore.h>

const float k_kisTrainFleetPickDistance = 6.0f;        // From the pointer to a vehicle's centre.
const float k_kisTrainFleetPickHeight = 3.5f;          // Over the rails: the pointer picks a vehicle about halfway up it.
const float k_kisTrainFleetTrackDistance = 6.0f;       // From the pointer to the track, to place a train.
const float k_kisTrainFleetSwitchDistance = 4.0f;      // From the pointer to a switch's footprint.
const float k_kisTrainFleetPreviewZ = 0.8f;            // How high a train about to be placed floats.
const float k_kisTrainFleetHoverZ = 0.8f;              // How high a train a click would start or stop lifts.
const float k_kisTrainFleetMinSpacing = 11.0f;         // Between two trains' vehicles' centres.

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
static const char* kisTrainVehicleModel(const kisTrainVehicle& vehicle)
{
    return vehicle.m_bLocomotive ? "train/locomotive.kmesh" : "train/carriage.kmesh";
}

//--------------------------------------------------------------------------
// Where a vehicle is drawn: on the rails, z above them.
//--------------------------------------------------------------------------
static kisTransform kisTrainVehicleTransform(const kisTrackNetwork& network, const kisTrainVehicle& vehicle, float z = 0.0f)
{
    kisVec2 centre;
    float yaw;
    kisTrainVehiclePlacement(network, vehicle, centre, yaw);
    kisTransform transform;
    transform.m_position = kisVec3(centre, k_kisTrackRailTopZ + z);
    transform.m_rotation = kisQuatFromYaw(yaw);
    return transform;
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
static void kisTrainFleetRemove(kisWorld& world, kisTrainFleet& fleet, uint32_t index)
{
    for(uint32_t i = 0; i < fleet.m_trains[index].m_nVehicles; ++i)
    {
        kisWorldRemoveEntity(world, fleet.m_entities[index][i]);
    }
    fleet.m_bActive[index] = false;
    fleet.m_trains[index].m_nVehicles = 0;
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
bool kisTrainFleetAdd(kisWorld& world, kisTrainFleet& fleet, const kisTrackNetwork& network, const kisTrain& train)
{
    for(uint32_t index = 0; index < k_kisTrainFleetMaxTrains; ++index)
    {
        if(fleet.m_bActive[index])
        {
            continue;
        }
        fleet.m_trains[index] = train;
        fleet.m_bActive[index] = true;
        for(uint32_t i = 0; i < train.m_nVehicles; ++i)
        {
            fleet.m_entities[index][i] = kisWorldAddModel(world, kisTrainVehicleModel(train.m_vehicles[i]), kisTrainVehicleTransform(network, train.m_vehicles[i]));
        }
        return true;
    }
    return false;
}

//--------------------------------------------------------------------------
// The train with a vehicle whose centre is nearest the point, within maxDistance, or UINT32_MAX.
//--------------------------------------------------------------------------
static uint32_t kisTrainFleetTrainNear(const kisTrainFleet& fleet, const kisTrackNetwork& network, kisVec2 point, float maxDistance)
{
    uint32_t nearest = UINT32_MAX;
    float best = maxDistance;
    for(uint32_t index = 0; index < k_kisTrainFleetMaxTrains; ++index)
    {
        if(!fleet.m_bActive[index])
        {
            continue;
        }
        for(uint32_t i = 0; i < fleet.m_trains[index].m_nVehicles; ++i)
        {
            kisVec2 centre;
            float yaw;
            kisTrainVehiclePlacement(network, fleet.m_trains[index].m_vehicles[i], centre, yaw);
            const float distance = glm::length(centre - point);
            if(distance < best)
            {
                best = distance;
                nearest = index;
            }
        }
    }
    return nearest;
}

//--------------------------------------------------------------------------
// Whether the train would stand clear of every train of the fleet.
//--------------------------------------------------------------------------
static bool kisTrainFleetHasRoom(const kisTrainFleet& fleet, const kisTrackNetwork& network, const kisTrain& train)
{
    for(uint32_t i = 0; i < train.m_nVehicles; ++i)
    {
        kisVec2 centre;
        float yaw;
        kisTrainVehiclePlacement(network, train.m_vehicles[i], centre, yaw);
        if(kisTrainFleetTrainNear(fleet, network, centre, k_kisTrainFleetMinSpacing) != UINT32_MAX)
        {
            return false;
        }
    }
    return true;
}

//--------------------------------------------------------------------------
// Whether a train of the fleet is on the piece.
//--------------------------------------------------------------------------
static bool kisTrainFleetIsOnPiece(const kisTrainFleet& fleet, uint32_t slot)
{
    for(uint32_t index = 0; index < k_kisTrainFleetMaxTrains; ++index)
    {
        if(fleet.m_bActive[index] && kisTrainIsOnPiece(fleet.m_trains[index], slot))
        {
            return true;
        }
    }
    return false;
}

//--------------------------------------------------------------------------
// Shows the train floating where it would be placed, or nothing.
//--------------------------------------------------------------------------
static void kisTrainFleetShowPreview(kisWorld& world, kisTrainFleet& fleet, const kisTrackNetwork& network, const kisTrain* train)
{
    if(fleet.m_nPreviewEntities > 0 && (train == nullptr || train->m_nVehicles != fleet.m_nPreviewEntities))
    {
        for(uint32_t i = 0; i < fleet.m_nPreviewEntities; ++i)
        {
            kisWorldRemoveEntity(world, fleet.m_previewEntities[i]);
        }
        fleet.m_nPreviewEntities = 0;
    }
    if(train == nullptr)
    {
        return;
    }
    for(uint32_t i = 0; i < train->m_nVehicles; ++i)
    {
        const kisTransform transform = kisTrainVehicleTransform(network, train->m_vehicles[i], k_kisTrainFleetPreviewZ);
        if(fleet.m_nPreviewEntities == train->m_nVehicles)
        {
            kisWorldGetTransform(world, fleet.m_previewEntities[i]) = transform;
        }
        else
        {
            fleet.m_previewEntities[i] = kisWorldAddModel(world, kisTrainVehicleModel(train->m_vehicles[i]), transform);
        }
    }
    fleet.m_nPreviewEntities = train->m_nVehicles;
}

//--------------------------------------------------------------------------
// The Select tool, with the pointer on the ground at point and over pickedTrain (or UINT32_MAX): acts on
// a click, and highlights the switch a click would set. A train is picked before a switch under it.
//--------------------------------------------------------------------------
static void kisTrainFleetSelectTool(kisWorld& world, kisTrainFleet& fleet, kisTrackLayout& layout, kisVec2 point, uint32_t pickedTrain)
{
    const bool bClick = kisInputButtonPressed(kisWorldGetInput(world), kisPointerButton::Primary);
    uint32_t hoveredSwitch = k_kisTrackInvalidPiece;
    if(pickedTrain != UINT32_MAX)
    {
        if(bClick)
        {
            kisTrainToggle(fleet.m_trains[pickedTrain]);
        }
    }
    else
    {
        const uint32_t piece = kisTrackNetworkPieceNear(layout.m_network, point, k_kisTrainFleetSwitchDistance);
        if(piece != k_kisTrackInvalidPiece && kisTrackPieceIsSwitch(layout.m_network.m_slots[piece].m_piece.m_type) && !kisTrainFleetIsOnPiece(fleet, piece))
        {
            hoveredSwitch = piece;
            if(bClick)
            {
                kisTrackLayoutSetDiverging(world, layout, piece, !layout.m_network.m_slots[piece].m_bDiverging);
            }
        }
    }
    kisTrackLayoutHighlightSwitch(world, layout, hoveredSwitch);
}

//--------------------------------------------------------------------------
// The Train tool, with the pointer on the ground at point and over pickedTrain (or UINT32_MAX): returns
// the train it would place there, if any, and places it on a click.
//--------------------------------------------------------------------------
static bool kisTrainFleetPlaceTool(kisWorld& world, kisTrainFleet& fleet, const kisTrackLayout& layout, kisVec2 point, uint32_t pickedTrain, uint32_t nCarriages, kisTrain& preview_out)
{
    const kisInput& input = kisWorldGetInput(world);
    if(kisInputKeyPressed(input, 'r'))
    {
        fleet.m_bPreviewReversed = !fleet.m_bPreviewReversed;
    }
    if(pickedTrain != UINT32_MAX)
    {
        return false;
    }

    // Track: a train there, its locomotive's front at the pointer.
    kisTrackPosition front;
    if(!kisTrackNetworkPositionNear(layout.m_network, point, k_kisTrainFleetTrackDistance, front))
    {
        return false;
    }
    if(fleet.m_bPreviewReversed)
    {
        front = kisTrackPositionReversed(front);
    }
    kisTrain placed;
    if(!kisTrainPlace(layout.m_network, front, nCarriages, placed) || !kisTrainFleetHasRoom(fleet, layout.m_network, placed))
    {
        return false;
    }
    if(kisInputButtonPressed(input, kisPointerButton::Primary))
    {
        kisTrainFleetAdd(world, fleet, layout.m_network, placed);
        return false;
    }
    preview_out = placed;
    return true;
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisTrainFleetUpdate(kisWorld& world, kisTrainFleet& fleet, kisTrackLayout& layout, kisTrainFleetMode mode, uint32_t nCarriages, const kisTrackPosition* signals, uint32_t nSignals, float dt)
{
    // Trains whose track went.
    for(uint32_t index = 0; index < k_kisTrainFleetMaxTrains; ++index)
    {
        if(fleet.m_bActive[index] && !kisTrainIsOnTrack(layout.m_network, fleet.m_trains[index]))
        {
            kisTrainFleetRemove(world, fleet, index);
        }
    }

    // The pointer.
    kisInput& input = kisWorldGetInput(world);
    kisVec3 origin, direction, hit;
    kisWorldViewRay(world, input.m_pointer, origin, direction);
    bool bShowPreview = false;
    bool bSelecting = false;
    uint32_t hoveredTrain = UINT32_MAX;
    if(kisInputPointerForGame(input) && kisRayHitHorizontalPlane(origin, direction, k_kisTrackRailTopZ, hit))
    {
        const kisVec2 point(hit);
        const bool bRemove = kisInputButtonPressed(input, kisPointerButton::Secondary) || (mode == kisTrainFleetMode::Remove && kisInputButtonPressed(input, kisPointerButton::Primary));
        kisVec3 pickHit = hit;
        kisRayHitHorizontalPlane(origin, direction, k_kisTrackRailTopZ + k_kisTrainFleetPickHeight, pickHit);
        const uint32_t under = kisTrainFleetTrainNear(fleet, layout.m_network, kisVec2(pickHit), k_kisTrainFleetPickDistance);
        if(bRemove && under != UINT32_MAX)
        {
            kisTrainFleetRemove(world, fleet, under);
            input.m_bPointerCaptured = true;
        }
        else if(mode == kisTrainFleetMode::Select)
        {
            bSelecting = true;
            hoveredTrain = under;
            kisTrainFleetSelectTool(world, fleet, layout, point, under);
        }
        else if(mode == kisTrainFleetMode::Train)
        {
            bShowPreview = kisTrainFleetPlaceTool(world, fleet, layout, point, under, nCarriages, fleet.m_preview);
        }
    }
    if(!bSelecting)
    {
        kisTrackLayoutHighlightSwitch(world, layout, k_kisTrackInvalidPiece);
    }
    kisTrainFleetShowPreview(world, fleet, layout.m_network, bShowPreview ? &fleet.m_preview : nullptr);

    // The trains move on.
    for(uint32_t index = 0; index < k_kisTrainFleetMaxTrains; ++index)
    {
        if(!fleet.m_bActive[index])
        {
            continue;
        }
        kisTrain& train = fleet.m_trains[index];
        const float stop = kisTrainStopDistance(layout.m_network, train, fleet.m_trains, k_kisTrainFleetMaxTrains, index, signals, nSignals);
        kisTrainUpdate(layout.m_network, train, dt, stop);
        for(uint32_t i = 0; i < train.m_nVehicles; ++i)
        {
            kisWorldGetTransform(world, fleet.m_entities[index][i]) = kisTrainVehicleTransform(layout.m_network, train.m_vehicles[i], index == hoveredTrain ? k_kisTrainFleetHoverZ : 0.0f);
        }
    }
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisTrainFleetFollowJunction(kisTrainFleet& fleet, const kisTrackJunction& junction)
{
    for(kisTrain& train : fleet.m_trains)
    {
        for(uint32_t i = 0; i < train.m_nVehicles; ++i)
        {
            train.m_vehicles[i].m_front = kisTrackPositionAfterJunction(train.m_vehicles[i].m_front, junction);
            train.m_vehicles[i].m_back = kisTrackPositionAfterJunction(train.m_vehicles[i].m_back, junction);
        }
    }
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisTrainFleetDestroy(kisWorld& world, kisTrainFleet& fleet)
{
    for(uint32_t index = 0; index < k_kisTrainFleetMaxTrains; ++index)
    {
        if(fleet.m_bActive[index])
        {
            kisTrainFleetRemove(world, fleet, index);
        }
    }
    kisTrainFleetShowPreview(world, fleet, kisTrackNetwork(), nullptr);
}
