#pragma once

#include <kisCore/kisFixedArray.h>
#include <kisRail/kisStation.h>
#include <kisRail/kisTrack.h>

#include <cfloat>

const uint32_t k_kisTrackNetworkMaxPieces = 200;
const uint32_t k_kisTrackInvalidPiece = UINT32_MAX;
// Pieces' centre lines must stay this far apart, in metres, except where they join: less than the
// track's width, so that the two pieces going on from a switch fit, their ends half a cell apart.
const float k_kisTrackClearance = 8.0f;
const float k_kisTrackSampleStep = 1.0f;        // Along a piece, between the points its footprint is checked at.
const float k_kisTrackJoinZone = k_kisTrackClearance + k_kisTrackSampleStep;     // Around a join, where its pieces may be close.
const uint32_t k_kisTrackMaxSamples = 1024;

//--------------------------------------------------------------------------
// The track: its pieces, in slots whose index stays the same while the piece is there. A switch is set
// straight (its line 0) or diverging (its arc, line 1): open between its origin and that branch, both
// ways. The other branch is closed: a train on it is held before the switch (kisTrackSwitchAdmits).
//--------------------------------------------------------------------------
struct kisTrackNetwork
{
    struct Slot
    {
        kisTrackPiece m_piece;
        bool m_bActive = false;
        bool m_bDiverging = false;
    };
    kisFixedArray<Slot, k_kisTrackNetworkMaxPieces> m_slots;
};

//--------------------------------------------------------------------------
// The points of the ground a piece covers, every k_kisTrackSampleStep metres: along its lines (see
// kisTrackPieceLineCount), and for a station along lines across its platforms and building too, no more
// than the clearance apart. Returns how many.
//--------------------------------------------------------------------------
inline uint32_t kisTrackPieceFootprint(const kisTrackPiece& piece, kisVec2 points_out[k_kisTrackMaxSamples])
{
    uint32_t n = 0;
    if(!kisTrackPieceIsStation(piece.m_type))
    {
        for(uint32_t iLine = 0; iLine < kisTrackPieceLineCount(piece.m_type); ++iLine)
        {
            const float length = kisTrackPieceLineLength(piece, iLine);
            const uint32_t nSteps = (uint32_t)ceilf(length / k_kisTrackSampleStep);
            for(uint32_t i = 0; i <= nSteps; ++i)
            {
                points_out[n++] = kisTrackPieceLocalToWorld(piece, kisTrackPieceLinePoint(piece, iLine, length * (float)i / (float)nSteps));
            }
        }
        return n;
    }

    kisStationLine lines[k_kisStationMaxFootprintLines];
    const uint32_t nLines = kisStationFootprintLines(piece, k_kisTrackClearance, lines);
    for(uint32_t iLine = 0; iLine < nLines; ++iLine)
    {
        const kisStationLine& line = lines[iLine];
        const uint32_t nSteps = (uint32_t)ceilf((line.m_y1 - line.m_y0) / k_kisTrackSampleStep);
        for(uint32_t i = 0; i <= nSteps; ++i)
        {
            KIS_ASSERT(n < k_kisTrackMaxSamples);
            points_out[n++] = kisTrackPieceLocalToWorld(piece, kisVec2(line.m_x, line.m_y0 + (line.m_y1 - line.m_y0) * (float)i / (float)nSteps));
        }
    }
    return n;
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
inline bool kisTrackNetworkIsActive(const kisTrackNetwork& network, uint32_t index)
{
    return index < network.m_slots.num() && network.m_slots[index].m_bActive;
}

//--------------------------------------------------------------------------
// Whether two footprints come closer than the clearance, other than both within k_kisTrackJoinZone of
// one of the points where the pieces join.
//--------------------------------------------------------------------------
inline bool kisTrackFootprintsClash(const kisVec2* a, uint32_t nA, const kisVec2* b, uint32_t nB, const kisVec2* joins, uint32_t nJoins)
{
    const float clearance2 = k_kisTrackClearance * k_kisTrackClearance;
    const float joinZone2 = k_kisTrackJoinZone * k_kisTrackJoinZone;
    for(uint32_t i = 0; i < nA; ++i)
    {
        for(uint32_t j = 0; j < nB; ++j)
        {
            const kisVec2 d = a[i] - b[j];
            if(glm::dot(d, d) >= clearance2)
            {
                continue;
            }
            bool bAtJoin = false;
            for(uint32_t k = 0; k < nJoins && !bAtJoin; ++k)
            {
                const kisVec2 da = a[i] - joins[k];
                const kisVec2 db = b[j] - joins[k];
                bAtJoin = glm::dot(da, da) < joinZone2 && glm::dot(db, db) < joinZone2;
            }
            if(!bAtJoin)
            {
                return true;
            }
        }
    }
    return false;
}

//--------------------------------------------------------------------------
// A circle around a footprint, to skip pieces that are far apart.
//--------------------------------------------------------------------------
inline void kisTrackFootprintBounds(const kisVec2* points, uint32_t n, kisVec2& centre_out, float& radius_out)
{
    kisVec2 lo = points[0];
    kisVec2 hi = points[0];
    for(uint32_t i = 1; i < n; ++i)
    {
        lo = glm::min(lo, points[i]);
        hi = glm::max(hi, points[i]);
    }
    centre_out = (lo + hi) * 0.5f;
    radius_out = glm::length(hi - lo) * 0.5f;
}

//--------------------------------------------------------------------------
// A piece's footprint (kisTrackPieceFootprint) and the circle around it.
//--------------------------------------------------------------------------
struct kisTrackFootprint
{
    kisVec2 m_points[k_kisTrackMaxSamples];
    uint32_t m_nPoints;
    kisVec2 m_centre;
    float m_radius;
};

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
inline void kisTrackFootprintOf(const kisTrackPiece& piece, kisTrackFootprint& footprint_out)
{
    footprint_out.m_nPoints = kisTrackPieceFootprint(piece, footprint_out.m_points);
    kisTrackFootprintBounds(footprint_out.m_points, footprint_out.m_nPoints, footprint_out.m_centre, footprint_out.m_radius);
}

//--------------------------------------------------------------------------
// Whether the piece, whose footprint is given, can be laid with another: where their ends meet they must
// join (face each other), and elsewhere they must keep k_kisTrackClearance apart.
//--------------------------------------------------------------------------
inline bool kisTrackPieceFitsWith(const kisTrackPiece& piece, const kisTrackFootprint& footprint, const kisTrackPiece& other)
{
    // Ends at the same point join, or clash.
    kisTrackEnd ends[k_kisTrackPieceMaxEnds];
    const uint32_t nEnds = kisTrackPieceEnds(piece, ends);
    kisTrackEnd otherEnds[k_kisTrackPieceMaxEnds];
    const uint32_t nOtherEnds = kisTrackPieceEnds(other, otherEnds);
    kisVec2 joins[k_kisTrackPieceMaxEnds];
    uint32_t nJoins = 0;
    for(uint32_t i = 0; i < nEnds; ++i)
    {
        for(uint32_t j = 0; j < nOtherEnds; ++j)
        {
            if(ends[i].m_point == otherEnds[j].m_point)
            {
                if(otherEnds[j].m_direction != kisTrackTurnDirection(ends[i].m_direction, 4))
                {
                    return false;
                }
                joins[nJoins++] = kisTrackPointWorld(ends[i].m_point);
            }
        }
    }

    kisTrackFootprint otherFootprint;
    kisTrackFootprintOf(other, otherFootprint);
    return glm::length(otherFootprint.m_centre - footprint.m_centre) >= footprint.m_radius + otherFootprint.m_radius + k_kisTrackClearance
        || !kisTrackFootprintsClash(footprint.m_points, footprint.m_nPoints, otherFootprint.m_points, otherFootprint.m_nPoints, joins, nJoins);
}

//--------------------------------------------------------------------------
// Whether the piece can go in: where its ends meet another piece's ends they must join (face each
// other), and elsewhere it must keep k_kisTrackClearance from every other piece. The one in the slot
// replaced, if any, is left out: the piece takes its place.
//--------------------------------------------------------------------------
inline bool kisTrackNetworkCanAdd(const kisTrackNetwork& network, const kisTrackPiece& piece, uint32_t replaced = k_kisTrackInvalidPiece)
{
    kisTrackFootprint footprint;
    kisTrackFootprintOf(piece, footprint);
    for(uint32_t i = 0; i < network.m_slots.num(); ++i)
    {
        const kisTrackNetwork::Slot& slot = network.m_slots[i];
        if(slot.m_bActive && i != replaced && !kisTrackPieceFitsWith(piece, footprint, slot.m_piece))
        {
            return false;
        }
    }
    return true;
}

//--------------------------------------------------------------------------
// Adds the piece in the first free slot and returns its index, or k_kisTrackInvalidPiece if the
// network is full. Does not check kisTrackNetworkCanAdd.
//--------------------------------------------------------------------------
inline uint32_t kisTrackNetworkAdd(kisTrackNetwork& network, const kisTrackPiece& piece)
{
    uint32_t index = 0;
    while(index < network.m_slots.num() && network.m_slots[index].m_bActive)
    {
        ++index;
    }
    if(index == k_kisTrackNetworkMaxPieces)
    {
        return k_kisTrackInvalidPiece;
    }
    if(index == network.m_slots.num())
    {
        network.m_slots.add(kisTrackNetwork::Slot());
    }
    network.m_slots[index].m_piece = piece;
    network.m_slots[index].m_bActive = true;
    network.m_slots[index].m_bDiverging = false;
    return index;
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
inline void kisTrackNetworkRemove(kisTrackNetwork& network, uint32_t index)
{
    KIS_ASSERT(kisTrackNetworkIsActive(network, index));
    network.m_slots[index].m_bActive = false;
}

//--------------------------------------------------------------------------
// A switch that can take the place of a straight or an arc of the network, so that other track joins it:
// one of the switch's lines runs where the piece does, between the same ends, and the other branches off.
//--------------------------------------------------------------------------
struct kisTrackJunction
{
    uint32_t m_slot = k_kisTrackInvalidPiece;   // The piece's.
    kisTrackPiece m_switch;
    uint32_t m_line = 0;                        // The switch's line that runs where the piece does.
    bool m_bReversed = false;                   // That line runs from the piece's far end to its origin.
    kisTrackEnd m_branch;                       // The other line's end, heading out of the switch.
};

const uint32_t k_kisTrackPieceMaxJunctions = 4;

//--------------------------------------------------------------------------
// The switches that can take the place of the piece in the slot, whether or not they fit: four for a
// straight (from either end, to either side), two for an arc, none for others. Returns how many.
//--------------------------------------------------------------------------
inline uint32_t kisTrackNetworkJunctions(const kisTrackNetwork& network, uint32_t slot, kisTrackJunction junctions_out[k_kisTrackPieceMaxJunctions])
{
    const kisTrackPiece& piece = network.m_slots[slot].m_piece;
    if(kisTrackPieceIsSwitch(piece.m_type) || kisTrackPieceIsStation(piece.m_type))
    {
        return 0;
    }
    kisTrackEnd ends[k_kisTrackPieceMaxEnds];
    kisTrackPieceEnds(piece, ends);
    const kisTrackPieceType types[2] = {kisTrackPieceType::SwitchLeft, kisTrackPieceType::SwitchRight};
    uint32_t n = 0;
    for(uint32_t iFrom = 0; iFrom < 2; ++iFrom)
    {
        const kisTrackEnd& to = ends[1 - iFrom];
        for(const kisTrackPieceType type : types)
        {
            kisTrackJunction junction;
            junction.m_slot = slot;
            junction.m_switch = kisTrackPiece{type, ends[iFrom].m_point, kisTrackTurnDirection(ends[iFrom].m_direction, 4)};
            junction.m_bReversed = iFrom == 1;
            kisTrackEnd switchEnds[k_kisTrackPieceMaxEnds];
            kisTrackPieceEnds(junction.m_switch, switchEnds);
            for(uint32_t iLine = 0; iLine < 2; ++iLine)
            {
                if(switchEnds[iLine + 1].m_point == to.m_point && switchEnds[iLine + 1].m_direction == to.m_direction)
                {
                    junction.m_line = iLine;
                    junction.m_branch = switchEnds[2 - iLine];
                    junctions_out[n++] = junction;
                }
            }
        }
    }
    return n;
}

//--------------------------------------------------------------------------
// Puts the junction's switch in its piece's slot, set the way the track already ran. Trains and signals
// there must follow: see kisTrackPositionAfterJunction.
//--------------------------------------------------------------------------
inline void kisTrackNetworkPlaceJunction(kisTrackNetwork& network, const kisTrackJunction& junction)
{
    KIS_ASSERT(kisTrackNetworkIsActive(network, junction.m_slot));
    network.m_slots[junction.m_slot].m_piece = junction.m_switch;
    network.m_slots[junction.m_slot].m_bDiverging = junction.m_line == 1;
}

//--------------------------------------------------------------------------
// Whether another piece joins the piece end.
//--------------------------------------------------------------------------
inline bool kisTrackNetworkIsJoined(const kisTrackNetwork& network, const kisTrackEnd& end)
{
    const uint8_t facing = kisTrackTurnDirection(end.m_direction, 4);
    for(const kisTrackNetwork::Slot& slot : network.m_slots)
    {
        if(!slot.m_bActive)
        {
            continue;
        }
        kisTrackEnd others[k_kisTrackPieceMaxEnds];
        const uint32_t nOthers = kisTrackPieceEnds(slot.m_piece, others);
        for(uint32_t i = 0; i < nOthers; ++i)
        {
            if(others[i].m_point == end.m_point && others[i].m_direction == facing)
            {
                return true;
            }
        }
    }
    return false;
}

//--------------------------------------------------------------------------
// The piece end joining the piece end, facing it: its piece's slot and which of its ends. Returns false
// if no piece joins it (an open end).
//--------------------------------------------------------------------------
inline bool kisTrackNetworkJoinedEnd(const kisTrackNetwork& network, const kisTrackEnd& end, uint32_t& slot_out, uint32_t& iEnd_out)
{
    const uint8_t facing = kisTrackTurnDirection(end.m_direction, 4);
    for(uint32_t iSlot = 0; iSlot < network.m_slots.num(); ++iSlot)
    {
        if(!network.m_slots[iSlot].m_bActive)
        {
            continue;
        }
        kisTrackEnd others[k_kisTrackPieceMaxEnds];
        const uint32_t nOthers = kisTrackPieceEnds(network.m_slots[iSlot].m_piece, others);
        for(uint32_t i = 0; i < nOthers; ++i)
        {
            if(others[i].m_point == end.m_point && others[i].m_direction == facing)
            {
                slot_out = iSlot;
                iEnd_out = i;
                return true;
            }
        }
    }
    return false;
}

//--------------------------------------------------------------------------
// The piece whose footprint comes nearest the point, if within maxDistance metres of it, or
// k_kisTrackInvalidPiece.
//--------------------------------------------------------------------------
inline uint32_t kisTrackNetworkPieceNear(const kisTrackNetwork& network, kisVec2 point, float maxDistance)
{
    uint32_t nearest = k_kisTrackInvalidPiece;
    float nearestDistance = maxDistance;
    kisVec2 points[k_kisTrackMaxSamples];
    for(uint32_t iSlot = 0; iSlot < network.m_slots.num(); ++iSlot)
    {
        if(!network.m_slots[iSlot].m_bActive)
        {
            continue;
        }
        const uint32_t n = kisTrackPieceFootprint(network.m_slots[iSlot].m_piece, points);
        for(uint32_t i = 0; i < n; ++i)
        {
            const float distance = glm::length(points[i] - point);
            if(distance <= nearestDistance)
            {
                nearest = iSlot;
                nearestDistance = distance;
            }
        }
    }
    return nearest;
}

//--------------------------------------------------------------------------
// The open track ends: piece ends no other piece joins. Returns how many, up to maxEnds.
//--------------------------------------------------------------------------
inline uint32_t kisTrackNetworkOpenEnds(const kisTrackNetwork& network, kisTrackEnd* ends_out, uint32_t maxEnds)
{
    uint32_t n = 0;
    for(const kisTrackNetwork::Slot& slot : network.m_slots)
    {
        if(!slot.m_bActive)
        {
            continue;
        }
        kisTrackEnd ends[k_kisTrackPieceMaxEnds];
        const uint32_t nEnds = kisTrackPieceEnds(slot.m_piece, ends);
        for(uint32_t i = 0; i < nEnds; ++i)
        {
            if(n < maxEnds && !kisTrackNetworkIsJoined(network, ends[i]))
            {
                ends_out[n++] = ends[i];
            }
        }
    }
    return n;
}

const float k_kisTrackPickDistance = 0.5f * k_kisTrackUnit;     // From the pointer to a piece, to lay it on from an open end.
const float k_kisTrackFreePieceMinDistance = 1.5f * k_kisTrackUnit;     // From the pointer to any open end, to start new track.

//--------------------------------------------------------------------------
// Whether an open track end is within k_kisTrackFreePieceMinDistance of the point: near track, a click
// that reaches no piece is a near miss, not the start of new track.
//--------------------------------------------------------------------------
inline bool kisTrackNetworkOpenEndNear(const kisTrackEnd* ends, uint32_t nEnds, kisVec2 point)
{
    for(uint32_t i = 0; i < nEnds; ++i)
    {
        if(glm::length(kisTrackPointWorld(ends[i].m_point) - point) < k_kisTrackFreePieceMinDistance)
        {
            return true;
        }
    }
    return false;
}

//--------------------------------------------------------------------------
// The middle of a piece's centre line, in the world.
//--------------------------------------------------------------------------
inline kisVec2 kisTrackPieceMiddle(const kisTrackPiece& piece)
{
    return kisTrackPieceWorldPoint(piece, kisTrackPieceLength(piece) * 0.5f);
}

//--------------------------------------------------------------------------
// How far the point is from the piece: from the nearest point of the last two thirds of its centre
// line, where a straight and an arc from the same end have parted.
//--------------------------------------------------------------------------
inline float kisTrackPiecePickDistance(const kisTrackPiece& piece, kisVec2 point)
{
    const float length = kisTrackPieceLength(piece);
    float nearest = FLT_MAX;
    for(uint32_t i = 0; i <= 16; ++i)
    {
        const float s = length * (1.0f + 2.0f * (float)i / 16.0f) / 3.0f;
        const float distance = glm::length(kisTrackPieceWorldPoint(piece, s) - point);
        nearest = distance < nearest ? distance : nearest;
    }
    return nearest;
}

//--------------------------------------------------------------------------
// Whether the end is one of the open ends, facing it: a piece ending there closes a gap.
//--------------------------------------------------------------------------
inline bool kisTrackEndMeetsOpenEnd(const kisTrackEnd& end, const kisTrackEnd* ends, uint32_t nEnds)
{
    const uint8_t facing = kisTrackTurnDirection(end.m_direction, 4);
    for(uint32_t i = 0; i < nEnds; ++i)
    {
        if(ends[i].m_point == end.m_point && ends[i].m_direction == facing)
        {
            return true;
        }
    }
    return false;
}

//--------------------------------------------------------------------------
// The piece to lay where the pointer is, auto-connected: of the straights and arcs going on from the
// open track ends that can go in, the one nearest the point (kisTrackPiecePickDistance), within
// k_kisTrackPickDistance; a piece closing a gap comes before any other. Without one, and with no open end
// near the point, a straight across the ground's cell under the point, heading
// freeDirection, if it can go in. Returns false if no piece can go.
//--------------------------------------------------------------------------
inline bool kisTrackNetworkPieceAt(const kisTrackNetwork& network, kisVec2 point, uint8_t freeDirection, kisTrackPiece& piece_out)
{
    const uint32_t k_maxEnds = 64;
    kisTrackEnd ends[k_maxEnds];
    const uint32_t nEnds = kisTrackNetworkOpenEnds(network, ends, k_maxEnds);

    bool bFound = false;
    float bestDistance = k_kisTrackPickDistance;
    const kisTrackTurn turns[3] = {kisTrackTurn::Ahead, kisTrackTurn::Left, kisTrackTurn::Right};
    for(uint32_t iEnd = 0; iEnd < nEnds; ++iEnd)
    {
        for(kisTrackTurn turn : turns)
        {
            kisTrackEnd next;
            const kisTrackPiece candidate = kisTrackContinue(ends[iEnd], turn, next);
            const float distance = kisTrackPiecePickDistance(candidate, point);
            if(distance >= k_kisTrackPickDistance)
            {
                continue;
            }
            const float score = kisTrackEndMeetsOpenEnd(next, ends, nEnds) ? distance - k_kisTrackPickDistance : distance;
            if(score < bestDistance && kisTrackNetworkCanAdd(network, candidate))
            {
                piece_out = candidate;
                bestDistance = score;
                bFound = true;
            }
        }
    }
    if(bFound)
    {
        return true;
    }
    if(kisTrackNetworkOpenEndNear(ends, nEnds, point))
    {
        return false;
    }

    kisTrackPiece piece;
    piece.m_direction = freeDirection % k_kisTrackDirections;
    piece.m_origin = kisTrackCellStart(kisGridCellAt(point), piece.m_direction);
    if(kisTrackNetworkCanAdd(network, piece))
    {
        piece_out = piece;
        return true;
    }
    return false;
}

//--------------------------------------------------------------------------
// How many of a piece's ends other than iJoined meet open ends, facing them: the gaps it closes.
//--------------------------------------------------------------------------
inline uint32_t kisTrackPieceGapsClosed(const kisTrackPiece& piece, uint32_t iJoined, const kisTrackEnd* ends, uint32_t nEnds)
{
    kisTrackEnd pieceEnds[k_kisTrackPieceMaxEnds];
    const uint32_t nPieceEnds = kisTrackPieceEnds(piece, pieceEnds);
    uint32_t n = 0;
    for(uint32_t i = 0; i < nPieceEnds; ++i)
    {
        if(i != iJoined && kisTrackEndMeetsOpenEnd(pieceEnds[i], ends, nEnds))
        {
            ++n;
        }
    }
    return n;
}

//--------------------------------------------------------------------------
// The middle of a switch, between the ends of its straight and its arc, or of a station, in its own frame.
//--------------------------------------------------------------------------
inline kisVec2 kisTrackPieceLocalMiddle(const kisTrackPiece& piece)
{
    if(kisTrackPieceIsStation(piece.m_type))
    {
        return kisStationLocalMiddle(piece);
    }
    KIS_ASSERT(kisTrackPieceIsSwitch(piece.m_type));
    return kisVec2(0.5f * kisTrackPieceLinePoint(piece, 1, kisTrackPieceLineLength(piece, 1)).x, 0.6f * kisTrackPieceLength(piece));
}

//--------------------------------------------------------------------------
// The piece of a type to lay where the pointer is, joined to an open track end by any of its ends (a
// switch laid facing or trailing, a station by any of its tracks): of those that can go in, the one whose
// middle (kisTrackPieceLocalMiddle) is nearest the point, within maxDistance; one closing more gaps comes
// first. Without one, and with no open end near the point, the piece with its origin at freeOrigin,
// heading freeDirection, if it can go in. Returns false if no piece can go.
//--------------------------------------------------------------------------
inline bool kisTrackNetworkJoiningPieceAt(const kisTrackNetwork& network, kisVec2 point, kisTrackPieceType type, float maxDistance,
                                          const kisTrackPoint& freeOrigin, uint8_t freeDirection, kisTrackPiece& piece_out)
{
    const uint32_t k_maxEnds = 64;
    kisTrackEnd ends[k_maxEnds];
    const uint32_t nEnds = kisTrackNetworkOpenEnds(network, ends, k_maxEnds);

    kisTrackPiece shape;
    shape.m_type = type;
    kisTrackEnd shapeEnds[k_kisTrackPieceMaxEnds];
    const uint32_t nShapeEnds = kisTrackPieceEnds(shape, shapeEnds);

    bool bFound = false;
    float bestScore = maxDistance;
    for(uint32_t iEnd = 0; iEnd < nEnds; ++iEnd)
    {
        for(uint32_t iJoin = 0; iJoin < nShapeEnds; ++iJoin)
        {
            const kisTrackPiece candidate = kisTrackPieceJoining(type, iJoin, ends[iEnd]);
            const float distance = glm::length(kisTrackPieceLocalToWorld(candidate, kisTrackPieceLocalMiddle(candidate)) - point);
            if(distance >= maxDistance)
            {
                continue;
            }
            const float score = distance - maxDistance * (float)kisTrackPieceGapsClosed(candidate, iJoin, ends, nEnds);
            if(score < bestScore && kisTrackNetworkCanAdd(network, candidate))
            {
                piece_out = candidate;
                bestScore = score;
                bFound = true;
            }
        }
    }
    if(bFound)
    {
        return true;
    }
    if(kisTrackNetworkOpenEndNear(ends, nEnds, point))
    {
        return false;
    }

    kisTrackPiece piece;
    piece.m_type = type;
    piece.m_origin = freeOrigin;
    piece.m_direction = freeDirection % k_kisTrackDirections;
    if(kisTrackNetworkCanAdd(network, piece))
    {
        piece_out = piece;
        return true;
    }
    return false;
}

const float k_kisSwitchPickDistance = 0.75f * k_kisTrackUnit;      // From the pointer to a switch's middle.

//--------------------------------------------------------------------------
// The switch (SwitchLeft or SwitchRight) to lay where the pointer is, laid facing or trailing on from an
// open end (see kisTrackNetworkJoiningPieceAt), or free across the ground's cell under it.
//--------------------------------------------------------------------------
inline bool kisTrackNetworkSwitchAt(const kisTrackNetwork& network, kisVec2 point, kisTrackPieceType type, uint8_t freeDirection, kisTrackPiece& switch_out)
{
    KIS_ASSERT(kisTrackPieceIsSwitch(type));
    return kisTrackNetworkJoiningPieceAt(network, point, type, k_kisSwitchPickDistance,
                                         kisTrackCellStart(kisGridCellAt(point), freeDirection), freeDirection, switch_out);
}

const float k_kisStationPickDistance = 1.5f * k_kisTrackUnit;     // From the pointer to a station's middle.

//--------------------------------------------------------------------------
// The station with nPlatformTracks to place where the pointer is, joined to an open end by any end of
// any of its tracks (see kisTrackNetworkJoiningPieceAt). Free, the second straight's length of its
// first track crosses the ground's cell under the point.
//--------------------------------------------------------------------------
inline bool kisTrackNetworkStationAt(const kisTrackNetwork& network, kisVec2 point, uint32_t nPlatformTracks, uint8_t freeDirection, kisTrackPiece& station_out)
{
    const kisTrackPieceType type = kisStationPieceType(nPlatformTracks);
    const kisTrackPoint freeOrigin = kisTrackCellStart(kisGridCellAt(point), freeDirection) - kisTrackDirectionStep(freeDirection);
    return kisTrackNetworkJoiningPieceAt(network, point, type, k_kisStationPickDistance, freeOrigin, freeDirection, station_out);
}
