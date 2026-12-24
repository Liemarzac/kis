#include <kisRail/kisSignal.h>

#include <kisCore/kisCore.h>

//--------------------------------------------------------------------------
// Submeshes of signal/signal.kmesh, in the order of the objects in data/signal/signal.blend.
//--------------------------------------------------------------------------
enum kisSignalSubmesh : uint32_t
{
    kisSignalSubmesh_Body,
    kisSignalSubmesh_FirstLamp,     // Then one per kisSignalLamp, in its order.
    kisSignalSubmesh_IdPlate = kisSignalSubmesh_FirstLamp + (uint32_t)kisSignalLamp::Count,
    kisSignalSubmesh_Count
};

const float k_kisSignalLampLitIntensity = 1.6f;
const float k_kisSignalLampDarkIntensity = 0.12f;

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
bool kisSignalCreate(kisWorld& world, const kisTransform& transform, kisSignal& signal_out)
{
    const kisEntityHandle entity = kisWorldAddModel(world, "signal/signal.kmesh", transform);
    if(entity.m_index == k_kisInvalidEntity.m_index)
    {
        return false;
    }

    kisModel& model = kisWorldGetModel(world, entity);
    if(model.m_meshHandles.num() != kisSignalSubmesh_Count)
    {
        kisLogError("signal/signal.kmesh: %u submeshes, expected %u", model.m_meshHandles.num(), (uint32_t)kisSignalSubmesh_Count);
        kisWorldRemoveEntity(world, entity);
        return false;
    }

    signal_out.m_entity = entity;
    for(uint32_t iLamp = 0; iLamp < (uint32_t)kisSignalLamp::Count; ++iLamp)
    {
        const kisTextureHandle texture = kisGraphicsGetMaterialTexture(model.m_materialHandles[kisSignalSubmesh_FirstLamp + iLamp]);
        signal_out.m_litMaterials[iLamp] = kisGraphicsCreateEmissiveMaterial(texture, k_kisSignalLampLitIntensity);
        signal_out.m_darkMaterials[iLamp] = kisGraphicsCreateEmissiveMaterial(texture, k_kisSignalLampDarkIntensity);
    }

    kisSignalSetAspect(world, signal_out, kisSignalAspect::Red);
    return true;
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisSignalDestroy(kisWorld& world, kisSignal& signal)
{
    // The lamp instances go with the entity's model; the materials they were given are the signal's.
    kisWorldRemoveEntity(world, signal.m_entity);
    for(uint32_t iLamp = 0; iLamp < (uint32_t)kisSignalLamp::Count; ++iLamp)
    {
        kisGraphicsDestroyMaterial(signal.m_litMaterials[iLamp]);
        kisGraphicsDestroyMaterial(signal.m_darkMaterials[iLamp]);
    }
    signal.m_entity = k_kisInvalidEntity;
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisSignalSetAspect(kisWorld& world, kisSignal& signal, kisSignalAspect aspect)
{
    kisModel& model = kisWorldGetModel(world, signal.m_entity);
    for(uint32_t iLamp = 0; iLamp < (uint32_t)kisSignalLamp::Count; ++iLamp)
    {
        kisMeshInstance& instance = kisGraphicsGetMeshInstance(model.m_meshInstanceHandles[kisSignalSubmesh_FirstLamp + iLamp]);
        const bool bLit = kisSignalIsLampLit(aspect, (kisSignalLamp)iLamp);
        instance.m_materialHandle = bLit ? signal.m_litMaterials[iLamp] : signal.m_darkMaterials[iLamp];
    }
    signal.m_aspect = aspect;
}
