#pragma once

#include <stdint.h>

//--------------------------------------------------------------------------
// What a UK four-aspect colour-light signal shows, from most to least restrictive.
//--------------------------------------------------------------------------
enum class kisSignalAspect : uint32_t
{
    Red,
    Yellow,
    DoubleYellow,
    Green,
    Count
};

//--------------------------------------------------------------------------
// The signal's lamps, bottom to top as on the head.
//--------------------------------------------------------------------------
enum class kisSignalLamp : uint32_t
{
    Red,
    Yellow,
    Green,
    YellowTop,      // Lit with Yellow for a double yellow.
    Count
};

//--------------------------------------------------------------------------
// Whether the lamp is lit when the signal shows the aspect.
//--------------------------------------------------------------------------
inline bool kisSignalIsLampLit(kisSignalAspect aspect, kisSignalLamp lamp)
{
    switch(lamp)
    {
        case kisSignalLamp::Red:        return aspect == kisSignalAspect::Red;
        case kisSignalLamp::Yellow:     return aspect == kisSignalAspect::Yellow || aspect == kisSignalAspect::DoubleYellow;
        case kisSignalLamp::Green:      return aspect == kisSignalAspect::Green;
        case kisSignalLamp::YellowTop:  return aspect == kisSignalAspect::DoubleYellow;
        default:                        return false;
    }
}
