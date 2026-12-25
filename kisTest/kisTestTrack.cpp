#include "UnitCpp/UnitCpp.h"
#include <kisRail/kisTrack.h>

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
static const float k_tolerance = 1e-3f;

//--------------------------------------------------------------------------
// Lays the turns from cell (0, 0) heading north; returns where the track goes on from.
//--------------------------------------------------------------------------
static kisTrackEnd layTurns(const char* text, uint32_t& nPieces_out, kisTrackPiece* pieces_out, uint32_t maxPieces)
{
    kisTrackTurn turns[64];
    nPieces_out = kisTrackParseTurns(text, turns, maxPieces < 64 ? maxPieces : 64);
    return kisTrackLay(kisTrackEnd{kisTrackCellStart(kisGridCell(), 0), 0}, turns, nPieces_out, pieces_out);
}

//--------------------------------------------------------------------------
// In every direction, every piece's exact ends are where its lines start and end in the world, facing
// out of it: a line's start against its direction, its end along its direction there.
//--------------------------------------------------------------------------
TEST(Track, EndsAreEndsOfLines)
{
    for(uint8_t d = 0; d < k_kisTrackDirections; ++d)
    {
        for(uint32_t iType = 0; iType < (uint32_t)kisTrackPieceType::Count; ++iType)
        {
            kisTrackPiece piece;
            piece.m_type = (kisTrackPieceType)iType;
            piece.m_origin = kisTrackPoint{7, -2};
            piece.m_direction = d;
            kisTrackEnd ends[k_kisTrackPieceMaxEnds];
            const uint32_t nEnds = kisTrackPieceEnds(piece, ends);
            const uint32_t nLines = kisTrackPieceLineCount(piece.m_type);
            const bool bStation = kisTrackPieceIsStation(piece.m_type);
            TEST_EQUAL(nEnds, bStation ? 2 * nLines : nLines + 1);
            for(uint32_t iLine = 0; iLine < nLines; ++iLine)
            {
                // Which ends are the line's: a station's track i has 2 i and 2 i + 1; the other pieces' lines
                // all start at the origin, [0], and line i ends at [i + 1].
                const uint32_t iStart = bStation ? 2 * iLine : 0;
                const uint32_t iEnd = bStation ? 2 * iLine + 1 : iLine + 1;
                const float length = kisTrackPieceLineLength(piece, iLine);
                const kisVec2 start = kisTrackPieceLocalToWorld(piece, kisTrackPieceLinePoint(piece, iLine, 0.0f));
                const kisVec2 end = kisTrackPieceLocalToWorld(piece, kisTrackPieceLinePoint(piece, iLine, length));
                const kisVec2 beforeEnd = kisTrackPieceLocalToWorld(piece, kisTrackPieceLinePoint(piece, iLine, length - 0.01f));
                TEST_APPROX_EQUAL(glm::distance(kisTrackPointWorld(ends[iStart].m_point), start), 0.0f, k_tolerance);
                TEST_APPROX_EQUAL(glm::distance(kisTrackPointWorld(ends[iEnd].m_point), end), 0.0f, k_tolerance);
                TEST_EQUAL((uint32_t)ends[iStart].m_direction, (uint32_t)kisTrackTurnDirection(d, 4));

                const float angle = kisTrackDirectionAngle(ends[iEnd].m_direction);
                const kisVec2 heading(-sinf(angle), cosf(angle));
                TEST_APPROX_EQUAL(glm::dot(glm::normalize(end - beforeEnd), heading), 1.0f, k_tolerance);
            }
        }
    }
}

//--------------------------------------------------------------------------
// Along the grid, a straight fills its cell, through its middle; diagonally, from corner to corner.
//--------------------------------------------------------------------------
TEST(Track, StraightCrossesItsCell)
{
    const kisGridCell cell = {4, -3};
    for(uint8_t d = 0; d < k_kisTrackDirections; ++d)
    {
        const kisTrackPiece piece = {kisTrackPieceType::Straight, kisTrackCellStart(cell, d), d};
        const kisVec2 middle = kisTrackPieceWorldPoint(piece, 0.5f * kisTrackPieceLength(piece));
        TEST_APPROX_EQUAL(glm::distance(middle, kisVec2(80.0f, -60.0f)), 0.0f, k_tolerance);
        TEST_APPROX_EQUAL(kisTrackPieceLength(piece), d % 2 == 0 ? 20.0f : 28.2843f, k_tolerance);
    }
}

//--------------------------------------------------------------------------
// Wherever track leads from a piece on the grid, by any piece joined by any of its ends to any end, all
// of it is on the grid: its straights along the grid run through the middle of cells.
//--------------------------------------------------------------------------
TEST(Track, AlwaysOnGrid)
{
    for(uint8_t d = 0; d < k_kisTrackDirections; ++d)
    {
        const kisTrackEnd start = {kisTrackCellStart(kisGridCell{-2, 5}, d), d};
        TEST_TRUE(kisTrackEndIsOnGrid(start));
        for(uint32_t iType = 0; iType < (uint32_t)kisTrackPieceType::Count; ++iType)
        {
            kisTrackPiece shape;
            shape.m_type = (kisTrackPieceType)iType;
            kisTrackEnd ends[k_kisTrackPieceMaxEnds];
            const uint32_t nEnds = kisTrackPieceEnds(shape, ends);
            for(uint32_t iJoin = 0; iJoin < nEnds; ++iJoin)
            {
                const kisTrackPiece piece = kisTrackPieceJoining(shape.m_type, iJoin, start);
                kisTrackPieceEnds(piece, ends);
                TEST_TRUE(ends[iJoin].m_point == start.m_point);
                for(uint32_t iEnd = 0; iEnd < nEnds; ++iEnd)
                {
                    TEST_TRUE(kisTrackEndIsOnGrid(ends[iEnd]));
                }
            }
        }
    }
    TEST_FALSE(kisTrackEndIsOnGrid(kisTrackEnd{kisTrackPoint{0, 0}, 0}));
    TEST_FALSE(kisTrackEndIsOnGrid(kisTrackEnd{kisTrackPoint{1, 0}, 0}));
    TEST_FALSE(kisTrackEndIsOnGrid(kisTrackEnd{kisTrackPoint{0, 1}, 1}));
}

//--------------------------------------------------------------------------
// An arc one way and one back take track exactly one cell sideways.
//--------------------------------------------------------------------------
TEST(Track, SidestepIsOneCell)
{
    kisTrackPiece pieces[64];
    uint32_t n;
    const kisTrackEnd end = layTurns("LR", n, pieces, 64);
    TEST_TRUE(end.m_point == kisTrackCellStart(kisGridCell{-1, 2}, 0));
    TEST_EQUAL((uint32_t)end.m_direction, 0u);
}

//--------------------------------------------------------------------------
// An oval, an octagon and a loop with diagonal sides close exactly.
//--------------------------------------------------------------------------
TEST(Track, LoopsClose)
{
    const char* const loops[] = {"AAALLLLAAALLLL", "AL AL AL AL AL AL AL AL", "AAALLALAL AAALLALAL", "RRRRRRRR"};
    for(const char* loop : loops)
    {
        kisTrackPiece pieces[64];
        uint32_t n;
        const kisTrackEnd end = layTurns(loop, n, pieces, 64);
        TEST_TRUE(end.m_point == pieces[0].m_origin);
        TEST_EQUAL((uint32_t)end.m_direction, 0u);
    }
}

//--------------------------------------------------------------------------
// A lopsided layout turns all the way round but misses its start.
//--------------------------------------------------------------------------
TEST(Track, LopsidedDoesNotClose)
{
    kisTrackPiece pieces[64];
    uint32_t n;
    const kisTrackEnd end = layTurns("AL LL LL LL L", n, pieces, 64);
    TEST_FALSE(end.m_point == pieces[0].m_origin);
}

//--------------------------------------------------------------------------
// Grid cells and track points.
//--------------------------------------------------------------------------
TEST(Track, GridCells)
{
    const kisGridCell cell = kisGridCellAt(kisVec2(-29.0f, 9.0f));
    TEST_TRUE(cell == (kisGridCell{-1, 0}));
    TEST_TRUE(kisGridCellPoint(cell) == (kisTrackPoint{-2, 0}));
    TEST_TRUE(kisTrackCellStart(cell, 0) == (kisTrackPoint{-2, -1}));
    TEST_TRUE(kisTrackCellStart(cell, 7) == (kisTrackPoint{-3, -1}));
    const kisVec2 world = kisTrackPointWorld(kisTrackPoint{3, -2});
    TEST_APPROX_EQUAL(world.x, 30.0f, k_tolerance);
    TEST_APPROX_EQUAL(world.y, -20.0f, k_tolerance);
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
TEST(Track, ParseTurns)
{
    kisTrackTurn turns[4];
    TEST_EQUAL(kisTrackParseTurns("A L R", turns, 4), 3u);
    TEST_TRUE(turns[2] == kisTrackTurn::Right);
    TEST_EQUAL(kisTrackParseTurns("AX", turns, 4), UINT32_MAX);
    TEST_EQUAL(kisTrackParseTurns("AAAAA", turns, 4), UINT32_MAX);
}
