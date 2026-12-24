#include <kisEngine/kisWorld.h>
#include <kisEngine/kisGame.h>

#include <kisCore/kisCore.h>
#include <kisCore/kisFixedArray.h>
#include <kisCore/kisMem.h>

#include <new>

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
struct kisEntity
{
    kisTransform m_transform;
    kisModel m_model;
    bool m_bActive;
};

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
struct kisWorld
{
    kisFixedArray<kisEntity, k_kisWorldMaxEntities> m_entities;   // Inactive ones are free slots.
    kisCamera m_camera;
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

    if(index == world.m_entities.num())
    {
        if(index == k_kisWorldMaxEntities)
        {
            kisLogError("kisWorld: no room for %s, the world has %u entities already", path, k_kisWorldMaxEntities);
            return k_kisInvalidEntity;
        }

        // A new slot: its storage is raw, so construct the entity in it.
        new (&world.m_entities.add()) kisEntity();
    }

    kisEntity& entity = world.m_entities[index];
    if(!kisGraphicsLoadModel(path, entity.m_model))
    {
        return k_kisInvalidEntity;
    }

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
    kisGraphicsDestroyModel(entity.m_model);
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
