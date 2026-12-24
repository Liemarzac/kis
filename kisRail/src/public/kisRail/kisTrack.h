#pragma once

#include <kisCore/kisCore.h>
#include <kisCore/kisMath.h>

#include <cmath>

//--------------------------------------------------------------------------
// Track is laid like a wooden toy set: pieces join end to end, without a grid. Track runs in one of 8
// directions: direction d heads d * 45 degrees anticlockwise from +Y (0 north, 1 north-west, 2 west,
// ... 6 east, 7 north-east).
//
// The pieces, built by data/track/make_track.py and data/station/make_station.py with the same
// dimensions, all start at their origin heading +Y, and can be laid in any of the 8 directions:
// - Straight: k_kisTrackUnit long;
// - ArcLeft: a 45 degree arc of radius k_kisTrackUnit, turning left; ArcRight is its mirror image;
// - SwitchLeft: a straight and an ArcLeft from the same origin; SwitchRight with an ArcRight;
// - Station1 to Station4: a station with 1 to 4 parallel tracks, each with its own two ends (see
//   kisStationTrackStart).
//
// Every end of a piece is then at x and y of the form k_kisTrackUnit * (a + b * sqrt(2) / 2), with a
// and b whole numbers: kisTrackPoint holds them, so two ends meet exactly or not at all, and a loop
// closes exactly. The ground's grid (cells k_kisTrackUnit wide, cell (0, 0) centred on the origin) is
// a background: a piece laid away from track starts at a cell centre, but track goes on wherever its
// pieces lead.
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

const float k_kisTrackUnit = 20.0f;                 // A straight's length, the arcs' radius, and a cell of the ground's grid.
const float k_kisTrackBedWidth = 0.5f * k_kisTrackUnit;     // The track is chunky, like a toy's: half a cell wide.
const float k_kisTrackGauge = 4.0f;                 // A toy's, wider than a real track's in proportion.
const float k_kisTrackRailTopZ = 1.29f;             // Above the ground, where the wheels run.
const uint32_t k_kisTrackDirections = 8;
const uint32_t k_kisTrackPieceMaxEnds = 8;          // A station with 4 tracks.
const int32_t k_kisStationUnits = 3;                // A station's length, in k_kisTrackUnit.
const uint32_t k_kisStationMaxPlatformTracks = 4;

// A station's tracks, from its first (along its origin's line) to its left: each is as far from the
// last as a switch's arc, a diagonal straight and an arc back take track sideways, (2 - sqrt(2) / 2)
// units; that takes it (3 sqrt(2) / 2) units ahead, so each track starts that much past a whole unit
// further along than the last, and ends as much before.
const float k_kisStationTrackSpacing = (2.0f - (float)M_SQRT1_2) * k_kisTrackUnit;
const float k_kisStationTrackStagger = (3.0f * (float)M_SQRT1_2 - 2.0f) * k_kisTrackUnit;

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
// One coordinate of a track point: k_kisTrackUnit * (m_a + m_b * sqrt(2) / 2).
//--------------------------------------------------------------------------
struct kisTrackCoord
{
    int32_t m_a = 0;
    int32_t m_b = 0;

    bool operator==(const kisTrackCoord& other) const { return m_a == other.m_a && m_b == other.m_b; }
    kisTrackCoord operator+(const kisTrackCoord& other) const { return kisTrackCoord{m_a + other.m_a, m_b + other.m_b}; }
    kisTrackCoord operator-(const kisTrackCoord& other) const { return kisTrackCoord{m_a - other.m_a, m_b - other.m_b}; }
};

//--------------------------------------------------------------------------
// Where piece ends can be, exactly.
//--------------------------------------------------------------------------
struct kisTrackPoint
{
    kisTrackCoord m_x;
    kisTrackCoord m_y;

    bool operator==(const kisTrackPoint& other) const { return m_x == other.m_x && m_y == other.m_y; }
    kisTrackPoint operator+(const kisTrackPoint& other) const { return kisTrackPoint{m_x + other.m_x, m_y + other.m_y}; }
    kisTrackPoint operator-(const kisTrackPoint& other) const { return kisTrackPoint{m_x - other.m_x, m_y - other.m_y}; }
};

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
inline float kisTrackCoordValue(kisTrackCoord coord)
{
    return k_kisTrackUnit * ((float)coord.m_a + (float)coord.m_b * (float)M_SQRT1_2);
}

//--------------------------------------------------------------------------
// Where a track point is on the ground, in metres.
//--------------------------------------------------------------------------
inline kisVec2 kisTrackPointWorld(const kisTrackPoint& point)
{
    return kisVec2(kisTrackCoordValue(point.m_x), kisTrackCoordValue(point.m_y));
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
    return kisTrackPoint{kisTrackCoord{cell.m_x, 0}, kisTrackCoord{cell.m_y, 0}};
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
// One unit of travel in the direction, as a track point.
//--------------------------------------------------------------------------
inline kisTrackPoint kisTrackDirectionStep(uint8_t direction)
{
    static const kisTrackPoint s_steps[k_kisTrackDirections] = {
        {{0, 0}, {1, 0}},       // North.
        {{0, -1}, {0, 1}},      // North-west.
        {{-1, 0}, {0, 0}},      // West.
        {{0, -1}, {0, -1}},     // South-west.
        {{0, 0}, {-1, 0}},      // South.
        {{0, 1}, {0, -1}},      // South-east.
        {{1, 0}, {0, 0}},       // East.
        {{0, 1}, {0, 1}},       // North-east.
    };
    return s_steps[direction % k_kisTrackDirections];
}

//--------------------------------------------------------------------------
// The angle of a direction, in radians anticlockwise from +Y: the yaw of a piece laid in it.
//--------------------------------------------------------------------------
inline float kisTrackDirectionAngle(uint8_t direction)
{
    return (float)(direction % k_kisTrackDirections) * (float)(k_kisPI / 4.0);
}

//--------------------------------------------------------------------------
// The offset from an arc's start to its end, heading direction: an arc left goes to its centre, one
// unit to its left (direction + 2), then back out to the circle the other side of it (direction + 3,
// reversed); an arc right mirrors it.
//--------------------------------------------------------------------------
inline kisTrackPoint kisTrackArcChord(uint8_t direction, bool bLeft)
{
    const int32_t side = bLeft ? 1 : -1;
    return kisTrackDirectionStep(kisTrackTurnDirection(direction, 2 * side)) - kisTrackDirectionStep(kisTrackTurnDirection(direction, 3 * side));
}

//--------------------------------------------------------------------------
// The offsets from a station's origin to its track's start and end, the station heading direction.
// The track's start is as far to the left and ahead of the last's as a switch's arc left, a diagonal
// straight and an arc right take track, less two units; its end mirrors it, from the station's far end
// heading back: an arc right, a diagonal, an arc left, and two units.
//--------------------------------------------------------------------------
inline kisTrackPoint kisStationTrackStart(uint8_t direction, uint32_t iTrack)
{
    const uint8_t diagonal = kisTrackTurnDirection(direction, 1);
    const kisTrackPoint step = kisTrackArcChord(direction, true) + kisTrackDirectionStep(diagonal) + kisTrackArcChord(diagonal, false)
                             - kisTrackDirectionStep(direction) - kisTrackDirectionStep(direction);
    kisTrackPoint offset;
    for(uint32_t i = 0; i < iTrack; ++i)
    {
        offset = offset + step;
    }
    return offset;
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
inline kisTrackPoint kisStationTrackEnd(uint8_t direction, uint32_t iTrack)
{
    const uint8_t back = kisTrackTurnDirection(direction, 4);
    const uint8_t diagonal = kisTrackTurnDirection(back, -1);
    const kisTrackPoint step = kisTrackArcChord(back, false) + kisTrackDirectionStep(diagonal) + kisTrackArcChord(diagonal, true)
                             + kisTrackDirectionStep(direction) + kisTrackDirectionStep(direction);
    kisTrackPoint offset;
    for(int32_t i = 0; i < k_kisStationUnits; ++i)
    {
        offset = offset + kisTrackDirectionStep(direction);
    }
    for(uint32_t i = 0; i < iTrack; ++i)
    {
        offset = offset + step;
    }
    return offset;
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
// The length of one of a piece's lines, in metres.
//--------------------------------------------------------------------------
inline float kisTrackPieceLineLength(kisTrackPieceType type, uint32_t iLine)
{
    const float arc = k_kisTrackUnit * (float)(k_kisPI / 4.0);
    switch(type)
    {
        case kisTrackPieceType::Straight:
            return k_kisTrackUnit;
        case kisTrackPieceType::ArcLeft:
        case kisTrackPieceType::ArcRight:
            return arc;
        case kisTrackPieceType::SwitchLeft:
        case kisTrackPieceType::SwitchRight:
            return iLine == 0 ? k_kisTrackUnit : arc;
        default:
            return k_kisTrackUnit * (float)k_kisStationUnits - 2.0f * (float)iLine * k_kisStationTrackStagger;
    }
}

//--------------------------------------------------------------------------
// The point at distance s along a 45 degree arc of radius k_kisTrackUnit from the origin heading +Y,
// turning left or right.
//--------------------------------------------------------------------------
inline kisVec2 kisTrackArcPoint(bool bLeft, float s)
{
    const float r = k_kisTrackUnit;
    const float a = s / r;
    const kisVec2 point(-r + r * cosf(a), r * sinf(a));
    return bLeft ? point : kisVec2(-point.x, point.y);
}

//--------------------------------------------------------------------------
// The point at distance s along one of a piece's lines, in its own frame (+Y ahead, -X to the left),
// as the Blender scripts build it.
//--------------------------------------------------------------------------
inline kisVec2 kisTrackPieceLinePoint(kisTrackPieceType type, uint32_t iLine, float s)
{
    switch(type)
    {
        case kisTrackPieceType::Straight:
            return kisVec2(0.0f, s);
        case kisTrackPieceType::ArcLeft:
        case kisTrackPieceType::ArcRight:
            return kisTrackArcPoint(type == kisTrackPieceType::ArcLeft, s);
        case kisTrackPieceType::SwitchLeft:
        case kisTrackPieceType::SwitchRight:
            return iLine == 0 ? kisVec2(0.0f, s) : kisTrackArcPoint(type == kisTrackPieceType::SwitchLeft, s);
        default:
            return kisVec2(-(float)iLine * k_kisStationTrackSpacing, (float)iLine * k_kisStationTrackStagger + s);
    }
}

//--------------------------------------------------------------------------
// A piece's first line: its length, and its points in its own frame.
//--------------------------------------------------------------------------
inline float kisTrackPieceLength(kisTrackPieceType type)
{
    return kisTrackPieceLineLength(type, 0);
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
inline kisVec2 kisTrackPieceLocalPoint(kisTrackPieceType type, float s)
{
    return kisTrackPieceLinePoint(type, 0, s);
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
    return kisTrackPieceLocalToWorld(piece, kisTrackPieceLocalPoint(piece.m_type, s));
}
