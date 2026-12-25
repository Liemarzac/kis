#include <kisEngine/kisWorld.h>
#include <kisEngine/kisGame.h>

#include <kisCore/kisCore.h>
#include <kisCore/kisFixedArray.h>
#include <kisCore/kisMem.h>
#include <kisCore/kisStringANSIStatic.h>

#include <new>

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
struct kisEntity
{
    kisTransform m_transform;
    kisModel m_model;           // The shared model's handles, and this entity's own instances.
    uint32_t m_modelIndex;      // In kisWorld::m_models.
    bool m_bActive;
};

const uint32_t k_kisWorldMaxModels = 64;
const uint32_t k_kisWorldMaxModelPath = 256;

//--------------------------------------------------------------------------
// A .kmesh loaded once and shared by every entity drawing it: its meshes, materials and textures,
// but no instances. Freed when its last entity is removed.
//--------------------------------------------------------------------------
struct kisWorldModel
{
    kisStringANSIStatic<k_kisWorldMaxModelPath> m_path;
    kisModel m_model;
    uint32_t m_nEntities;       // 0: a free slot.
};

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
struct kisWorld
{
    kisFixedArray<kisEntity, k_kisWorldMaxEntities> m_entities;   // Inactive ones are free slots.
    kisFixedArray<kisWorldModel, k_kisWorldMaxModels> m_models;    // Unused ones are free slots.
    kisCamera m_camera;
    kisInput m_input;
    float m_contentScale = 1.0f;
    float m_topInset = 0.0f;
    const kisGameInterface* m_game;
};

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
kisWorld* kisWorldCreate(const kisGameInterface* game)
{
    kisWorld* world = KIS_NEW(kisMemTag::App, "world") kisWorld();
    world->m_game = game;
    if(game != nullptr && game->m_init != nullptr)
    {
        game->m_init(*world);
    }
    return world;
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisWorldDestroy(kisWorld* world)
{
    if(world->m_game != nullptr && world->m_game->m_shutdown != nullptr)
    {
        world->m_game->m_shutdown(*world);
    }

    for(uint32_t i = 0; i < world->m_entities.num(); ++i)
    {
        if(world->m_entities[i].m_bActive)
        {
            kisWorldRemoveEntity(*world, kisEntityHandle{.m_index = i});
        }
    }

    for(const kisWorldModel& model : world->m_models)
    {
        KIS_ASSERT(model.m_nEntities == 0);
    }

    KIS_DELETE(world);
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisWorldUpdate(kisWorld* world, float dt)
{
    if(world->m_game != nullptr && world->m_game->m_update != nullptr)
    {
        world->m_game->m_update(*world, dt);
    }

    const kisCamera& camera = world->m_camera;
    kisGraphicsSetCamera(kisCameraViewMatrix(camera), camera.m_fovY, camera.m_nearZ, camera.m_farZ);

    for(kisEntity& entity : world->m_entities)
    {
        if(entity.m_bActive)
        {
            kisGraphicsSetModelOrientation(entity.m_model, kisTransformToMatrix(entity.m_transform));
        }
    }

    kisInputEndFrame(world->m_input);
}

//--------------------------------------------------------------------------
// The index in world.m_models of the model at path, loading it if no entity uses it yet. Returns
// UINT32_MAX, and logs why, if it cannot be loaded.
//--------------------------------------------------------------------------
static uint32_t kisWorldAcquireModel(kisWorld& world, const char* path)
{
    uint32_t iFree = UINT32_MAX;
    for(uint32_t i = 0; i < world.m_models.num(); ++i)
    {
        kisWorldModel& model = world.m_models[i];
        if(model.m_nEntities > 0 && model.m_path == path)
        {
            ++model.m_nEntities;
            return i;
        }
        if(model.m_nEntities == 0 && iFree == UINT32_MAX)
        {
            iFree = i;
        }
    }

    if(strlen(path) >= k_kisWorldMaxModelPath)
    {
        kisLogError("kisWorld: model path too long: %s", path);
        return UINT32_MAX;
    }

    if(iFree == UINT32_MAX)
    {
        if(world.m_models.num() == k_kisWorldMaxModels)
        {
            kisLogError("kisWorld: no room for %s, the world has %u models already", path, k_kisWorldMaxModels);
            return UINT32_MAX;
        }

        // A new slot: its storage is raw, so construct the model in it.
        iFree = world.m_models.num();
        new (&world.m_models.add()) kisWorldModel();
    }

    kisWorldModel& model = world.m_models[iFree];
    if(!kisGraphicsLoadModel(path, model.m_model))
    {
        return UINT32_MAX;
    }

    // Entities add their own instances: drop the ones loading made.
    for(kisMeshInstanceHandle instance : model.m_model.m_meshInstanceHandles)
    {
        kisGraphicsRemoveMeshInstance(instance);
    }
    model.m_model.m_meshInstanceHandles.deallocate();

    model.m_path.clear();
    model.m_path.concat("%s", path);
    model.m_nEntities = 1;
    return iFree;
}

//--------------------------------------------------------------------------
// One entity less uses the model; the last one destroys it.
//--------------------------------------------------------------------------
static void kisWorldReleaseModel(kisWorld& world, uint32_t index)
{
    kisWorldModel& model = world.m_models[index];
    KIS_ASSERT(model.m_nEntities > 0);
    if(--model.m_nEntities == 0)
    {
        kisGraphicsDestroyModel(model.m_model);
        model.m_path.clear();
    }
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
kisEntityHandle kisWorldAddModel(kisWorld& world, const char* path, const kisTransform& transform)
{
    uint32_t index = 0;
    while(index < world.m_entities.num() && world.m_entities[index].m_bActive)
    {
        ++index;
    }

    if(index == k_kisWorldMaxEntities)
    {
        kisLogError("kisWorld: no room for %s, the world has %u entities already", path, k_kisWorldMaxEntities);
        return k_kisInvalidEntity;
    }

    const uint32_t modelIndex = kisWorldAcquireModel(world, path);
    if(modelIndex == UINT32_MAX)
    {
        return k_kisInvalidEntity;
    }

    if(index == world.m_entities.num())
    {
        // A new slot: its storage is raw, so construct the entity in it.
        new (&world.m_entities.add()) kisEntity();
    }

    // The entity's model: the shared model's handles, and an instance of each of its meshes.
    const kisModel& shared = world.m_models[modelIndex].m_model;
    kisEntity& entity = world.m_entities[index];
    entity.m_model.m_meshHandles.add(shared.m_meshHandles.dataPointer(), shared.m_meshHandles.num());
    entity.m_model.m_materialHandles.add(shared.m_materialHandles.dataPointer(), shared.m_materialHandles.num());
    entity.m_model.m_textureHandles.add(shared.m_textureHandles.dataPointer(), shared.m_textureHandles.num());
    for(uint32_t iMesh = 0; iMesh < shared.m_meshHandles.num(); ++iMesh)
    {
        entity.m_model.m_meshInstanceHandles.add(kisGraphicsAddMeshInstance(shared.m_meshHandles[iMesh], shared.m_materialHandles[iMesh], kisRenderLayer::Scene));
    }

    entity.m_modelIndex = modelIndex;
    entity.m_transform = transform;
    entity.m_bActive = true;
    kisGraphicsSetModelOrientation(entity.m_model, kisTransformToMatrix(transform));
    return kisEntityHandle{.m_index = index};
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisWorldRemoveEntity(kisWorld& world, kisEntityHandle handle)
{
    kisEntity& entity = world.m_entities[handle.m_index];
    KIS_ASSERT(entity.m_bActive);

    // Only the instances are the entity's own; the rest goes with the shared model.
    for(kisMeshInstanceHandle instance : entity.m_model.m_meshInstanceHandles)
    {
        kisGraphicsRemoveMeshInstance(instance);
    }
    entity.m_model.m_meshHandles.deallocate();
    entity.m_model.m_materialHandles.deallocate();
    entity.m_model.m_meshInstanceHandles.deallocate();
    entity.m_model.m_textureHandles.deallocate();

    kisWorldReleaseModel(world, entity.m_modelIndex);
    entity.m_bActive = false;
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
kisTransform& kisWorldGetTransform(kisWorld& world, kisEntityHandle handle)
{
    KIS_ASSERT(world.m_entities[handle.m_index].m_bActive);
    return world.m_entities[handle.m_index].m_transform;
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
kisModel& kisWorldGetModel(kisWorld& world, kisEntityHandle handle)
{
    KIS_ASSERT(world.m_entities[handle.m_index].m_bActive);
    return world.m_entities[handle.m_index].m_model;
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
kisCamera& kisWorldGetCamera(kisWorld& world)
{
    return world.m_camera;
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
kisInput& kisWorldGetInput(kisWorld& world)
{
    return world.m_input;
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisWorldViewRay(const kisWorld& world, kisVec2 viewPoint, kisVec3& origin_out, kisVec3& direction_out)
{
    uint32_t width, height;
    kisGraphicsGetViewSize(width, height);
    const float aspect = width > 0 && height > 0 ? (float)width / (float)height : 1.0f;
    kisCameraRay(world.m_camera, aspect, viewPoint, origin_out, direction_out);
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisWorldSetContentScale(kisWorld& world, float contentScale)
{
    world.m_contentScale = contentScale > 0.0f ? contentScale : 1.0f;
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
float kisWorldGetContentScale(const kisWorld& world)
{
    return world.m_contentScale;
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
void kisWorldSetTopInset(kisWorld& world, float topInset)
{
    world.m_topInset = topInset;
}

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
float kisWorldGetTopInset(const kisWorld& world)
{
    return world.m_topInset;
}
