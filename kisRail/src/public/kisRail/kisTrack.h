#pragma once

#include <kisCore/kisCore.h>
#include <kisCore/kisMath.h>

#include <cmath>

//--------------------------------------------------------------------------
// Track is laid like a wooden toy set, its pieces joined end to end, on the ground's grid of square cells
// (k_kisTrackUnit wide, cell (0, 0) centred on the origin). Track runs in one of 8 directions: direction d
// heads d * 45 degrees anticlockwise from +Y (0 north, 1 north-west, 2 west, ... 6 east, 7 north-east).
//
// Every piece but a station crosses exactly one cell:
// - Straight: from the middle of a side to the middle of the opposite side; laid in a diagonal
//   direction, from a corner to the opposite corner, so sqrt(2) times as long;
// - ArcLeft: turns 45 degrees left, from the middle of a side to a far corner, or from a corner to the
//   middle of a far side; ArcRight is its mirror image;
// - SwitchLeft: a straight and an ArcLeft from the same origin; SwitchRight with an ArcRight;
// - Station1 to Station4: a station with 1 to 4 parallel tracks, each with its own two ends (see
//   kisStationTrackStart).
// So wherever track leads, a straight along the grid runs through the middle of its cell, and parallel
// ones are whole cells apart (kisTrackEndIsOnGrid).
//
// The pieces, built by data/track/make_track.py and data/station/make_station.py with the same
// dimensions, all start at their origin heading +Y in their own frame. One laid in a diagonal direction
// has other dimensions than one laid along the grid, and its own model (kisTrackPieceIsDiagonal).
//--------------------------------------------------------------------------
enum class kisTrackPieceType : uint8_t
{
    Straight,
    ArcLeft,
    ArcRight,
    SwitchLeft,
    SwitchRight,
    Station1,
    Station2,
    Station3,
    Station4,
    Count
};

const float k_kisTrackUnit = 20.0f;                 // A cell of the ground's grid, and a straight's length along it.
const float k_kisTrackHalfUnit = 0.5f * k_kisTrackUnit;     // A step of kisTrackPoint.
const float k_kisTrackBedWidth = 0.5f * k_kisTrackUnit;     // The track is chunky, like a toy's: half a cell wide.
const float k_kisTrackGauge = 4.0f;                 // A toy's, wider than a real track's in proportion.
const float k_kisTrackRailTopZ = 1.29f;             // Above the ground, where the wheels run.
const uint32_t k_kisTrackDirections = 8;
const uint32_t k_kisTrackPieceMaxEnds = 8;          // A station with 4 tracks.
const int32_t k_kisStationUnits = 3;                // A station's length, in straights,
const int32_t k_kisStationDiagonalUnits = 2;        // and laid diagonally, where they are longer.
const uint32_t k_kisStationMaxPlatformTracks = 4;

// An arc: tangent to the line through the middle of a side at that side, it reaches the cell's diagonal
// a little before the corner; a short straight goes on to the corner.
const float k_kisTrackArcRadius = k_kisTrackHalfUnit * (1.0f + (float)M_SQRT2);
const float k_kisTrackArcLead = k_kisTrackHalfUnit * ((float)M_SQRT2 - 1.0f);

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
inline bool kisTrackPieceIsSwitch(kisTrackPieceType type)
{
    return type == kisTrackPieceType::SwitchLeft || type == kisTrackPieceType::SwitchRight;
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
inline bool kisTrackPieceIsStation(kisTrackPieceType type)
{
    return type >= kisTrackPieceType::Station1 && type <= kisTrackPieceType::Station4;
}

//--------------------------------------------------------------------------
// The number of tracks of a station piece, 0 for other pieces.
//--------------------------------------------------------------------------
inline uint32_t kisStationPlatformTracks(kisTrackPieceType type)
{
    return kisTrackPieceIsStation(type) ? (uint32_t)type - (uint32_t)kisTrackPieceType::Station1 + 1 : 0;
}

//--------------------------------------------------------------------------
// The station piece with that many tracks, 1 to 4.
//--------------------------------------------------------------------------
inline kisTrackPieceType kisStationPieceType(uint32_t nPlatformTracks)
{
    KIS_ASSERT(nPlatformTracks >= 1 && nPlatformTracks <= k_kisStationMaxPlatformTracks);
    return (kisTrackPieceType)((uint32_t)kisTrackPieceType::Station1 + nPlatformTracks - 1);
}

//--------------------------------------------------------------------------
// Where piece ends can be, exactly: in half cells from the origin, the centre of cell (0, 0). A point
// with one odd coordinate is the middle of a cell's side, one with two is a corner.
//--------------------------------------------------------------------------
struct kisTrackPoint
{
    int32_t m_x = 0;
    int32_t m_y = 0;

    bool operator==(const kisTrackPoint& other) const { return m_x == other.m_x && m_y == other.m_y; }
    kisTrackPoint operator+(const kisTrackPoint& other) const { return kisTrackPoint{m_x + other.m_x, m_y + other.m_y}; }
    kisTrackPoint operator-(const kisTrackPoint& other) const { return kisTrackPoint{m_x - other.m_x, m_y - other.m_y}; }
    kisTrackPoint operator*(int32_t n) const { return kisTrackPoint{m_x * n, m_y * n}; }
};

//--------------------------------------------------------------------------
// Where a track point is on the ground, in metres.
//--------------------------------------------------------------------------
inline kisVec2 kisTrackPointWorld(const kisTrackPoint& point)
{
    return kisVec2((float)point.m_x, (float)point.m_y) * k_kisTrackHalfUnit;
}

//--------------------------------------------------------------------------
// A cell of the ground's grid.
//--------------------------------------------------------------------------
struct kisGridCell
{
    int32_t m_x = 0;
    int32_t m_y = 0;

    bool operator==(const kisGridCell& other) const { return m_x == other.m_x && m_y == other.m_y; }
};

//--------------------------------------------------------------------------
// The cell a point of the ground is in.
//--------------------------------------------------------------------------
inline kisGridCell kisGridCellAt(kisVec2 point)
{
    return kisGridCell{(int32_t)floorf(point.x / k_kisTrackUnit + 0.5f), (int32_t)floorf(point.y / k_kisTrackUnit + 0.5f)};
}

//--------------------------------------------------------------------------
// The track point at a cell's centre.
//--------------------------------------------------------------------------
inline kisTrackPoint kisGridCellPoint(kisGridCell cell)
{
    return kisTrackPoint{2 * cell.m_x, 2 * cell.m_y};
}

//--------------------------------------------------------------------------
// Where track goes on from: a point, and the direction of travel (0 to 7).
//--------------------------------------------------------------------------
struct kisTrackEnd
{
    kisTrackPoint m_point;
    uint8_t m_direction = 0;
};

//--------------------------------------------------------------------------
// A piece: its type, where its own origin goes, and which direction its +Y points to.
//--------------------------------------------------------------------------
struct kisTrackPiece
{
    kisTrackPieceType m_type = kisTrackPieceType::Straight;
    kisTrackPoint m_origin;
    uint8_t m_direction = 0;
};

//--------------------------------------------------------------------------
// Which way the track goes on from a track end.
//--------------------------------------------------------------------------
enum class kisTrackTurn : uint8_t
{
    Ahead,
    Left,
    Right
};

//--------------------------------------------------------------------------
// The direction turned by a number of 45 degree steps, anticlockwise if positive.
//--------------------------------------------------------------------------
inline uint8_t kisTrackTurnDirection(uint8_t direction, int32_t steps)
{
    const int32_t n = (int32_t)k_kisTrackDirections;
    return (uint8_t)((((int32_t)direction + steps) % n + n) % n);
}

//--------------------------------------------------------------------------
// Whether a direction is a diagonal of the grid.
//--------------------------------------------------------------------------
inline bool kisTrackDirectionIsDiagonal(uint8_t direction)
{
    return (direction & 1) != 0;
}

//--------------------------------------------------------------------------
// Half a cell's travel in the direction: from a cell's centre to its side's middle, or to its corner.
//--------------------------------------------------------------------------
inline kisTrackPoint kisTrackDirectionHalfStep(uint8_t direction)
{
    static const kisTrackPoint s_steps[k_kisTrackDirections] = {
        {0, 1},         // North.
        {-1, 1},        // North-west.
        {-1, 0},        // West.
        {-1, -1},       // South-west.
        {0, -1},        // South.
        {1, -1},        // South-east.
        {1, 0},         // East.
        {1, 1},         // North-east.
    };
    return s_steps[direction % k_kisTrackDirections];
}

//--------------------------------------------------------------------------
// A straight's travel in the direction: across a cell.
//--------------------------------------------------------------------------
inline kisTrackPoint kisTrackDirectionStep(uint8_t direction)
{
    return kisTrackDirectionHalfStep(direction) * 2;
}

//--------------------------------------------------------------------------
// Where a piece crossing the cell in the direction starts: a side's middle, or a corner.
//--------------------------------------------------------------------------
inline kisTrackPoint kisTrackCellStart(kisGridCell cell, uint8_t direction)
{
    return kisGridCellPoint(cell) - kisTrackDirectionHalfStep(direction);
}

//--------------------------------------------------------------------------
// Whether track at the end is where the grid has it: along the grid, crossing the middle of a cell's
// side; on a diagonal, at a corner. Pieces joined to an end on the grid have all their ends on it.
//--------------------------------------------------------------------------
inline bool kisTrackEndIsOnGrid(const kisTrackEnd& end)
{
    const kisTrackPoint half = kisTrackDirectionHalfStep(end.m_direction);
    return ((end.m_point.m_x - half.m_x) & 1) == 0 && ((end.m_point.m_y - half.m_y) & 1) == 0;
}

//--------------------------------------------------------------------------
// The angle of a direction, in radians anticlockwise from +Y: the yaw of a piece laid in it.
//--------------------------------------------------------------------------
inline float kisTrackDirectionAngle(uint8_t direction)
{
    return (float)(direction % k_kisTrackDirections) * (float)(k_kisPI / 4.0);
}

//--------------------------------------------------------------------------
// The offset from an arc's start to its end, heading direction: to the cell's centre, then out of it the
// way the arc turned.
//--------------------------------------------------------------------------
inline kisTrackPoint kisTrackArcChord(uint8_t direction, bool bLeft)
{
    return kisTrackDirectionHalfStep(direction) + kisTrackDirectionHalfStep(kisTrackTurnDirection(direction, bLeft ? 1 : -1));
}

//--------------------------------------------------------------------------
// The offsets from a station's origin to its track's start and end, the station heading direction. Its
// tracks are side by side, each a straight's length to the left of the last: a cell apart along the
// grid. A switch's arc and an arc back lead to the next one; on a diagonal, with a straight between them.
//--------------------------------------------------------------------------
inline kisTrackPoint kisStationTrackStart(uint8_t direction, uint32_t iTrack)
{
    return kisTrackDirectionStep(kisTrackTurnDirection(direction, 2)) * (int32_t)iTrack;
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
inline kisTrackPoint kisStationTrackEnd(uint8_t direction, uint32_t iTrack)
{
    const int32_t nUnits = kisTrackDirectionIsDiagonal(direction) ? k_kisStationDiagonalUnits : k_kisStationUnits;
    return kisStationTrackStart(direction, iTrack) + kisTrackDirectionStep(direction) * nUnits;
}

//--------------------------------------------------------------------------
// A piece's ends, each with the direction out of the piece, exactly. Returns how many:
// - Straight and arcs: [0] at the origin, [1] at the far end;
// - switches: [0] at the origin, [1] at the straight's end, [2] at the arc's end;
// - stations: [2 i] at track i's start, [2 i + 1] at its end.
//--------------------------------------------------------------------------
inline uint32_t kisTrackPieceEnds(const kisTrackPiece& piece, kisTrackEnd ends_out[k_kisTrackPieceMaxEnds])
{
    const uint8_t d = piece.m_direction;
    const uint8_t back = kisTrackTurnDirection(d, 4);
    ends_out[0].m_point = piece.m_origin;
    ends_out[0].m_direction = back;
    switch(piece.m_type)
    {
        case kisTrackPieceType::Straight:
            ends_out[1].m_point = piece.m_origin + kisTrackDirectionStep(d);
            ends_out[1].m_direction = d;
            return 2;
        case kisTrackPieceType::ArcLeft:
        case kisTrackPieceType::ArcRight:
        {
            const bool bLeft = piece.m_type == kisTrackPieceType::ArcLeft;
            ends_out[1].m_point = piece.m_origin + kisTrackArcChord(d, bLeft);
            ends_out[1].m_direction = kisTrackTurnDirection(d, bLeft ? 1 : -1);
            return 2;
        }
        case kisTrackPieceType::SwitchLeft:
        case kisTrackPieceType::SwitchRight:
        {
            const bool bLeft = piece.m_type == kisTrackPieceType::SwitchLeft;
            ends_out[1].m_point = piece.m_origin + kisTrackDirectionStep(d);
            ends_out[1].m_direction = d;
            ends_out[2].m_point = piece.m_origin + kisTrackArcChord(d, bLeft);
            ends_out[2].m_direction = kisTrackTurnDirection(d, bLeft ? 1 : -1);
            return 3;
        }
        default:
        {
            KIS_ASSERT(kisTrackPieceIsStation(piece.m_type));
            const uint32_t nTracks = kisStationPlatformTracks(piece.m_type);
            for(uint32_t i = 0; i < nTracks; ++i)
            {
                ends_out[2 * i].m_point = piece.m_origin + kisStationTrackStart(d, i);
                ends_out[2 * i].m_direction = back;
                ends_out[2 * i + 1].m_point = piece.m_origin + kisStationTrackEnd(d, i);
                ends_out[2 * i + 1].m_direction = d;
            }
            return 2 * nTracks;
        }
    }
}

//--------------------------------------------------------------------------
// The track end at a piece's far end: for a switch, its straight's; for a station, its first track's.
//--------------------------------------------------------------------------
inline kisTrackEnd kisTrackPieceFarEnd(const kisTrackPiece& piece)
{
    kisTrackEnd ends[k_kisTrackPieceMaxEnds];
    kisTrackPieceEnds(piece, ends);
    return ends[1];
}

//--------------------------------------------------------------------------
// The piece of a type placed so that its end iEnd joins an open track end (heading out of the track
// there): turned so the two face each other, and moved so they meet.
//--------------------------------------------------------------------------
inline kisTrackPiece kisTrackPieceJoining(kisTrackPieceType type, uint32_t iEnd, const kisTrackEnd& openEnd)
{
    kisTrackPiece piece;
    piece.m_type = type;
    const uint8_t facing = kisTrackTurnDirection(openEnd.m_direction, 4);
    for(uint8_t d = 0; d < k_kisTrackDirections; ++d)
    {
        piece.m_direction = d;
        piece.m_origin = kisTrackPoint();
        kisTrackEnd ends[k_kisTrackPieceMaxEnds];
        const uint32_t nEnds = kisTrackPieceEnds(piece, ends);
        KIS_ASSERT(iEnd < nEnds);
        if(ends[iEnd].m_direction == facing)
        {
            piece.m_origin = openEnd.m_point - ends[iEnd].m_point;
            return piece;
        }
    }
    KIS_ASSERT(false);
    return piece;
}

//--------------------------------------------------------------------------
// The piece going on from a track end with the turn, and the track end after it.
//--------------------------------------------------------------------------
inline kisTrackPiece kisTrackContinue(const kisTrackEnd& end, kisTrackTurn turn, kisTrackEnd& next_out)
{
    kisTrackPiece piece;
    piece.m_type = turn == kisTrackTurn::Ahead ? kisTrackPieceType::Straight
                 : turn == kisTrackTurn::Left ? kisTrackPieceType::ArcLeft
                 : kisTrackPieceType::ArcRight;
    piece.m_origin = end.m_point;
    piece.m_direction = end.m_direction;
    next_out = kisTrackPieceFarEnd(piece);
    return piece;
}

//--------------------------------------------------------------------------
// Lays track from a track end, one piece per turn, into pieces_out (nTurns of them). Returns the track
// end after the last piece.
//--------------------------------------------------------------------------
inline kisTrackEnd kisTrackLay(const kisTrackEnd& start, const kisTrackTurn* turns, uint32_t nTurns, kisTrackPiece* pieces_out)
{
    kisTrackEnd end = start;
    for(uint32_t i = 0; i < nTurns; ++i)
    {
        pieces_out[i] = kisTrackContinue(end, turns[i], end);
    }
    return end;
}

//--------------------------------------------------------------------------
// Reads turns written as letters, for layouts written in code: 'A' ahead, 'L' left, 'R' right; spaces
// are skipped. Fills turns_out, up to maxTurns, and returns how many turns there were, or UINT32_MAX if
// there is another letter or more than maxTurns.
//--------------------------------------------------------------------------
inline uint32_t kisTrackParseTurns(const char* text, kisTrackTurn* turns_out, uint32_t maxTurns)
{
    uint32_t n = 0;
    for(const char* c = text; *c != '\0'; ++c)
    {
        if(*c == ' ')
        {
            continue;
        }
        if(n == maxTurns)
        {
            return UINT32_MAX;
        }
        switch(*c)
        {
            case 'A': turns_out[n++] = kisTrackTurn::Ahead; break;
            case 'L': turns_out[n++] = kisTrackTurn::Left; break;
            case 'R': turns_out[n++] = kisTrackTurn::Right; break;
            default: return UINT32_MAX;
        }
    }
    return n;
}

//--------------------------------------------------------------------------
// How many lines a piece's track follows: one, two for a switch (its straight, then its arc), or one
// per track of a station.
//--------------------------------------------------------------------------
inline uint32_t kisTrackPieceLineCount(kisTrackPieceType type)
{
    if(kisTrackPieceIsSwitch(type))
    {
        return 2;
    }
    if(kisTrackPieceIsStation(type))
    {
        return kisStationPlatformTracks(type);
    }
    return 1;
}

//--------------------------------------------------------------------------
// Whether the piece is laid on a diagonal of the grid: it has other dimensions than one laid along it.
//--------------------------------------------------------------------------
inline bool kisTrackPieceIsDiagonal(const kisTrackPiece& piece)
{
    return kisTrackDirectionIsDiagonal(piece.m_direction);
}

//--------------------------------------------------------------------------
// The length of a straight laid as the piece is, along the grid or diagonally, in metres. It is also how
// far apart a station's tracks are.
//--------------------------------------------------------------------------
inline float kisTrackPieceStraightLength(const kisTrackPiece& piece)
{
    return kisTrackPieceIsDiagonal(piece) ? k_kisTrackUnit * (float)M_SQRT2 : k_kisTrackUnit;
}

//--------------------------------------------------------------------------
// The length of one of a piece's lines, in metres.
//--------------------------------------------------------------------------
inline float kisTrackPieceLineLength(const kisTrackPiece& piece, uint32_t iLine)
{
    const float arc = k_kisTrackArcRadius * (float)(k_kisPI / 4.0) + k_kisTrackArcLead;
    const float straight = kisTrackPieceStraightLength(piece);
    switch(piece.m_type)
    {
        case kisTrackPieceType::Straight:
            return straight;
        case kisTrackPieceType::ArcLeft:
        case kisTrackPieceType::ArcRight:
            return arc;
        case kisTrackPieceType::SwitchLeft:
        case kisTrackPieceType::SwitchRight:
            return iLine == 0 ? straight : arc;
        default:
            return straight * (float)(kisTrackPieceIsDiagonal(piece) ? k_kisStationDiagonalUnits : k_kisStationUnits);
    }
}

//--------------------------------------------------------------------------
// The point at distance s along an arc from the origin heading +Y, turning left or right. Its short
// straight is at the corner's end: its start if it is laid diagonally, else its end.
//--------------------------------------------------------------------------
inline kisVec2 kisTrackArcPoint(bool bDiagonal, bool bLeft, float s)
{
    const float r = k_kisTrackArcRadius;
    const float curve = r * (float)(k_kisPI / 4.0);
    const float before = bDiagonal ? glm::min(s, k_kisTrackArcLead) : 0.0f;
    const float a = glm::min(s - before, curve) / r;
    const float after = glm::max(s - before - curve, 0.0f);
    const kisVec2 point(-r + r * cosf(a) - after * sinf(a), before + r * sinf(a) + after * cosf(a));
    return bLeft ? point : kisVec2(-point.x, point.y);
}

//--------------------------------------------------------------------------
// The point at distance s along one of a piece's lines, in its own frame (+Y ahead, -X to the left),
// as the Blender scripts build it.
//--------------------------------------------------------------------------
inline kisVec2 kisTrackPieceLinePoint(const kisTrackPiece& piece, uint32_t iLine, float s)
{
    const bool bDiagonal = kisTrackPieceIsDiagonal(piece);
    switch(piece.m_type)
    {
        case kisTrackPieceType::Straight:
            return kisVec2(0.0f, s);
        case kisTrackPieceType::ArcLeft:
        case kisTrackPieceType::ArcRight:
            return kisTrackArcPoint(bDiagonal, piece.m_type == kisTrackPieceType::ArcLeft, s);
        case kisTrackPieceType::SwitchLeft:
        case kisTrackPieceType::SwitchRight:
            return iLine == 0 ? kisVec2(0.0f, s) : kisTrackArcPoint(bDiagonal, piece.m_type == kisTrackPieceType::SwitchLeft, s);
        default:
            return kisVec2(-(float)iLine * kisTrackPieceStraightLength(piece), s);
    }
}

//--------------------------------------------------------------------------
// The length of a piece's first line.
//--------------------------------------------------------------------------
inline float kisTrackPieceLength(const kisTrackPiece& piece)
{
    return kisTrackPieceLineLength(piece, 0);
}

//--------------------------------------------------------------------------
// A point of a piece's own frame, in the world.
//--------------------------------------------------------------------------
inline kisVec2 kisTrackPieceLocalToWorld(const kisTrackPiece& piece, kisVec2 local)
{
    const float a = kisTrackDirectionAngle(piece.m_direction);
    const float c = cosf(a);
    const float sn = sinf(a);
    return kisTrackPointWorld(piece.m_origin) + kisVec2(c * local.x - sn * local.y, sn * local.x + c * local.y);
}

//--------------------------------------------------------------------------
// The point at distance s along a piece's centre line, in the world.
//--------------------------------------------------------------------------
inline kisVec2 kisTrackPieceWorldPoint(const kisTrackPiece& piece, float s)
{
    return kisTrackPieceLocalToWorld(piece, kisTrackPieceLinePoint(piece, 0, s));
}
