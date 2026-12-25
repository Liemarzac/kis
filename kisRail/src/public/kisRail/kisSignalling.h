#pragma once

#include <kisRail/kisSignalAspect.h>
#include <kisRail/kisTrain.h>

//--------------------------------------------------------------------------
// Signals on the track, the blocks they protect and the aspects they show.
//
// A signal stands at a track position (kisTrackPosition) and governs the trains heading its way. Its
// block is the route ahead of it, the way the switches are set, up to the next signal facing the same
// way, to a switch closed to its trains, or to an open end. A signal shows red while a train is in its
// block; otherwise yellow if the next signal shows red (or the block ends at a closed switch or an open
// end), double yellow if the next shows yellow, and green.
// A train stops before a signal whose block another train is in, and before a switch closed to it, and
// sets off again once the block clears or the switch opens.
//--------------------------------------------------------------------------
const uint32_t k_kisSignalMax = 32;
const uint32_t k_kisTrackWalkMaxSpans = 64;
const uint32_t k_kisSignalNone = UINT32_MAX;
const float k_kisSignalStopMargin = 4.0f;                   // From a train's front end to the signal or switch it stops at.
const float k_kisSignalLookAhead = 60.0f;                   // How far ahead a train looks for a signal or a closed switch.

//--------------------------------------------------------------------------
// A stretch of one line of a piece, from m_s0 to m_s1.
//--------------------------------------------------------------------------
struct kisTrackSpan
{
    uint32_t m_slot = k_kisTrackInvalidPiece;
    uint32_t m_line = 0;
    float m_s0 = 0.0f;
    float m_s1 = 0.0f;
};

//--------------------------------------------------------------------------
// The route walked ahead of a position: its spans, its length, and what ended it: the signal facing
// its way (m_signal), an open end (m_bOpenEnd), a switch closed to it (m_bClosedSwitch), or none of them (the distance or span count ran out).
//--------------------------------------------------------------------------
struct kisTrackWalk
{
    kisTrackSpan m_spans[k_kisTrackWalkMaxSpans];
    uint32_t m_nSpans = 0;
    float m_length = 0.0f;
    uint32_t m_signal = k_kisSignalNone;
    bool m_bOpenEnd = false;
    bool m_bClosedSwitch = false;
};

//--------------------------------------------------------------------------
// Whether the signal is placed: signals are kept in a fixed array, an unused one has no slot.
//--------------------------------------------------------------------------
inline bool kisSignalIsPlaced(const kisTrackPosition& signal)
{
    return signal.m_slot != k_kisTrackInvalidPiece;
}

//--------------------------------------------------------------------------
// The position, or the same one reversed: whichever way a signal there has its lamps, which look back
// at the trains it governs, turned most towards the viewer, a point of the ground.
//--------------------------------------------------------------------------
inline kisTrackPosition kisSignalPositionFacing(const kisTrackNetwork& network, const kisTrackPosition& position, kisVec2 viewer)
{
    kisVec2 heading;
    const kisVec2 point = kisTrackPositionWorld(network, position, &heading);
    return glm::dot(viewer - point, heading) > 0.0f ? kisTrackPositionReversed(position) : position;
}

//--------------------------------------------------------------------------
// Walks the route ahead of the position, the way the switches are set, up to maxDistance. It stops at
// the first signal facing its way strictly ahead of it (on a later line, also one right at its start),
// before a switch closed to it, or at an open end.
//--------------------------------------------------------------------------
inline void kisTrackWalkAhead(const kisTrackNetwork& network, const kisTrackPosition& start, const kisTrackPosition* signals, uint32_t nSignals, float maxDistance, kisTrackWalk& walk_out)
{
    walk_out = kisTrackWalk();
    kisTrackPosition position = start;
    for(uint32_t iSpan = 0; iSpan < k_kisTrackWalkMaxSpans; ++iSpan)
    {
        const kisTrackPiece& piece = network.m_slots[position.m_slot].m_piece;
        const float length = kisTrackPieceLineLength(piece.m_type, position.m_line);
        const float forward = (float)position.m_direction;

        // How far along this line to the line's end, or to the nearest signal facing this way.
        float room = position.m_direction > 0 ? length - position.m_s : position.m_s;
        uint32_t signal = k_kisSignalNone;
        for(uint32_t i = 0; i < nSignals; ++i)
        {
            const kisTrackPosition& candidate = signals[i];
            if(candidate.m_slot != position.m_slot || candidate.m_line != position.m_line || candidate.m_direction != position.m_direction)
            {
                continue;
            }
            const float ahead = (candidate.m_s - position.m_s) * forward;
            const bool bAhead = iSpan == 0 ? ahead > 1e-3f : ahead >= 0.0f;
            if(bAhead && ahead <= room)
            {
                room = ahead;
                signal = i;
            }
        }
        const bool bLimited = walk_out.m_length + room >= maxDistance;
        if(bLimited)
        {
            room = maxDistance - walk_out.m_length;
            signal = k_kisSignalNone;
        }

        kisTrackSpan& span = walk_out.m_spans[walk_out.m_nSpans++];
        span.m_slot = position.m_slot;
        span.m_line = position.m_line;
        span.m_s0 = glm::min(position.m_s, position.m_s + forward * room);
        span.m_s1 = glm::max(position.m_s, position.m_s + forward * room);
        walk_out.m_length += room;
        if(bLimited)
        {
            return;
        }
        if(signal != k_kisSignalNone)
        {
            walk_out.m_signal = signal;
            return;
        }

        // On to the piece joined to the end of the line.
        kisTrackEnd ends[k_kisTrackPieceMaxEnds];
        kisTrackPieceEnds(piece, ends);
        uint32_t nextSlot, nextEnd;
        if(!kisTrackNetworkJoinedEnd(network, ends[kisTrackLineEnd(piece.m_type, position.m_line, position.m_direction > 0)], nextSlot, nextEnd))
        {
            walk_out.m_bOpenEnd = true;
            return;
        }
        if(!kisTrackSwitchAdmits(network.m_slots[nextSlot], nextEnd))
        {
            walk_out.m_bClosedSwitch = true;
            return;
        }
        position = kisTrackEnterPiece(network, nextSlot, nextEnd);
    }
}

//--------------------------------------------------------------------------
// Whether the span holds the position. On a switch, any line will do: its lines share the track at its
// origin, so a train on either is in the way of the other.
//--------------------------------------------------------------------------
inline bool kisTrackSpanHolds(const kisTrackNetwork& network, const kisTrackSpan& span, const kisTrackPosition& position)
{
    if(span.m_slot != position.m_slot)
    {
        return false;
    }
    if(kisTrackPieceIsSwitch(network.m_slots[span.m_slot].m_piece.m_type))
    {
        return true;
    }
    return span.m_line == position.m_line && position.m_s >= span.m_s0 - 1e-3f && position.m_s <= span.m_s1 + 1e-3f;
}

//--------------------------------------------------------------------------
// Whether the train is on the walked route: one of its bogies, or one of its two ends.
//--------------------------------------------------------------------------
inline bool kisTrainIsOnWalk(const kisTrackNetwork& network, const kisTrain& train, const kisTrackWalk& walk)
{
    if(train.m_nVehicles == 0)
    {
        return false;
    }
    kisTrackPosition points[2 * k_kisTrainMaxVehicles + 2];
    uint32_t nPoints = 0;
    for(uint32_t i = 0; i < train.m_nVehicles; ++i)
    {
        points[nPoints++] = train.m_vehicles[i].m_front;
        points[nPoints++] = train.m_vehicles[i].m_back;
    }
    kisTrackPosition front = train.m_vehicles[0].m_front;
    kisTrackAdvance(network, front, k_kisTrainBogieInset);
    points[nPoints++] = front;
    kisTrackPosition back = kisTrackPositionReversed(train.m_vehicles[train.m_nVehicles - 1].m_back);
    kisTrackAdvance(network, back, k_kisTrainBogieInset);
    points[nPoints++] = back;

    for(uint32_t iSpan = 0; iSpan < walk.m_nSpans; ++iSpan)
    {
        for(uint32_t i = 0; i < nPoints; ++i)
        {
            if(kisTrackSpanHolds(network, walk.m_spans[iSpan], points[i]))
            {
                return true;
            }
        }
    }
    return false;
}

//--------------------------------------------------------------------------
// Whether a train of the array, but the one at index except, is on the walked route. An entry with no
// vehicles is not a train.
//--------------------------------------------------------------------------
inline bool kisTrainsAreOnWalk(const kisTrackNetwork& network, const kisTrain* trains, uint32_t nTrains, uint32_t except, const kisTrackWalk& walk)
{
    for(uint32_t i = 0; i < nTrains; ++i)
    {
        if(i != except && kisTrainIsOnWalk(network, trains[i], walk))
        {
            return true;
        }
    }
    return false;
}

//--------------------------------------------------------------------------
// The signal's block: the route ahead of it up to the next signal facing its way, a switch closed to
// its trains, or an open end.
//--------------------------------------------------------------------------
inline void kisSignalBlock(const kisTrackNetwork& network, const kisTrackPosition* signals, uint32_t nSignals, uint32_t iSignal, kisTrackWalk& block_out)
{
    kisTrackWalkAhead(network, signals[iSignal], signals, nSignals, 1e9f, block_out);
}

//--------------------------------------------------------------------------
// What each placed signal shows, given where the trains are.
//--------------------------------------------------------------------------
inline void kisSignallingAspects(const kisTrackNetwork& network, const kisTrackPosition* signals, uint32_t nSignals, const kisTrain* trains, uint32_t nTrains, kisSignalAspect* aspects_out)
{
    KIS_ASSERT(nSignals <= k_kisSignalMax);
    uint32_t next[k_kisSignalMax];
    bool bOccupied[k_kisSignalMax];
    bool bEnds[k_kisSignalMax];         // The block ends where a train must stop: an open end or a closed switch.
    for(uint32_t i = 0; i < nSignals; ++i)
    {
        aspects_out[i] = kisSignalAspect::Green;
        if(!kisSignalIsPlaced(signals[i]))
        {
            continue;
        }
        kisTrackWalk block;
        kisSignalBlock(network, signals, nSignals, i, block);
        next[i] = block.m_signal;
        bEnds[i] = block.m_bOpenEnd || block.m_bClosedSwitch;
        bOccupied[i] = kisTrainsAreOnWalk(network, trains, nTrains, k_kisSignalNone, block);
    }

    // Each signal shows one step more than the next, from red: three passes reach green.
    for(uint32_t pass = 0; pass < 3; ++pass)
    {
        kisSignalAspect previous[k_kisSignalMax];
        for(uint32_t i = 0; i < nSignals; ++i)
        {
            previous[i] = aspects_out[i];
        }
        for(uint32_t i = 0; i < nSignals; ++i)
        {
            if(!kisSignalIsPlaced(signals[i]))
            {
                continue;
            }
            if(bOccupied[i])
            {
                aspects_out[i] = kisSignalAspect::Red;
            }
            else if(next[i] != k_kisSignalNone)
            {
                aspects_out[i] = previous[next[i]] == kisSignalAspect::Green ? kisSignalAspect::Green : (kisSignalAspect)((uint32_t)previous[next[i]] + 1);
            }
            else
            {
                aspects_out[i] = bEnds[i] ? kisSignalAspect::Yellow : kisSignalAspect::Green;
            }
        }
    }
}

//--------------------------------------------------------------------------
// How far the train's front end may go: to k_kisSignalStopMargin before the next signal ahead facing its
// way, if another train is in that signal's block, and as far before the next switch closed to it; else
// as far as it likes (FLT_MAX). A switch only its front end's overhang is over still holds it. The train is at
// iTrain in the array, which may hold it or not (k_kisSignalNone).
//--------------------------------------------------------------------------
inline float kisTrainStopDistance(const kisTrackNetwork& network, const kisTrain& train, const kisTrain* trains, uint32_t nTrains, uint32_t iTrain, const kisTrackPosition* signals, uint32_t nSignals)
{
    if(train.m_nVehicles == 0)
    {
        return FLT_MAX;
    }
    kisTrackPosition front = train.m_vehicles[0].m_front;
    float stop = kisTrackDistanceToClosedSwitch(network, front, k_kisSignalLookAhead);
    if(stop < FLT_MAX)
    {
        stop = glm::max(stop - k_kisTrainBogieInset - k_kisSignalStopMargin, 0.0f);
    }
    kisTrackAdvance(network, front, k_kisTrainBogieInset);
    kisTrackWalk ahead;
    kisTrackWalkAhead(network, front, signals, nSignals, k_kisSignalLookAhead, ahead);
    if(ahead.m_signal == k_kisSignalNone)
    {
        return stop;
    }
    kisTrackWalk block;
    kisSignalBlock(network, signals, nSignals, ahead.m_signal, block);
    if(!kisTrainsAreOnWalk(network, trains, nTrains, iTrain, block))
    {
        return stop;
    }
    return glm::min(stop, glm::max(ahead.m_length - k_kisSignalStopMargin, 0.0f));
}
