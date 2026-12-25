#pragma once

#include <kisRail/kisTrackNetwork.h>

//--------------------------------------------------------------------------
// A place on the track: on a line of a network's piece (see kisTrackPieceLineCount), at distance m_s
// along it, heading along it (m_direction +1) or back (-1).
//--------------------------------------------------------------------------
struct kisTrackPosition
{
    uint32_t m_slot = k_kisTrackInvalidPiece;
    uint32_t m_line = 0;
    float m_s = 0.0f;
    int32_t m_direction = 1;
};

//--------------------------------------------------------------------------
// The piece end a line reaches: at its end (bAtEnd) or its start. See kisTrackPieceEnds.
//--------------------------------------------------------------------------
inline uint32_t kisTrackLineEnd(kisTrackPieceType type, uint32_t iLine, bool bAtEnd)
{
    if(kisTrackPieceIsStation(type))
    {
        return 2 * iLine + (bAtEnd ? 1 : 0);
    }
    if(!bAtEnd)
    {
        return 0;
    }
    return kisTrackPieceIsSwitch(type) ? iLine + 1 : 1;
}

//--------------------------------------------------------------------------
// Where a train coming in by a piece's end goes on: the line, from which end of it, heading into the
// piece. Through a switch from its origin, the way it is set; from
// either of its other ends, back to its origin. This is where the track leads, even through a switch
// closed to the train: see kisTrackSwitchAdmits.
//--------------------------------------------------------------------------
inline kisTrackPosition kisTrackEnterPiece(const kisTrackNetwork& network, uint32_t slot, uint32_t iEnd)
{
    const kisTrackNetwork::Slot& piece = network.m_slots[slot];
    const kisTrackPieceType type = piece.m_piece.m_type;
    kisTrackPosition position;
    position.m_slot = slot;
    if(kisTrackPieceIsStation(type))
    {
        position.m_line = iEnd / 2;
    }
    else if(kisTrackPieceIsSwitch(type))
    {
        position.m_line = iEnd == 0 ? (piece.m_bDiverging ? 1 : 0) : iEnd - 1;
    }
    const bool bFromStart = kisTrackPieceIsStation(type) ? iEnd % 2 == 0 : iEnd == 0;
    position.m_s = bFromStart ? 0.0f : kisTrackPieceLineLength(piece.m_piece, position.m_line);
    position.m_direction = bFromStart ? 1 : -1;
    return position;
}

//--------------------------------------------------------------------------
// Whether a train may come in by a piece's end: always, but by the branch of a switch it is not
// set to.
//--------------------------------------------------------------------------
inline bool kisTrackSwitchAdmits(const kisTrackNetwork::Slot& piece, uint32_t iEnd)
{
    return !kisTrackPieceIsSwitch(piece.m_piece.m_type) || iEnd == 0 || iEnd == (piece.m_bDiverging ? 2u : 1u);
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
inline kisTrackPosition kisTrackPositionReversed(const kisTrackPosition& position)
{
    kisTrackPosition reversed = position;
    reversed.m_direction = -position.m_direction;
    return reversed;
}

//--------------------------------------------------------------------------
// The same place and heading once the junction's switch has taken the place of its piece.
//--------------------------------------------------------------------------
inline kisTrackPosition kisTrackPositionAfterJunction(const kisTrackPosition& position, const kisTrackJunction& junction)
{
    if(position.m_slot != junction.m_slot || junction.m_slot == k_kisTrackInvalidPiece)
    {
        return position;
    }
    kisTrackPosition after = position;
    after.m_line = junction.m_line;
    if(junction.m_bReversed)
    {
        after.m_s = kisTrackPieceLineLength(junction.m_switch, junction.m_line) - position.m_s;
        after.m_direction = -position.m_direction;
    }
    return after;
}

//--------------------------------------------------------------------------
// Moves the position distance metres on along the track, the way it heads, from piece to joined piece.
// Stops at an open end. Returns how far it moved. A position just behind a leader (the bogie ahead of it
// in a train) takes the leader's line through a switch, whatever its setting: a train placed
// across a switch set the other way must not split.
//--------------------------------------------------------------------------
inline float kisTrackAdvance(const kisTrackNetwork& network, kisTrackPosition& position, float distance, const kisTrackPosition* leader = nullptr)
{
    float moved = 0.0f;
    for(uint32_t iPiece = 0; iPiece < k_kisTrackNetworkMaxPieces + 1 && distance > 0.0f; ++iPiece)
    {
        const kisTrackPiece& piece = network.m_slots[position.m_slot].m_piece;
        const float length = kisTrackPieceLineLength(piece, position.m_line);
        const float room = position.m_direction > 0 ? length - position.m_s : position.m_s;
        if(distance <= room)
        {
            position.m_s += (float)position.m_direction * distance;
            return moved + distance;
        }
        position.m_s = position.m_direction > 0 ? length : 0.0f;
        distance -= room;
        moved += room;

        // On to the piece joined to the end it reached, if there is one.
        kisTrackEnd ends[k_kisTrackPieceMaxEnds];
        kisTrackPieceEnds(piece, ends);
        uint32_t nextSlot, nextEnd;
        if(!kisTrackNetworkJoinedEnd(network, ends[kisTrackLineEnd(piece.m_type, position.m_line, position.m_direction > 0)], nextSlot, nextEnd))
        {
            return moved;
        }
        position = kisTrackEnterPiece(network, nextSlot, nextEnd);
        if(leader != nullptr && leader->m_slot == nextSlot && nextEnd == 0 && kisTrackPieceIsSwitch(network.m_slots[nextSlot].m_piece.m_type))
        {
            position.m_line = leader->m_line;
        }
    }
    return moved;
}

//--------------------------------------------------------------------------
// How far ahead of the position, along the track, the first switch closed to a train heading its way
// starts; FLT_MAX if there is none within maxDistance.
//--------------------------------------------------------------------------
inline float kisTrackDistanceToClosedSwitch(const kisTrackNetwork& network, const kisTrackPosition& start, float maxDistance)
{
    kisTrackPosition position = start;
    float distance = 0.0f;
    for(uint32_t iPiece = 0; iPiece < k_kisTrackNetworkMaxPieces + 1; ++iPiece)
    {
        const kisTrackPiece& piece = network.m_slots[position.m_slot].m_piece;
        distance += position.m_direction > 0 ? kisTrackPieceLineLength(piece, position.m_line) - position.m_s : position.m_s;
        if(distance > maxDistance)
        {
            return FLT_MAX;
        }
        kisTrackEnd ends[k_kisTrackPieceMaxEnds];
        kisTrackPieceEnds(piece, ends);
        uint32_t nextSlot, nextEnd;
        if(!kisTrackNetworkJoinedEnd(network, ends[kisTrackLineEnd(piece.m_type, position.m_line, position.m_direction > 0)], nextSlot, nextEnd))
        {
            return FLT_MAX;
        }
        if(!kisTrackSwitchAdmits(network.m_slots[nextSlot], nextEnd))
        {
            return distance;
        }
        position = kisTrackEnterPiece(network, nextSlot, nextEnd);
    }
    return FLT_MAX;
}

//--------------------------------------------------------------------------
// Where the position is on the ground, and the unit direction it heads.
//--------------------------------------------------------------------------
inline kisVec2 kisTrackPositionWorld(const kisTrackNetwork& network, const kisTrackPosition& position, kisVec2* heading_out = nullptr)
{
    const kisTrackPiece& piece = network.m_slots[position.m_slot].m_piece;
    const kisVec2 point = kisTrackPieceLocalToWorld(piece, kisTrackPieceLinePoint(piece, position.m_line, position.m_s));
    if(heading_out != nullptr)
    {
        const float length = kisTrackPieceLineLength(piece, position.m_line);
        const float s0 = glm::max(position.m_s - 0.05f, 0.0f);
        const float s1 = glm::min(position.m_s + 0.05f, length);
        const kisVec2 a = kisTrackPieceLocalToWorld(piece, kisTrackPieceLinePoint(piece, position.m_line, s0));
        const kisVec2 b = kisTrackPieceLocalToWorld(piece, kisTrackPieceLinePoint(piece, position.m_line, s1));
        *heading_out = glm::normalize(b - a) * (float)position.m_direction;
    }
    return point;
}

//--------------------------------------------------------------------------
// The position on the network's lines nearest the point, within maxDistance, heading along its line.
// Returns false if no line comes that near.
//--------------------------------------------------------------------------
inline bool kisTrackNetworkPositionNear(const kisTrackNetwork& network, kisVec2 point, float maxDistance, kisTrackPosition& position_out)
{
    bool bFound = false;
    float best = maxDistance;
    for(uint32_t iSlot = 0; iSlot < network.m_slots.num(); ++iSlot)
    {
        if(!network.m_slots[iSlot].m_bActive)
        {
            continue;
        }
        const kisTrackPiece& piece = network.m_slots[iSlot].m_piece;
        for(uint32_t iLine = 0; iLine < kisTrackPieceLineCount(piece.m_type); ++iLine)
        {
            const float length = kisTrackPieceLineLength(piece, iLine);
            const uint32_t nSteps = (uint32_t)ceilf(length / k_kisTrackSampleStep);
            for(uint32_t i = 0; i <= nSteps; ++i)
            {
                const float s = length * (float)i / (float)nSteps;
                const float distance = glm::length(kisTrackPieceLocalToWorld(piece, kisTrackPieceLinePoint(piece, iLine, s)) - point);
                if(distance < best)
                {
                    best = distance;
                    position_out = kisTrackPosition{iSlot, iLine, s, 1};
                    bFound = true;
                }
            }
        }
    }
    return bFound;
}

//--------------------------------------------------------------------------
// Trains: a diesel locomotive and 1 to 4 carriages, each vehicle on two bogies that follow the track.
//--------------------------------------------------------------------------
const uint32_t k_kisTrainMaxCarriages = 4;
const uint32_t k_kisTrainMaxVehicles = k_kisTrainMaxCarriages + 1;
const float k_kisTrainLocomotiveLength = 12.0f;
const float k_kisTrainCarriageLength = 10.0f;
const float k_kisTrainGap = 1.0f;                   // Between two vehicles.
const float k_kisTrainBogieInset = 2.5f;            // From a vehicle's end to its bogie's pivot.
const float k_kisTrainMaxSpeed = 12.0f;             // Metres per second.
const float k_kisTrainAcceleration = 4.0f;
const float k_kisTrainBraking = 8.0f;

//--------------------------------------------------------------------------
// A vehicle: its bogies, the one ahead and the one behind as the train goes, and whether it is turned
// round (its model's front, +Y, towards m_back) since the train changed direction.
//--------------------------------------------------------------------------
struct kisTrainVehicle
{
    kisTrackPosition m_front;
    kisTrackPosition m_back;
    bool m_bLocomotive = false;
    bool m_bTurned = false;
};

//--------------------------------------------------------------------------
// A train: its vehicles from the front, as it goes, to the back. It runs when m_bRunning, speeding up
// to k_kisTrainMaxSpeed, and slows to a stop when not; at an open end it stops at once (m_bAtEnd).
//--------------------------------------------------------------------------
struct kisTrain
{
    kisTrainVehicle m_vehicles[k_kisTrainMaxVehicles];
    uint32_t m_nVehicles = 0;
    float m_speed = 0.0f;
    bool m_bRunning = false;
    bool m_bAtEnd = false;
};

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
inline float kisTrainVehicleLength(const kisTrainVehicle& vehicle)
{
    return vehicle.m_bLocomotive ? k_kisTrainLocomotiveLength : k_kisTrainCarriageLength;
}

//--------------------------------------------------------------------------
// The train with nCarriages behind a locomotive whose front end is at the position, heading the way it
// heads. Returns false if the track behind it is too short for it.
//--------------------------------------------------------------------------
inline bool kisTrainPlace(const kisTrackNetwork& network, const kisTrackPosition& front, uint32_t nCarriages, kisTrain& train_out)
{
    KIS_ASSERT(nCarriages >= 1 && nCarriages <= k_kisTrainMaxCarriages);
    kisTrain train;
    train.m_nVehicles = nCarriages + 1;
    kisTrackPosition behind = kisTrackPositionReversed(front);     // Walking back along the train.
    float step = k_kisTrainBogieInset;
    for(uint32_t i = 0; i < train.m_nVehicles; ++i)
    {
        kisTrainVehicle& vehicle = train.m_vehicles[i];
        vehicle.m_bLocomotive = i == 0;
        if(kisTrackAdvance(network, behind, step) < step)
        {
            return false;
        }
        vehicle.m_front = kisTrackPositionReversed(behind);
        step = kisTrainVehicleLength(vehicle) - 2.0f * k_kisTrainBogieInset;
        if(kisTrackAdvance(network, behind, step) < step)
        {
            return false;
        }
        vehicle.m_back = kisTrackPositionReversed(behind);
        step = 2.0f * k_kisTrainBogieInset + k_kisTrainGap;
    }
    train_out = train;
    return true;
}

//--------------------------------------------------------------------------
// Turns the train round: its back is now its front, and it heads the other way.
//--------------------------------------------------------------------------
inline void kisTrainReverse(kisTrain& train)
{
    for(uint32_t i = 0; i < train.m_nVehicles / 2; ++i)
    {
        const kisTrainVehicle swapped = train.m_vehicles[i];
        train.m_vehicles[i] = train.m_vehicles[train.m_nVehicles - 1 - i];
        train.m_vehicles[train.m_nVehicles - 1 - i] = swapped;
    }
    for(uint32_t i = 0; i < train.m_nVehicles; ++i)
    {
        kisTrainVehicle& vehicle = train.m_vehicles[i];
        const kisTrackPosition front = vehicle.m_front;
        vehicle.m_front = kisTrackPositionReversed(vehicle.m_back);
        vehicle.m_back = kisTrackPositionReversed(front);
        vehicle.m_bTurned = !vehicle.m_bTurned;
    }
    train.m_speed = 0.0f;
    train.m_bAtEnd = false;
}

//--------------------------------------------------------------------------
// What a click on the train does: a running train stops; a stopped one sets off, turned round first if
// it stopped at an open end.
//--------------------------------------------------------------------------
inline void kisTrainToggle(kisTrain& train)
{
    if(train.m_bRunning)
    {
        train.m_bRunning = false;
        return;
    }
    if(train.m_bAtEnd)
    {
        kisTrainReverse(train);
    }
    train.m_bRunning = true;
}

//--------------------------------------------------------------------------
// Moves the train on for dt seconds. Its front end stops at an open end: then it stops running. It also
// stops short of stopDistance metres ahead (a red signal, a closed switch), still running, and sets off again once that
// is lifted; it brakes for it as it nears it, harder if it comes up too close to brake gently.
//--------------------------------------------------------------------------
inline void kisTrainUpdate(const kisTrackNetwork& network, kisTrain& train, float dt, float stopDistance = FLT_MAX)
{
    if(train.m_bRunning)
    {
        train.m_speed = glm::min(train.m_speed + k_kisTrainAcceleration * dt, k_kisTrainMaxSpeed);
        if(stopDistance < FLT_MAX)
        {
            train.m_speed = glm::min(train.m_speed, sqrtf(2.0f * k_kisTrainBraking * stopDistance));
        }
    }
    else
    {
        train.m_speed = glm::max(train.m_speed - k_kisTrainBraking * dt, 0.0f);
    }
    float distance = glm::min(train.m_speed * dt, stopDistance);
    if(distance <= 0.0f || train.m_nVehicles == 0)
    {
        return;
    }

    // How far the front end can go: its bogie, looking ahead the inset further.
    kisTrackPosition probe = train.m_vehicles[0].m_front;
    const float room = kisTrackAdvance(network, probe, distance + k_kisTrainBogieInset) - k_kisTrainBogieInset;
    if(room < distance - 1e-4f)
    {
        distance = glm::max(room, 0.0f);
        train.m_speed = 0.0f;
        train.m_bRunning = false;
        train.m_bAtEnd = true;
    }
    const kisTrackPosition* leader = nullptr;
    for(uint32_t i = 0; i < train.m_nVehicles; ++i)
    {
        kisTrainVehicle& vehicle = train.m_vehicles[i];
        kisTrackAdvance(network, vehicle.m_front, distance, leader);
        kisTrackAdvance(network, vehicle.m_back, distance, &vehicle.m_front);
        leader = &vehicle.m_back;
    }
}

//--------------------------------------------------------------------------
// Whether a bogie of the train is on the piece: a switch under a train must not change. A train's bogies
// are no more than 7 m apart and every line of a piece is longer, so a train over a piece has a bogie
// on it.
//--------------------------------------------------------------------------
inline bool kisTrainIsOnPiece(const kisTrain& train, uint32_t slot)
{
    for(uint32_t i = 0; i < train.m_nVehicles; ++i)
    {
        if(train.m_vehicles[i].m_front.m_slot == slot || train.m_vehicles[i].m_back.m_slot == slot)
        {
            return true;
        }
    }
    return false;
}

//--------------------------------------------------------------------------
// Whether every bogie of the train is on a piece still in the network.
//--------------------------------------------------------------------------
inline bool kisTrainIsOnTrack(const kisTrackNetwork& network, const kisTrain& train)
{
    for(uint32_t i = 0; i < train.m_nVehicles; ++i)
    {
        if(!kisTrackNetworkIsActive(network, train.m_vehicles[i].m_front.m_slot) || !kisTrackNetworkIsActive(network, train.m_vehicles[i].m_back.m_slot))
        {
            return false;
        }
    }
    return true;
}

//--------------------------------------------------------------------------
// Where a vehicle is drawn: between its bogies on the ground, and its yaw (its model's front, +Y,
// towards the way it heads, or back if it is turned round).
//--------------------------------------------------------------------------
inline void kisTrainVehiclePlacement(const kisTrackNetwork& network, const kisTrainVehicle& vehicle, kisVec2& centre_out, float& yaw_out)
{
    const kisVec2 front = kisTrackPositionWorld(network, vehicle.m_front);
    const kisVec2 back = kisTrackPositionWorld(network, vehicle.m_back);
    centre_out = (front + back) * 0.5f;
    const kisVec2 heading = vehicle.m_bTurned ? back - front : front - back;
    yaw_out = atan2f(-heading.x, heading.y);
}
