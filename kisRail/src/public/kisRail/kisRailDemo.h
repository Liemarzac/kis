#pragma once

#include <kisRail/kisTrain.h>

const uint32_t k_kisRailDemoMaxPieces = 40;
const uint32_t k_kisRailDemoMaxSignals = 4;
const uint32_t k_kisRailDemoExitSwitch = 4;         // Where the station's tracks join again.
const uint32_t k_kisRailDemoLoopLast = 23;          // The loop's last piece, an arc into the first switch.
const uint32_t k_kisRailDemoSecondSide = 11;        // The first of the straights of the loop's second side, running south.

//--------------------------------------------------------------------------
// Lays turns on from a track end into pieces_out from index n_inout, which it moves on; returns the
// track end after them.
//--------------------------------------------------------------------------
inline kisTrackEnd kisRailDemoLay(const kisTrackEnd& start, const char* text, kisTrackPiece* pieces_out, uint32_t& n_inout)
{
    kisTrackTurn turns[k_kisRailDemoMaxPieces];
    const uint32_t nTurns = kisTrackParseTurns(text, turns, k_kisRailDemoMaxPieces - n_inout);
    KIS_ASSERT(nTurns != UINT32_MAX);
    const kisTrackEnd end = kisTrackLay(start, turns, nTurns, pieces_out + n_inout);
    n_inout += nTurns;
    return end;
}

//--------------------------------------------------------------------------
// The game's starting layout, fills pieces_out (k_kisRailDemoMaxPieces of them) and returns how many:
// a loop laid clockwise from the origin's cell heading north, its first side a station with two tracks. A
// switch at each end of the station takes the second track off the main line, to its left (outside the
// loop): out with the switch's arc and an arc back, which takes it a cell sideways, as far as a station's
// tracks are apart; in with an arc and the other switch's arc. kisTest checks
// that every piece goes in and that no end is left open.
//--------------------------------------------------------------------------
inline uint32_t kisRailDemoLayout(kisTrackPiece* pieces_out)
{
    uint32_t n = 0;
    const kisTrackPoint north = kisTrackDirectionStep(0);

    // The main line: switch, straight, the station's first track, straight, switch (laid trailing).
    kisTrackPiece piece;
    const kisTrackPoint start = kisTrackCellStart(kisGridCell(), 0);
    piece.m_type = kisTrackPieceType::SwitchLeft;
    piece.m_origin = start;
    pieces_out[n++] = piece;
    piece.m_type = kisTrackPieceType::Straight;
    piece.m_origin = start + north;
    pieces_out[n++] = piece;
    const kisTrackPiece station = {kisTrackPieceType::Station2, start + north + north, 0};
    pieces_out[n++] = station;
    kisTrackEnd ends[k_kisTrackPieceMaxEnds];
    kisTrackPieceEnds(station, ends);
    piece.m_origin = ends[1].m_point;
    pieces_out[n++] = piece;
    const kisTrackEnd afterStraight = kisTrackPieceFarEnd(piece);
    const kisTrackPiece exitSwitch = {kisTrackPieceType::SwitchRight, afterStraight.m_point + north, 4};
    pieces_out[n++] = exitSwitch;

    // Round the loop, back to the first switch.
    const kisTrackEnd loopStart = {exitSwitch.m_origin, 0};
    kisRailDemoLay(loopStart, "RARRAR AAAAAAA RARRAR", pieces_out, n);

    // The second track: out from the first switch's arc to the station, and on from it to the second
    // switch's arc.
    kisTrackEnd switchEnds[k_kisTrackPieceMaxEnds];
    kisTrackPieceEnds(pieces_out[0], switchEnds);
    kisRailDemoLay(switchEnds[2], "R", pieces_out, n);
    kisRailDemoLay(ends[3], "R", pieces_out, n);
    return n;
}

//--------------------------------------------------------------------------
// The starting layout's signals, for trains running round the loop the way its pieces were laid (south
// down its second side): on the second side, before the first switch, and at the end of each of the
// station's tracks. Fills signals_out (k_kisRailDemoMaxSignals of them) and returns how many.
//--------------------------------------------------------------------------
inline uint32_t kisRailDemoSignals(const kisTrackPiece* pieces, kisTrackPosition* signals_out)
{
    uint32_t n = 0;
    signals_out[n++] = kisTrackPosition{k_kisRailDemoSecondSide + 2, 0, 10.0f, 1};
    signals_out[n++] = kisTrackPosition{k_kisRailDemoLoopLast, 0, 5.0f, 1};
    for(uint32_t iTrack = 0; iTrack < 2; ++iTrack)
    {
        signals_out[n++] = kisTrackPosition{2, iTrack, kisTrackPieceLineLength(pieces[2], iTrack) - 8.0f, 1};
    }
    return n;
}
