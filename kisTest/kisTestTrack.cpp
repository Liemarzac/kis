#include "UnitCpp/UnitCpp.h"
#include <kisRail/kisTrack.h>

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
static const float k_tolerance = 1e-3f;

//--------------------------------------------------------------------------
// Lays the turns from the origin heading north; returns where the track goes on from.
//--------------------------------------------------------------------------
static kisTrackEnd layTurns(const char* text, uint32_t& nPieces_out, kisTrackPiece* pieces_out, uint32_t maxPieces)
{
    kisTrackTurn turns[64];
    nPieces_out = kisTrackParseTurns(text, turns, maxPieces < 64 ? maxPieces : 64);
    return kisTrackLay(kisTrackEnd(), turns, nPieces_out, pieces_out);
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
static bool isOnGrid(const kisTrackPoint& point)
{
    return point.m_x.m_b == 0 && point.m_y.m_b == 0;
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
            piece.m_origin = kisTrackPoint{{3, 1}, {-2, 0}};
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
                const float length = kisTrackPieceLineLength(piece.m_type, iLine);
                const kisVec2 start = kisTrackPieceLocalToWorld(piece, kisTrackPieceLinePoint(piece.m_type, iLine, 0.0f));
                const kisVec2 end = kisTrackPieceLocalToWorld(piece, kisTrackPieceLinePoint(piece.m_type, iLine, length));
                const kisVec2 beforeEnd = kisTrackPieceLocalToWorld(piece, kisTrackPieceLinePoint(piece.m_type, iLine, length - 0.01f));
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
// An oval of straights and arcs closes exactly; its ends are back on the grid after every pair of arcs.
//--------------------------------------------------------------------------
TEST(Track, OvalCloses)
{
    kisTrackPiece pieces[64];
    uint32_t n;
    const kisTrackEnd end = layTurns("AAALLLLAAALLLL", n, pieces, 64);
    TEST_EQUAL(n, 14u);
    TEST_TRUE(end.m_point == kisTrackPoint());
    TEST_EQUAL((uint32_t)end.m_direction, 0u);
    TEST_FALSE(isOnGrid(pieces[4].m_origin));       // After one arc.
    TEST_TRUE(isOnGrid(pieces[5].m_origin));        // After two.
    TEST_TRUE(pieces[5].m_origin == (kisTrackPoint{{-1, 0}, {4, 0}}));
}

//--------------------------------------------------------------------------
// An octagon of straights and arcs closes exactly, though its ends are off the grid on the way round.
//--------------------------------------------------------------------------
TEST(Track, OctagonCloses)
{
    kisTrackPiece pieces[64];
    uint32_t n;
    const kisTrackEnd end = layTurns("AL AL AL AL AL AL AL AL", n, pieces, 64);
    TEST_EQUAL(n, 16u);
    TEST_TRUE(end.m_point == kisTrackPoint());
    TEST_EQUAL((uint32_t)end.m_direction, 0u);
    TEST_FALSE(isOnGrid(pieces[2].m_origin));
}

//--------------------------------------------------------------------------
// The game's demo loop closes.
//--------------------------------------------------------------------------
TEST(Track, DemoLoopCloses)
{
    kisTrackPiece pieces[64];
    uint32_t n;
    const kisTrackEnd end = layTurns("AAALALALAL AAALALALAL", n, pieces, 64);
    TEST_EQUAL(n, 20u);
    TEST_TRUE(end.m_point == kisTrackPoint());
    TEST_EQUAL((uint32_t)end.m_direction, 0u);
}

//--------------------------------------------------------------------------
// A lopsided layout turns all the way round but misses its start by an amount no whole pieces make up.
//--------------------------------------------------------------------------
TEST(Track, LopsidedDoesNotClose)
{
    kisTrackPiece pieces[64];
    uint32_t n;
    const kisTrackEnd end = layTurns("AL LL LL LL L", n, pieces, 64);
    TEST_EQUAL((uint32_t)end.m_direction, 0u);
    TEST_FALSE(end.m_point == kisTrackPoint());
}

//--------------------------------------------------------------------------
// Grid cells and track points.
//--------------------------------------------------------------------------
TEST(Track, GridCells)
{
    const kisGridCell cell = kisGridCellAt(kisVec2(-29.0f, 9.0f));
    TEST_TRUE(cell == (kisGridCell{-1, 0}));
    TEST_TRUE(kisGridCellPoint(cell) == (kisTrackPoint{{-1, 0}, {0, 0}}));
    const kisVec2 world = kisTrackPointWorld(kisTrackPoint{{1, 1}, {0, -2}});
    TEST_APPROX_EQUAL(world.x, k_kisTrackUnit * (1.0f + (float)M_SQRT1_2), k_tolerance);
    TEST_APPROX_EQUAL(world.y, -k_kisTrackUnit * (float)M_SQRT2, k_tolerance);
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
