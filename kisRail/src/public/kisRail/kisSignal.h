#pragma once

#include <kisEngine/kisWorld.h>
#include <kisRail/kisSignalAspect.h>

//--------------------------------------------------------------------------
// A four-aspect colour-light signal in the world: the signal/signal.kmesh model, and per lamp a lit
// and a dark emissive material that its lamp instance switches between.
//--------------------------------------------------------------------------
struct kisSignal
{
    kisEntityHandle m_entity = k_kisInvalidEntity;
    kisMaterialHandle m_litMaterials[(uint32_t)kisSignalLamp::Count];
    kisMaterialHandle m_darkMaterials[(uint32_t)kisSignalLamp::Count];
    kisSignalAspect m_aspect = kisSignalAspect::Red;
};

//--------------------------------------------------------------------------
// Adds a signal to the world, showing red. Returns false, and logs why, if its model cannot be
// loaded or is not the expected one.
//--------------------------------------------------------------------------
bool kisSignalCreate(kisWorld& world, const kisTransform& transform, kisSignal& signal_out);

//--------------------------------------------------------------------------
// Removes the signal from the world and frees its materials.
//--------------------------------------------------------------------------
void kisSignalDestroy(kisWorld& world, kisSignal& signal);

//--------------------------------------------------------------------------
// Lights the lamps of the aspect and darkens the others.
//--------------------------------------------------------------------------
void kisSignalSetAspect(kisWorld& world, kisSignal& signal, kisSignalAspect aspect);
