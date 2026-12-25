#pragma once

#include <kisRail/kisTrackNetwork.h>

#include <cstring>

const uint32_t k_kisTrackRouteMaxPieces = 64;
const uint32_t k_kisTrackRouteReplanPieces = 3;             // At the route's end, laid afresh each time the pointer moves.
const uint32_t k_kisTrackRouteConnectPieces = 5;            // The same, to join an open end,
const uint32_t k_kisTrackRouteConnectMorePieces = 10;       // or if that cannot be done.
const uint32_t k_kisTrackRouteBackPieces = 6;               // Fewer than a full turn, or closing a loop would take it up.
const float k_kisTrackRouteGrabDistance = 1.25f * k_kisTrackUnit;   // From the pointer to the open end a route starts from.
const float k_kisTrackRouteSnapDistance = 0.9f * k_kisTrackUnit;    // From the pointer to an open end the route then joins.
const float k_kisTrackRouteJunctionDistance = 0.5f * k_kisTrackUnit;    // From the pointer to track the route then joins by a switch,
const float k_kisTrackRouteJunctionReach = 0.75f * k_kisTrackUnit;      // and to the other pieces the switch may be in instead,
const float k_kisTrackRouteJunctionOffWeight = 0.5f;                    // at a cost for each unit they are away.
const uint32_t k_kisTrackRouteMaxTargets = 32;

// The cost of a route, in units: its length, more for each arc, times k_kisTrackRouteLengthWeight,
// plus the square of the distance left to the pointer: a little way off is better than a bend.
const float k_kisTrackRouteArcCost = 0.6f;
const float k_kisTrackRouteLengthWeight = 0.15f;

const uint32_t k_kisTrackRouteMaxNodes = 8192;
const uint32_t k_kisTrackRouteMaxVisits = 1200;             // Bounds the time a search can take,
const uint32_t k_kisTrackRouteConnectMaxVisits = 2400;      // and one to join an open end.
const uint32_t k_kisTrackRouteVisitedSize = 8192;           // A power of two, well above the visits.

//--------------------------------------------------------------------------
// Track being drawn with the pointer: the pieces, not in the network yet, joined end to end from
// m_start. It starts from an open end of the network, or free on the ground, its other end then open too.
// If m_junction has a slot, it ends at the branch of that switch, which takes the place of the piece there.
//--------------------------------------------------------------------------
struct kisTrackRoute
{
    kisTrackEnd m_start;
    kisGridCell m_startCell;        // If m_bFree: the first piece crosses it, whichever way it heads.
    bool m_bFree = false;
    kisTrackPiece m_pieces[k_kisTrackRouteMaxPieces];
    uint32_t m_nPieces = 0;
    kisTrackJunction m_junction;
};

//--------------------------------------------------------------------------
// The search's memory: large, so not for the stack.
//--------------------------------------------------------------------------
struct kisTrackRouteSearch
{
    struct Node
    {
        kisTrackEnd m_end;
        kisTrackPiece m_piece;          // Leading to m_end from the parent's.
        uint32_t m_parent = UINT32_MAX;
        uint32_t m_nPieces = 0;         // From the search's root.
        float m_cost = 0.0f;            // From the search's root.
        float m_distance = 0.0f;        // To the pointer, in units.
        float m_priority = 0.0f;        // The least is visited first.
    };
    Node m_nodes[k_kisTrackRouteMaxNodes];
    uint32_t m_nNodes = 0;
    uint32_t m_heap[k_kisTrackRouteMaxNodes];
    uint32_t m_nHeap = 0;
    uint32_t m_visited[k_kisTrackRouteVisitedSize];

    // A circle round each of the network's pieces.
    kisVec2 m_centres[k_kisTrackNetworkMaxPieces];
    float m_radii[k_kisTrackNetworkMaxPieces];
};

//--------------------------------------------------------------------------
// The track end after the route's first n pieces.
//--------------------------------------------------------------------------
inline kisTrackEnd kisTrackRouteEnd(const kisTrackRoute& route, uint32_t n)
{
    return n == 0 ? route.m_start : kisTrackPieceFarEnd(route.m_pieces[n - 1]);
}

//--------------------------------------------------------------------------
// Starts a route where the pointer is: from the nearest open end within k_kisTrackRouteGrabDistance, or
// free across the ground's cell if there is no track there. Returns false if it cannot start.
//--------------------------------------------------------------------------
inline bool kisTrackRouteBegin(const kisTrackNetwork& network, kisVec2 point, kisTrackRoute& route_out)
{
    route_out.m_nPieces = 0;
    route_out.m_junction = kisTrackJunction();
    const uint32_t k_maxEnds = 64;
    kisTrackEnd ends[k_maxEnds];
    const uint32_t nEnds = kisTrackNetworkOpenEnds(network, ends, k_maxEnds);
    float nearest = k_kisTrackRouteGrabDistance;
    bool bFound = false;
    for(uint32_t i = 0; i < nEnds; ++i)
    {
        const float distance = glm::length(kisTrackPointWorld(ends[i].m_point) - point);
        if(distance < nearest)
        {
            nearest = distance;
            route_out.m_start = ends[i];
            bFound = true;
        }
    }
    route_out.m_bFree = !bFound;
    if(bFound)
    {
        return true;
    }
    route_out.m_startCell = kisGridCellAt(point);
    route_out.m_start.m_direction = 0;
    route_out.m_start.m_point = kisTrackCellStart(route_out.m_startCell, 0);
    return kisTrackNetworkPieceNear(network, point, k_kisTrackClearance) == k_kisTrackInvalidPiece;
}

//--------------------------------------------------------------------------
// Whether a piece can go in the network (as kisTrackNetworkCanAdd) with the route's first nKept pieces
// and those leading to the search's node. The last of these, which it joins, is not checked, nor is the
// network's piece in the slot replaced, if any.
//--------------------------------------------------------------------------
inline bool kisTrackRoutePieceFits(const kisTrackNetwork& network, const kisTrackRouteSearch& search, const kisTrackPiece& piece,
                                   const kisTrackPiece* kept, uint32_t nKept, uint32_t iNode, uint32_t replaced = k_kisTrackInvalidPiece)
{
    kisTrackFootprint footprint;
    kisTrackFootprintOf(piece, footprint);
    for(uint32_t i = 0; i < network.m_slots.num(); ++i)
    {
        if(network.m_slots[i].m_bActive && i != replaced
           && glm::length(search.m_centres[i] - footprint.m_centre) < search.m_radii[i] + footprint.m_radius + k_kisTrackClearance
           && !kisTrackPieceFitsWith(piece, footprint, network.m_slots[i].m_piece))
        {
            return false;
        }
    }

    // The route's own pieces are straights and arcs, at most a cell's diagonal long.
    const float near = k_kisTrackUnit * 1.45f + k_kisTrackClearance;
    bool bJoined = true;
    while(iNode != UINT32_MAX && search.m_nodes[iNode].m_parent != UINT32_MAX)
    {
        const kisTrackPiece& other = search.m_nodes[iNode].m_piece;
        if(!bJoined && glm::length(kisTrackPieceMiddle(other) - footprint.m_centre) < near && !kisTrackPieceFitsWith(piece, footprint, other))
        {
            return false;
        }
        bJoined = false;
        iNode = search.m_nodes[iNode].m_parent;
    }
    for(uint32_t i = nKept; i-- > 0;)
    {
        if(!bJoined && glm::length(kisTrackPieceMiddle(kept[i]) - footprint.m_centre) < near && !kisTrackPieceFitsWith(piece, footprint, kept[i]))
        {
            return false;
        }
        bJoined = false;
    }
    return true;
}

//--------------------------------------------------------------------------
// The search's heap of nodes to visit, the least m_priority first.
//--------------------------------------------------------------------------
inline void kisTrackRouteHeapPush(kisTrackRouteSearch& search, uint32_t iNode)
{
    const float priority = search.m_nodes[iNode].m_priority;
    uint32_t i = search.m_nHeap++;
    while(i > 0 && search.m_nodes[search.m_heap[(i - 1) / 2]].m_priority > priority)
    {
        search.m_heap[i] = search.m_heap[(i - 1) / 2];
        i = (i - 1) / 2;
    }
    search.m_heap[i] = iNode;
}

inline uint32_t kisTrackRouteHeapPop(kisTrackRouteSearch& search)
{
    const uint32_t top = search.m_heap[0];
    const uint32_t last = search.m_heap[--search.m_nHeap];
    const float priority = search.m_nodes[last].m_priority;
    uint32_t i = 0;
    while(2 * i + 1 < search.m_nHeap)
    {
        uint32_t child = 2 * i + 1;
        if(child + 1 < search.m_nHeap && search.m_nodes[search.m_heap[child + 1]].m_priority < search.m_nodes[search.m_heap[child]].m_priority)
        {
            ++child;
        }
        if(search.m_nodes[search.m_heap[child]].m_priority >= priority)
        {
            break;
        }
        search.m_heap[i] = search.m_heap[child];
        i = child;
    }
    search.m_heap[i] = last;
    return top;
}

//--------------------------------------------------------------------------
// Marks a track end visited; returns false if it already was.
//--------------------------------------------------------------------------
inline bool kisTrackRouteVisit(kisTrackRouteSearch& search, const kisTrackEnd& end)
{
    const uint32_t x = (uint32_t)(end.m_point.m_x + 0x2000) & 0x3FFF;
    const uint32_t y = (uint32_t)(end.m_point.m_y + 0x2000) & 0x3FFF;
    const uint32_t key = (1u << 31) | (x << 17) | (y << 3) | end.m_direction;       // Never 0, an empty place.
    uint32_t i = ((key * 2654435761u) >> 16) & (k_kisTrackRouteVisitedSize - 1);
    while(search.m_visited[i] != 0)
    {
        if(search.m_visited[i] == key)
        {
            return false;
        }
        i = (i + 1) & (k_kisTrackRouteVisitedSize - 1);
    }
    search.m_visited[i] = key;
    return true;
}

//--------------------------------------------------------------------------
// The cost of a piece, in units.
//--------------------------------------------------------------------------
inline float kisTrackRoutePieceCost(const kisTrackPiece& piece)
{
    return kisTrackPieceLength(piece) / k_kisTrackUnit + (piece.m_type == kisTrackPieceType::Straight ? 0.0f : k_kisTrackRouteArcCost);
}

//--------------------------------------------------------------------------
// Starts a search from the end of the route's first nKept pieces.
//--------------------------------------------------------------------------
inline void kisTrackRouteSearchBegin(kisTrackRouteSearch& search, const kisTrackRoute& route, uint32_t nKept, kisVec2 point)
{
    memset(search.m_visited, 0, sizeof(search.m_visited));
    search.m_nHeap = 0;
    search.m_nNodes = 1;
    kisTrackRouteSearch::Node& root = search.m_nodes[0];
    root = kisTrackRouteSearch::Node();
    root.m_end = kisTrackRouteEnd(route, nKept);
    root.m_distance = glm::length(kisTrackPointWorld(root.m_end.m_point) - point) / k_kisTrackUnit;
    kisTrackRouteHeapPush(search, 0);
}

//--------------------------------------------------------------------------
// Adds the node a turn on from another; the caller sets its priority and pushes it on the heap.
//--------------------------------------------------------------------------
inline uint32_t kisTrackRouteSearchAdd(kisTrackRouteSearch& search, uint32_t iParent, kisTrackTurn turn, kisVec2 point)
{
    const kisTrackRouteSearch::Node& parent = search.m_nodes[iParent];
    const uint32_t iNode = search.m_nNodes++;
    kisTrackRouteSearch::Node& node = search.m_nodes[iNode];
    node.m_piece = kisTrackContinue(parent.m_end, turn, node.m_end);
    node.m_parent = iParent;
    node.m_nPieces = parent.m_nPieces + 1;
    node.m_cost = parent.m_cost + kisTrackRoutePieceCost(node.m_piece);
    node.m_distance = glm::length(kisTrackPointWorld(node.m_end.m_point) - point) / k_kisTrackUnit;
    return iNode;
}

//--------------------------------------------------------------------------
// Replaces the route's pieces after the first nKept by those leading to the search's node.
//--------------------------------------------------------------------------
inline void kisTrackRouteTake(const kisTrackRouteSearch& search, uint32_t iNode, kisTrackRoute& route, uint32_t nKept)
{
    route.m_nPieces = nKept + search.m_nodes[iNode].m_nPieces;
    for(uint32_t i = route.m_nPieces; i > nKept; --i)
    {
        route.m_pieces[i - 1] = search.m_nodes[iNode].m_piece;
        iNode = search.m_nodes[iNode].m_parent;
    }
}

//--------------------------------------------------------------------------
// Replaces the route's pieces after the first nKept by those that get nearest the point for the least
// track, going round what is in the way.
//--------------------------------------------------------------------------
inline void kisTrackRouteReach(const kisTrackNetwork& network, kisTrackRouteSearch& search, kisTrackRoute& route, uint32_t nKept, kisVec2 point)
{
    kisTrackRouteSearchBegin(search, route, nKept, point);

    uint32_t best = 0;
    float bestScore = FLT_MAX;
    const kisTrackTurn turns[3] = {kisTrackTurn::Ahead, kisTrackTurn::Left, kisTrackTurn::Right};
    for(uint32_t nVisits = 0; search.m_nHeap > 0 && nVisits < k_kisTrackRouteMaxVisits;)
    {
        const uint32_t iNode = kisTrackRouteHeapPop(search);
        const kisTrackRouteSearch::Node node = search.m_nodes[iNode];
        if(k_kisTrackRouteLengthWeight * (node.m_cost + node.m_distance) >= bestScore)
        {
            continue;       // Even going straight to the pointer from here is no better.
        }
        // A piece that does not fit leaves its end unvisited: another way there may.
        if(iNode != 0 && !kisTrackRoutePieceFits(network, search, node.m_piece, route.m_pieces, nKept, node.m_parent))
        {
            ++nVisits;
            continue;
        }
        if(!kisTrackRouteVisit(search, node.m_end))
        {
            continue;
        }
        ++nVisits;

        const float score = node.m_distance * node.m_distance + k_kisTrackRouteLengthWeight * node.m_cost;
        if(score < bestScore)
        {
            best = iNode;
            bestScore = score;
        }
        if(nKept + node.m_nPieces == k_kisTrackRouteMaxPieces)
        {
            continue;
        }
        for(kisTrackTurn turn : turns)
        {
            if(search.m_nNodes == k_kisTrackRouteMaxNodes)
            {
                break;
            }
            // Leaning towards the pointer, to get there soon; worse nodes are then skipped.
            const uint32_t iNext = kisTrackRouteSearchAdd(search, iNode, turn, point);
            kisTrackRouteSearch::Node& next = search.m_nodes[iNext];
            next.m_priority = next.m_cost + 1.5f * next.m_distance;
            kisTrackRouteHeapPush(search, iNext);
        }
    }
    kisTrackRouteTake(search, best, route, nKept);
}

//--------------------------------------------------------------------------
// Where a route may end: at an open end, or at the branch of a switch that takes the place of a piece.
//--------------------------------------------------------------------------
struct kisTrackRouteTarget
{
    kisTrackEnd m_end;                  // Heading out of the track there, towards the route.
    kisTrackJunction m_junction;        // Without a slot for an open end.
    float m_cost = 0.0f;                // Added to the route's, to choose between targets.
};

//--------------------------------------------------------------------------
// Whether the junction's switch, already known to fit the network, fits the route's first nKept pieces
// and those leading to the search's node.
//--------------------------------------------------------------------------
inline bool kisTrackRouteJunctionFits(const kisTrackRouteSearch& search, const kisTrackJunction& junction, const kisTrackPiece* kept, uint32_t nKept, uint32_t iNode)
{
    kisTrackFootprint footprint;
    kisTrackFootprintOf(junction.m_switch, footprint);
    for(; search.m_nodes[iNode].m_parent != UINT32_MAX; iNode = search.m_nodes[iNode].m_parent)
    {
        if(!kisTrackPieceFitsWith(junction.m_switch, footprint, search.m_nodes[iNode].m_piece))
        {
            return false;
        }
    }
    for(uint32_t i = 0; i < nKept; ++i)
    {
        if(!kisTrackPieceFitsWith(junction.m_switch, footprint, kept[i]))
        {
            return false;
        }
    }
    return true;
}

//--------------------------------------------------------------------------
// The least a route through the node can cost to arrive at one of the targets, or FLT_MAX if that is a
// long way round for all of them: the way straight there, and the arcs that turn it to arrive.
//--------------------------------------------------------------------------
inline float kisTrackRouteCostToTargets(const kisTrackRouteSearch::Node& node, const kisTrackRouteTarget* targets, const float* maxCosts, uint32_t nTargets)
{
    float least = FLT_MAX;
    for(uint32_t i = 0; i < nTargets; ++i)
    {
        const kisTrackEnd& end = targets[i].m_end;
        const float distance = glm::length(kisTrackPointWorld(node.m_end.m_point) - kisTrackPointWorld(end.m_point)) / k_kisTrackUnit;
        const uint32_t nLeft = kisTrackTurnDirection(end.m_direction, 4 - (int32_t)node.m_end.m_direction);
        const uint32_t nArcs = nLeft <= 4 ? nLeft : k_kisTrackDirections - nLeft;
        const float cost = node.m_cost + distance + (float)nArcs * k_kisTrackRouteArcCost;
        if(cost <= maxCosts[i])
        {
            least = glm::min(least, cost + targets[i].m_cost);
        }
    }
    return least;
}

//--------------------------------------------------------------------------
// Replaces the route's last nReplan pieces by the cheapest that fit and join one of the targets.
// Returns false, leaving the route as it was, if there are none that are not a long way round.
//--------------------------------------------------------------------------
inline bool kisTrackRouteConnect(const kisTrackNetwork& network, kisTrackRouteSearch& search, kisTrackRoute& route,
                                 const kisTrackRouteTarget* targets, uint32_t nTargets, uint32_t nReplan)
{
    KIS_ASSERT(nTargets > 0 && nTargets <= k_kisTrackRouteMaxTargets);
    const uint32_t nKept = route.m_nPieces > nReplan ? route.m_nPieces - nReplan : 0;
    const kisVec2 point = kisTrackPointWorld(targets[0].m_end.m_point);
    kisTrackRouteSearchBegin(search, route, nKept, point);
    float maxCosts[k_kisTrackRouteMaxTargets];
    for(uint32_t i = 0; i < nTargets; ++i)
    {
        // Going round to join the side of a track, rather than its end, is seldom what was meant.
        const float distance = glm::length(kisTrackPointWorld(search.m_nodes[0].m_end.m_point) - kisTrackPointWorld(targets[i].m_end.m_point)) / k_kisTrackUnit;
        maxCosts[i] = targets[i].m_junction.m_slot == k_kisTrackInvalidPiece ? 9.0f + 2.0f * distance : 4.0f + 1.5f * distance;
    }

    const kisTrackTurn turns[3] = {kisTrackTurn::Ahead, kisTrackTurn::Left, kisTrackTurn::Right};
    for(uint32_t nVisits = 0; search.m_nHeap > 0 && nVisits < k_kisTrackRouteConnectMaxVisits; ++nVisits)
    {
        const uint32_t iNode = kisTrackRouteHeapPop(search);
        const kisTrackRouteSearch::Node node = search.m_nodes[iNode];
        for(uint32_t i = 0; i < nTargets; ++i)
        {
            const kisTrackRouteTarget& target = targets[i];
            if(!(node.m_end.m_point == target.m_end.m_point) || node.m_end.m_direction != kisTrackTurnDirection(target.m_end.m_direction, 4))
            {
                continue;
            }
            // A piece arriving at a branch need not fit the piece the switch replaces, but the switch.
            const uint32_t replaced = target.m_junction.m_slot;
            if((iNode == 0 || kisTrackRoutePieceFits(network, search, node.m_piece, route.m_pieces, nKept, node.m_parent, replaced))
               && (replaced == k_kisTrackInvalidPiece || kisTrackRouteJunctionFits(search, target.m_junction, route.m_pieces, nKept, iNode)))
            {
                kisTrackRouteTake(search, iNode, route, nKept);
                route.m_junction = target.m_junction;
                return true;
            }
        }
        if((iNode != 0 && !kisTrackRoutePieceFits(network, search, node.m_piece, route.m_pieces, nKept, node.m_parent))
           || !kisTrackRouteVisit(search, node.m_end))
        {
            continue;
        }
        if(nKept + node.m_nPieces == k_kisTrackRouteMaxPieces)
        {
            continue;
        }
        for(kisTrackTurn turn : turns)
        {
            if(search.m_nNodes == k_kisTrackRouteMaxNodes)
            {
                break;
            }
            // The priority is never more than the real cost: the first to arrive is then the cheapest.
            const uint32_t iNext = kisTrackRouteSearchAdd(search, iNode, turn, point);
            kisTrackRouteSearch::Node& next = search.m_nodes[iNext];
            next.m_priority = kisTrackRouteCostToTargets(next, targets, maxCosts, nTargets);
            if(next.m_priority < FLT_MAX)
            {
                kisTrackRouteHeapPush(search, iNext);
            }
            else
            {
                --search.m_nNodes;
            }
        }
    }
    return false;
}

//--------------------------------------------------------------------------
// The same, replacing few pieces if that is enough, and more if not.
//--------------------------------------------------------------------------
inline bool kisTrackRouteConnectAny(const kisTrackNetwork& network, kisTrackRouteSearch& search, kisTrackRoute& route, const kisTrackRouteTarget* targets, uint32_t nTargets)
{
    return nTargets > 0
        && (kisTrackRouteConnect(network, search, route, targets, nTargets, k_kisTrackRouteConnectPieces)
            || kisTrackRouteConnect(network, search, route, targets, nTargets, k_kisTrackRouteConnectMorePieces));
}

//--------------------------------------------------------------------------
// How far the point is from the nearest line of a piece.
//--------------------------------------------------------------------------
inline float kisTrackPieceDistance(const kisTrackPiece& piece, kisVec2 point)
{
    float nearest = FLT_MAX;
    for(uint32_t iLine = 0; iLine < kisTrackPieceLineCount(piece.m_type); ++iLine)
    {
        const float length = kisTrackPieceLineLength(piece, iLine);
        const uint32_t nSteps = (uint32_t)ceilf(length / k_kisTrackSampleStep);
        for(uint32_t i = 0; i <= nSteps; ++i)
        {
            const kisVec2 onLine = kisTrackPieceLocalToWorld(piece, kisTrackPieceLinePoint(piece, iLine, length * (float)i / (float)nSteps));
            nearest = glm::min(nearest, glm::length(onLine - point));
        }
    }
    return nearest;
}

//--------------------------------------------------------------------------
// The switches the route may end in, for the pointer at the point: those that fit in the place of the
// straights and arcs about it, if it is on one of them. Returns how many, and how far the nearest of
// these pieces is and which it is.
//--------------------------------------------------------------------------
inline uint32_t kisTrackRouteJunctionTargets(const kisTrackNetwork& network, kisVec2 point, kisTrackRouteTarget targets_out[k_kisTrackRouteMaxTargets],
                                             uint32_t& nearestSlot_out, float& nearest_out)
{
    nearestSlot_out = k_kisTrackInvalidPiece;
    nearest_out = k_kisTrackRouteJunctionDistance;
    uint32_t n = 0;
    for(uint32_t iSlot = 0; iSlot < network.m_slots.num(); ++iSlot)
    {
        if(!network.m_slots[iSlot].m_bActive)
        {
            continue;
        }
        kisTrackJunction junctions[k_kisTrackPieceMaxJunctions];
        const uint32_t nJunctions = kisTrackNetworkJunctions(network, iSlot, junctions);
        const float distance = nJunctions > 0 ? kisTrackPieceDistance(network.m_slots[iSlot].m_piece, point) : FLT_MAX;
        if(distance >= k_kisTrackRouteJunctionReach)
        {
            continue;
        }
        if(distance < nearest_out)
        {
            nearest_out = distance;
            nearestSlot_out = iSlot;
        }
        for(uint32_t i = 0; i < nJunctions && n < k_kisTrackRouteMaxTargets; ++i)
        {
            if(kisTrackNetworkCanAdd(network, junctions[i].m_switch, iSlot))
            {
                targets_out[n].m_end = junctions[i].m_branch;
                targets_out[n].m_junction = junctions[i];
                targets_out[n].m_cost = k_kisTrackRouteJunctionOffWeight * distance / k_kisTrackUnit;
                ++n;
            }
        }
    }
    return nearestSlot_out == k_kisTrackInvalidPiece ? 0 : n;
}

//--------------------------------------------------------------------------
// Takes the route to where the pointer now is. It follows the way the pointer went: only its last pieces
// are laid afresh, and going back along it takes them up. Near an open end (the network's, or its own
// start if it is free) it joins it if it can; on a straight or an arc of the network, it joins that by
// a switch in its place (m_junction).
//--------------------------------------------------------------------------
inline void kisTrackRouteUpdate(const kisTrackNetwork& network, kisTrackRouteSearch& search, kisTrackRoute& route, kisVec2 point)
{
    for(uint32_t i = 0; i < network.m_slots.num(); ++i)
    {
        if(network.m_slots[i].m_bActive)
        {
            kisTrackFootprint footprint;
            kisTrackFootprintOf(network.m_slots[i].m_piece, footprint);
            search.m_centres[i] = footprint.m_centre;
            search.m_radii[i] = footprint.m_radius;
        }
    }

    // Back along the route, to the end nearest the pointer of its last ones.
    route.m_junction = kisTrackJunction();
    uint32_t nBack = route.m_nPieces;
    float nearestEnd = FLT_MAX;
    for(uint32_t i = 0; i <= k_kisTrackRouteBackPieces && i <= route.m_nPieces; ++i)
    {
        const float distance = glm::length(kisTrackPointWorld(kisTrackRouteEnd(route, route.m_nPieces - i).m_point) - point);
        if(distance < nearestEnd)
        {
            nearestEnd = distance;
            nBack = route.m_nPieces - i;
        }
    }
    route.m_nPieces = nBack;

    // A free route heads for the pointer until it is under way.
    const kisVec2 fromStart = point - kisTrackPointWorld(kisGridCellPoint(route.m_startCell));
    if(route.m_bFree && route.m_nPieces <= k_kisTrackRouteReplanPieces && glm::length(fromStart) < 2.0f * k_kisTrackUnit)
    {
        route.m_start.m_direction = kisTrackTurnDirection(0, (int32_t)floorf(atan2f(-fromStart.x, fromStart.y) / (float)(k_kisPI / 4.0) + 0.5f));
        route.m_start.m_point = kisTrackCellStart(route.m_startCell, route.m_start.m_direction);
        route.m_nPieces = 0;
    }

    const uint32_t nKept = route.m_nPieces > k_kisTrackRouteReplanPieces ? route.m_nPieces - k_kisTrackRouteReplanPieces : 0;
    kisTrackRouteReach(network, search, route, nKept, point);

    const uint32_t k_maxEnds = 65;
    kisTrackEnd ends[k_maxEnds];
    uint32_t nEnds = kisTrackNetworkOpenEnds(network, ends, k_maxEnds - 1);
    if(route.m_bFree && route.m_nPieces > 4)
    {
        ends[nEnds].m_point = route.m_start.m_point;
        ends[nEnds++].m_direction = kisTrackTurnDirection(route.m_start.m_direction, 4);
    }
    uint32_t target = UINT32_MAX;
    float nearest = k_kisTrackRouteSnapDistance;
    for(uint32_t i = 0; i < nEnds; ++i)
    {
        const float d = glm::length(kisTrackPointWorld(ends[i].m_point) - point);
        const bool bStart = ends[i].m_point == route.m_start.m_point && ends[i].m_direction == route.m_start.m_direction;
        if(d < nearest && !bStart)
        {
            nearest = d;
            target = i;
        }
    }
    kisTrackRouteTarget openEnd;
    const uint32_t nOpenEnds = target != UINT32_MAX ? 1 : 0;
    if(nOpenEnds > 0)
    {
        openEnd.m_end = ends[target];
    }

    // On track, but also near an open end of other track a little further: the track first.
    kisTrackRouteTarget junctions[k_kisTrackRouteMaxTargets];
    uint32_t trackSlot;
    float trackDistance;
    const uint32_t nJunctions = kisTrackRouteJunctionTargets(network, point, junctions, trackSlot, trackDistance);
    bool bTrackFirst = nJunctions > 0 && trackDistance < nearest;
    if(bTrackFirst && nOpenEnds > 0)
    {
        kisTrackEnd trackEnds[k_kisTrackPieceMaxEnds];
        const uint32_t nTrackEnds = kisTrackPieceEnds(network.m_slots[trackSlot].m_piece, trackEnds);
        for(uint32_t i = 0; i < nTrackEnds; ++i)
        {
            bTrackFirst = bTrackFirst && !(trackEnds[i].m_point == openEnd.m_end.m_point);
        }
    }
    if(bTrackFirst && kisTrackRouteConnectAny(network, search, route, junctions, nJunctions))
    {
        return;
    }
    if(!kisTrackRouteConnectAny(network, search, route, &openEnd, nOpenEnds) && !bTrackFirst)
    {
        kisTrackRouteConnectAny(network, search, route, junctions, nJunctions);
    }
}
