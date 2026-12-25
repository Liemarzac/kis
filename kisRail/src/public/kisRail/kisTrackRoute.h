#pragma once

#include <kisRail/kisTrackNetwork.h>

#include <cstring>

const uint32_t k_kisTrackRouteMaxPieces = 64;
const uint32_t k_kisTrackRouteReplanPieces = 4;             // At the route's end, laid afresh each time the pointer moves.
const uint32_t k_kisTrackRouteConnectPieces = 5;            // The same, to join an open end,
const uint32_t k_kisTrackRouteConnectMorePieces = 10;       // or if that cannot be done.
const uint32_t k_kisTrackRouteBackPieces = 6;               // Fewer than a full turn, or closing a loop would take it up.
const float k_kisTrackRouteGrabDistance = 1.25f * k_kisTrackUnit;   // From the pointer to the open end a route starts from.
const float k_kisTrackRouteSnapDistance = 0.9f * k_kisTrackUnit;    // From the pointer to an open end the route then joins.

// The cost of a route, in units: its length, more for each arc, times k_kisTrackRouteLengthWeight,
// plus the square of the distance left to the pointer: a little way off is better than a bend.
const float k_kisTrackRouteArcCost = 0.6f;
const float k_kisTrackRouteLengthWeight = 0.15f;

const uint32_t k_kisTrackRouteMaxNodes = 4096;
const uint32_t k_kisTrackRouteMaxVisits = 1200;             // Bounds the time a search can take.
const uint32_t k_kisTrackRouteVisitedSize = 4096;           // A power of two, above twice the visits.

//--------------------------------------------------------------------------
// Track being drawn with the pointer: the pieces, not in the network yet, joined end to end from
// m_start. It starts from an open end of the network, or free on the ground, its other end then open too.
//--------------------------------------------------------------------------
struct kisTrackRoute
{
    kisTrackEnd m_start;
    bool m_bFree = false;
    kisTrackPiece m_pieces[k_kisTrackRouteMaxPieces];
    uint32_t m_nPieces = 0;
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
// free from the centre of the ground's cell if there is no track there. Returns false if it cannot start.
//--------------------------------------------------------------------------
inline bool kisTrackRouteBegin(const kisTrackNetwork& network, kisVec2 point, kisTrackRoute& route_out)
{
    route_out.m_nPieces = 0;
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
    route_out.m_start.m_point = kisGridCellPoint(kisGridCellAt(point));
    route_out.m_start.m_direction = 0;
    return kisTrackNetworkPieceNear(network, point, k_kisTrackClearance) == k_kisTrackInvalidPiece;
}

//--------------------------------------------------------------------------
// Whether a piece can go in the network (as kisTrackNetworkCanAdd) with the route's first nKept pieces
// and those leading to the search's node. The last of these, which it joins, is not checked.
//--------------------------------------------------------------------------
inline bool kisTrackRoutePieceFits(const kisTrackNetwork& network, const kisTrackRouteSearch& search, const kisTrackPiece& piece,
                                   const kisTrackPiece* kept, uint32_t nKept, uint32_t iNode)
{
    kisTrackFootprint footprint;
    kisTrackFootprintOf(piece, footprint);
    for(uint32_t i = 0; i < network.m_slots.num(); ++i)
    {
        if(network.m_slots[i].m_bActive
           && glm::length(search.m_centres[i] - footprint.m_centre) < search.m_radii[i] + footprint.m_radius + k_kisTrackClearance
           && !kisTrackPieceFitsWith(piece, footprint, network.m_slots[i].m_piece))
        {
            return false;
        }
    }

    // The route's own pieces are straights and arcs, about a unit long.
    const float near = k_kisTrackUnit * 1.05f + k_kisTrackClearance;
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
// The search's heap of nodes to visit, the most promising first. It leans towards the pointer, to get
// there soon; worse nodes are then skipped.
//--------------------------------------------------------------------------
inline float kisTrackRoutePriority(const kisTrackRouteSearch& search, uint32_t iNode)
{
    return search.m_nodes[iNode].m_cost + 1.5f * search.m_nodes[iNode].m_distance;
}

inline void kisTrackRouteHeapPush(kisTrackRouteSearch& search, uint32_t iNode)
{
    const float priority = kisTrackRoutePriority(search, iNode);
    uint32_t i = search.m_nHeap++;
    while(i > 0 && kisTrackRoutePriority(search, search.m_heap[(i - 1) / 2]) > priority)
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
    const float priority = kisTrackRoutePriority(search, last);
    uint32_t i = 0;
    while(2 * i + 1 < search.m_nHeap)
    {
        uint32_t child = 2 * i + 1;
        if(child + 1 < search.m_nHeap && kisTrackRoutePriority(search, search.m_heap[child + 1]) < kisTrackRoutePriority(search, search.m_heap[child]))
        {
            ++child;
        }
        if(kisTrackRoutePriority(search, search.m_heap[child]) >= priority)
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
// Marks a track end visited; returns false if one within about a quarter of a unit of it, heading the
// same way, already was.
//--------------------------------------------------------------------------
inline bool kisTrackRouteVisit(kisTrackRouteSearch& search, const kisTrackEnd& end)
{
    const kisVec2 point = kisTrackPointWorld(end.m_point) * (4.0f / k_kisTrackUnit);
    const uint32_t x = (uint32_t)((int32_t)floorf(point.x + 0.5f) + 0x2000) & 0x3FFF;
    const uint32_t y = (uint32_t)((int32_t)floorf(point.y + 0.5f) + 0x2000) & 0x3FFF;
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
// Replaces the route's pieces after the first nKept by those that get nearest the point for the least
// track, going round what is in the way.
//--------------------------------------------------------------------------
inline void kisTrackRouteReach(const kisTrackNetwork& network, kisTrackRouteSearch& search, kisTrackRoute& route, uint32_t nKept, kisVec2 point)
{
    memset(search.m_visited, 0, sizeof(search.m_visited));
    search.m_nHeap = 0;
    search.m_nNodes = 1;
    kisTrackRouteSearch::Node& root = search.m_nodes[0];
    root = kisTrackRouteSearch::Node();
    root.m_end = kisTrackRouteEnd(route, nKept);
    root.m_distance = glm::length(kisTrackPointWorld(root.m_end.m_point) - point) / k_kisTrackUnit;
    kisTrackRouteHeapPush(search, 0);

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
            kisTrackRouteSearch::Node& next = search.m_nodes[search.m_nNodes];
            next.m_piece = kisTrackContinue(node.m_end, turn, next.m_end);
            next.m_parent = iNode;
            next.m_nPieces = node.m_nPieces + 1;
            next.m_cost = node.m_cost + kisTrackPieceLength(next.m_piece.m_type) / k_kisTrackUnit + (turn == kisTrackTurn::Ahead ? 0.0f : k_kisTrackRouteArcCost);
            next.m_distance = glm::length(kisTrackPointWorld(next.m_end.m_point) - point) / k_kisTrackUnit;
            kisTrackRouteHeapPush(search, search.m_nNodes++);
        }
    }

    route.m_nPieces = nKept + search.m_nodes[best].m_nPieces;
    for(uint32_t i = route.m_nPieces; i > nKept; --i)
    {
        route.m_pieces[i - 1] = search.m_nodes[best].m_piece;
        best = search.m_nodes[best].m_parent;
    }
}

//--------------------------------------------------------------------------
// A way to join two track ends exactly: the turns, one bit per arc (1 left), and how many straights go
// in each direction, put where the track first heads that way, where it last does, or shared out.
//--------------------------------------------------------------------------
struct kisTrackRouteLink
{
    uint32_t m_nKept = 0;
    uint32_t m_turns = 0;
    uint32_t m_nArcs = 0;
    int32_t m_nStraights[k_kisTrackDirections] = {};
    uint32_t m_spread = 0;
    float m_cost = FLT_MAX;
};

const uint32_t k_kisTrackRouteLinkMaxArcs = 8;
const uint32_t k_kisTrackRouteMaxLinks = 48;

//--------------------------------------------------------------------------
// The straights that with the arcs of the turns lead from one end to the other: as every point is a
// whole number of steps in each of the 4 axes, there is one shortest answer. Returns false if the arcs
// never head a way the straights need, or do not end up facing the target.
//--------------------------------------------------------------------------
inline bool kisTrackRouteSolveLink(const kisTrackEnd& from, const kisTrackEnd& target, kisTrackRouteLink& link)
{
    kisTrackPoint offset = target.m_point - from.m_point;
    uint8_t direction = from.m_direction;
    uint32_t headed = 1u << direction;
    for(uint32_t i = 0; i < link.m_nArcs; ++i)
    {
        const bool bLeft = ((link.m_turns >> i) & 1) != 0;
        offset = offset - kisTrackArcChord(direction, bLeft);
        direction = kisTrackTurnDirection(direction, bLeft ? 1 : -1);
        headed |= 1u << direction;
    }
    if(direction != kisTrackTurnDirection(target.m_direction, 4) || ((offset.m_x.m_b + offset.m_y.m_b) & 1) != 0)
    {
        return false;
    }
    // Along north, north-west, west and south-west; negative the opposite way.
    const int32_t steps[4] = {offset.m_y.m_a, (offset.m_y.m_b - offset.m_x.m_b) / 2, -offset.m_x.m_a, -(offset.m_x.m_b + offset.m_y.m_b) / 2};
    for(uint32_t i = 0; i < 4; ++i)
    {
        link.m_nStraights[i] = steps[i] > 0 ? steps[i] : 0;
        link.m_nStraights[i + 4] = steps[i] < 0 ? -steps[i] : 0;
        if((steps[i] > 0 && (headed & (1u << i)) == 0) || (steps[i] < 0 && (headed & (1u << (i + 4))) == 0))
        {
            return false;
        }
    }
    return true;
}

//--------------------------------------------------------------------------
// Lays the link after the route's first m_nKept pieces, if every piece fits.
//--------------------------------------------------------------------------
inline bool kisTrackRouteLayLink(const kisTrackNetwork& network, const kisTrackRouteSearch& search, const kisTrackRouteLink& link, kisTrackRoute& route)
{
    kisTrackEnd end = kisTrackRouteEnd(route, link.m_nKept);
    uint32_t nVisitsLeft[k_kisTrackDirections] = {};
    uint8_t direction = end.m_direction;
    ++nVisitsLeft[direction];
    for(uint32_t i = 0; i < link.m_nArcs; ++i)
    {
        direction = kisTrackTurnDirection(direction, ((link.m_turns >> i) & 1) != 0 ? 1 : -1);
        ++nVisitsLeft[direction];
    }
    int32_t nLeft[k_kisTrackDirections];
    memcpy(nLeft, link.m_nStraights, sizeof(nLeft));

    uint32_t n = link.m_nKept;
    for(uint32_t i = 0; i <= link.m_nArcs; ++i)
    {
        const uint8_t d = end.m_direction;
        const int32_t nVisits = (int32_t)nVisitsLeft[d]--;
        const int32_t nHere = link.m_spread == 0 ? nLeft[d] : link.m_spread == 1 ? (nVisits == 1 ? nLeft[d] : 0) : (nLeft[d] + nVisits - 1) / nVisits;
        nLeft[d] -= nHere;
        const int32_t nPieces = nHere + (i < link.m_nArcs ? 1 : 0);
        for(int32_t j = 0; j < nPieces; ++j)
        {
            const kisTrackTurn turn = j < nHere ? kisTrackTurn::Ahead : ((link.m_turns >> i) & 1) != 0 ? kisTrackTurn::Left : kisTrackTurn::Right;
            const kisTrackPiece piece = kisTrackContinue(end, turn, end);
            if(n == k_kisTrackRouteMaxPieces || !kisTrackRoutePieceFits(network, search, piece, route.m_pieces, n, UINT32_MAX))
            {
                return false;
            }
            route.m_pieces[n++] = piece;
        }
    }
    route.m_nPieces = n;
    return true;
}

//--------------------------------------------------------------------------
// Replaces the route's last pieces so that it joins the target, an open end, exactly: of the ways from
// its end and those of its last nReplan pieces, the cheapest that fits. Returns false, leaving the route
// as it was, if there is none that is not a long way round.
//--------------------------------------------------------------------------
inline bool kisTrackRouteConnect(const kisTrackNetwork& network, const kisTrackRouteSearch& search, kisTrackRoute& route, const kisTrackEnd& target, uint32_t nReplan)
{
    kisTrackRouteLink links[k_kisTrackRouteMaxLinks];
    uint32_t nLinks = 0;
    const uint32_t first = route.m_nPieces > nReplan ? route.m_nPieces - nReplan : 0;
    float keptCost = 0.0f;
    for(uint32_t nKept = first; nKept <= route.m_nPieces; ++nKept)
    {
        const kisTrackEnd from = kisTrackRouteEnd(route, nKept);
        const float maxLength = 6.5f + 2.0f * glm::length(kisTrackPointWorld(from.m_point) - kisTrackPointWorld(target.m_point)) / k_kisTrackUnit;
        for(uint32_t nArcs = 0; nArcs <= k_kisTrackRouteLinkMaxArcs; ++nArcs)
        {
            for(uint32_t turns = 0; turns < (1u << nArcs); ++turns)
            {
                kisTrackRouteLink link;
                link.m_nKept = nKept;
                link.m_turns = turns;
                link.m_nArcs = nArcs;
                if(!kisTrackRouteSolveLink(from, target, link))
                {
                    continue;
                }
                float length = (float)nArcs * (float)(k_kisPI / 4.0);
                for(int32_t nStraights : link.m_nStraights)
                {
                    length += (float)nStraights;
                }
                link.m_cost = keptCost + length + (float)nArcs * k_kisTrackRouteArcCost;
                if(length == 0.0f || length > maxLength || (nLinks == k_kisTrackRouteMaxLinks && link.m_cost >= links[nLinks - 1].m_cost))
                {
                    continue;
                }
                for(link.m_spread = 0; link.m_spread < 3; ++link.m_spread)
                {
                    uint32_t i = nLinks < k_kisTrackRouteMaxLinks ? nLinks++ : nLinks - 1;
                    for(; i > 0 && links[i - 1].m_cost > link.m_cost; --i)
                    {
                        links[i] = links[i - 1];
                    }
                    links[i] = link;
                }
            }
        }
        if(nKept < route.m_nPieces)
        {
            const kisTrackPieceType type = route.m_pieces[nKept].m_type;
            keptCost += kisTrackPieceLength(type) / k_kisTrackUnit + (type == kisTrackPieceType::Straight ? 0.0f : k_kisTrackRouteArcCost);
        }
    }

    for(uint32_t i = 0; i < nLinks; ++i)
    {
        kisTrackRoute linked = route;
        if(kisTrackRouteLayLink(network, search, links[i], linked))
        {
            route = linked;
            return true;
        }
    }
    return false;
}

//--------------------------------------------------------------------------
// Takes the route to where the pointer now is. It follows the way the pointer went: only its last pieces
// are laid afresh, and going back along it takes them up. Near an open end (the network's, or its own
// start if it is free) it joins it if it can.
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
    const kisVec2 fromStart = point - kisTrackPointWorld(route.m_start.m_point);
    if(route.m_bFree && route.m_nPieces <= k_kisTrackRouteReplanPieces && glm::length(fromStart) < 2.0f * k_kisTrackUnit)
    {
        route.m_start.m_direction = kisTrackTurnDirection(0, (int32_t)floorf(atan2f(-fromStart.x, fromStart.y) / (float)(k_kisPI / 4.0) + 0.5f));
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
    if(target != UINT32_MAX && !kisTrackRouteConnect(network, search, route, ends[target], k_kisTrackRouteConnectPieces))
    {
        kisTrackRouteConnect(network, search, route, ends[target], k_kisTrackRouteConnectMorePieces);
    }
}
