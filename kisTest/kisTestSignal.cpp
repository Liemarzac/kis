#include "UnitCpp/UnitCpp.h"
#include <kisRail/kisSignalAspect.h>

//--------------------------------------------------------------------------
// The lamps each aspect of a UK four-aspect signal lights, bottom to top: red, yellow, green, top
// yellow.
//--------------------------------------------------------------------------
TEST(Signal, LampsLitPerAspect)
{
    const bool expected[(uint32_t)kisSignalAspect::Count][(uint32_t)kisSignalLamp::Count] = {
        {true,  false, false, false},   // Red
        {false, true,  false, false},   // Yellow
        {false, true,  false, true},    // Double yellow
        {false, false, true,  false},   // Green
    };

    for(uint32_t iAspect = 0; iAspect < (uint32_t)kisSignalAspect::Count; ++iAspect)
    {
        for(uint32_t iLamp = 0; iLamp < (uint32_t)kisSignalLamp::Count; ++iLamp)
        {
            TEST_EQUAL(kisSignalIsLampLit((kisSignalAspect)iAspect, (kisSignalLamp)iLamp), expected[iAspect][iLamp]);
        }
    }
}
