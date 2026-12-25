#pragma once

#include <kisRail/kisTrack.h>

//--------------------------------------------------------------------------
// The shape of stations (kisTrackPieceType Station1 to Station4), built by data/station/make_station.py
// with the same dimensions: 1 to 4 parallel tracks with no points between them (see kisStationTrackStart),
// each with a platform on its left, k_kisStationPlatformInset shorter than its track at each end. A
// station laid diagonally is a little shorter, with its tracks further apart. Between
// two tracks that platform is an island; beyond the last track, a side platform with the building
// behind it, out to k_kisStationSideWidth from that track's centre line. Positions across a station are
// X in its own frame: negative on the left of +Y.
//--------------------------------------------------------------------------
const float k_kisStationPlatformInset = 2.0f;
const float k_kisStationSidePlatformWidth = 7.0f;
const float k_kisStationBuildingDepth = 8.0f;
const float k_kisStationSideWidth = 0.5f * k_kisTrackBedWidth + k_kisStationSidePlatformWidth + k_kisStationBuildingDepth;

//--------------------------------------------------------------------------
// Where a station's track runs across it, from track 0 at X 0 to its left.
//--------------------------------------------------------------------------
inline float kisStationTrackX(const kisTrackPiece& station, uint32_t iTrack)
{
    return kisTrackPieceLinePoint(station, iTrack, 0.0f).x;
}

//--------------------------------------------------------------------------
// A line along a station, in its own frame: at x, from y0 to y1.
//--------------------------------------------------------------------------
struct kisStationLine
{
    float m_x = 0.0f;
    float m_y0 = 0.0f;
    float m_y1 = 0.0f;
};

const uint32_t k_kisStationMaxFootprintLines = 24;

//--------------------------------------------------------------------------
// The lines along a station that its footprint follows: its tracks, and lines no more than spacing apart
// across its platforms and building. Returns how many.
//--------------------------------------------------------------------------
inline uint32_t kisStationFootprintLines(const kisTrackPiece& station, float spacing, kisStationLine lines_out[k_kisStationMaxFootprintLines])
{
    const uint32_t nTracks = kisStationPlatformTracks(station.m_type);
    KIS_ASSERT(nTracks > 0);
    const float length = kisTrackPieceLength(station);
    uint32_t n = 0;
    for(uint32_t iTrack = 0; iTrack < nTracks; ++iTrack)
    {
        const float x = kisStationTrackX(station, iTrack);
        lines_out[n++] = kisStationLine{x, 0.0f, length};

        // Across its platform: to the next track, or out to the side's edge.
        const bool bSide = iTrack + 1 == nTracks;
        const float width = bSide ? k_kisStationSideWidth : kisTrackPieceStraightLength(station);
        const uint32_t nSteps = (uint32_t)ceilf(width / spacing);
        for(uint32_t i = 1; i < (bSide ? nSteps + 1 : nSteps); ++i)
        {
            KIS_ASSERT(n < k_kisStationMaxFootprintLines);
            lines_out[n++] = kisStationLine{x - width * (float)i / (float)nSteps, 0.0f, length};
        }
    }
    return n;
}

//--------------------------------------------------------------------------
// The middle of a station, in its own frame: halfway along it, halfway across from its first track to
// its side's edge.
//--------------------------------------------------------------------------
inline kisVec2 kisStationLocalMiddle(const kisTrackPiece& station)
{
    const float xMin = kisStationTrackX(station, kisStationPlatformTracks(station.m_type) - 1) - k_kisStationSideWidth;
    return kisVec2(xMin, kisTrackPieceLength(station)) * 0.5f;
}
