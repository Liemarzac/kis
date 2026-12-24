#pragma once

#include <kisRail/kisTrack.h>

//--------------------------------------------------------------------------
// The shape of stations (kisTrackPieceType Station1 to Station4), built by data/station/make_station.py
// with the same dimensions: 1 to 4 parallel tracks with no points between them (see kisStationTrackStart),
// each with a platform on its left, k_kisStationPlatformInset shorter than its track at each end. Between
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
inline float kisStationTrackX(uint32_t iTrack)
{
    return -(float)iTrack * k_kisStationTrackSpacing;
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
// across its platforms and building, each as long as the track whose platform it is. Returns how many.
//--------------------------------------------------------------------------
inline uint32_t kisStationFootprintLines(kisTrackPieceType type, float spacing, kisStationLine lines_out[k_kisStationMaxFootprintLines])
{
    const uint32_t nTracks = kisStationPlatformTracks(type);
    KIS_ASSERT(nTracks > 0);
    uint32_t n = 0;
    for(uint32_t iTrack = 0; iTrack < nTracks; ++iTrack)
    {
        const float x = kisStationTrackX(iTrack);
        lines_out[n++] = kisStationLine{x, (float)iTrack * k_kisStationTrackStagger, (float)iTrack * k_kisStationTrackStagger + kisTrackPieceLineLength(type, iTrack)};

        // Across its platform: to the next track, as long as that track, or out to the side's edge.
        const bool bSide = iTrack + 1 == nTracks;
        const float width = bSide ? k_kisStationSideWidth : k_kisStationTrackSpacing;
        const uint32_t nSteps = (uint32_t)ceilf(width / spacing);
        const uint32_t iAlong = bSide ? iTrack : iTrack + 1;
        const float y0 = (float)iAlong * k_kisStationTrackStagger;
        const float y1 = y0 + kisTrackPieceLineLength(type, iAlong);
        for(uint32_t i = 1; i < (bSide ? nSteps + 1 : nSteps); ++i)
        {
            KIS_ASSERT(n < k_kisStationMaxFootprintLines);
            lines_out[n++] = kisStationLine{x - width * (float)i / (float)nSteps, y0, y1};
        }
    }
    return n;
}

//--------------------------------------------------------------------------
// The middle of a station, in its own frame: halfway along it, halfway across from its first track to
// its side's edge.
//--------------------------------------------------------------------------
inline kisVec2 kisStationLocalMiddle(kisTrackPieceType type)
{
    const uint32_t nTracks = kisStationPlatformTracks(type);
    const float xMin = kisStationTrackX(nTracks - 1) - k_kisStationSideWidth;
    return kisVec2(0.5f * xMin, 0.5f * k_kisTrackUnit * (float)k_kisStationUnits);
}
