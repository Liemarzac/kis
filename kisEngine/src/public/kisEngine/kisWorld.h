#pragma once

#include <kisEngine/kisCamera.h>
#include <kisEngine/kisTransform.h>
#include <kisGraphics/kisGraphics.h>

struct kisGameInterface;
struct kisWorld;

//--------------------------------------------------------------------------
// An object of the world: a model drawn where its transform puts it.
//--------------------------------------------------------------------------
struct kisEntityHandle
{
    uint32_t m_index;
};

const kisEntityHandle k_kisInvalidEntity = {UINT32_MAX};
const uint32_t k_kisWorldMaxEntities = 256;

//--------------------------------------------------------------------------
// Creates the world and starts the game in it. kisCore and kisGraphics must be initialized; the
// world allocates with kisMemTag::App.
//--------------------------------------------------------------------------
kisWorld* kisWorldCreate(const kisGameInterface* game);

//--------------------------------------------------------------------------
// Shuts the game down, then removes what is left in the world and frees it.
//--------------------------------------------------------------------------
void kisWorldDestroy(kisWorld* world);

//--------------------------------------------------------------------------
// Advances the game by dt seconds, then gives kisGraphics the camera and every entity's transform.
// Call it once per frame, before kisGraphicsRender.
//--------------------------------------------------------------------------
void kisWorldUpdate(kisWorld* world, float dt);

//--------------------------------------------------------------------------
// Adds an entity drawing the built .kmesh at path, relative to the data folder. Returns
// k_kisInvalidEntity, and logs why, if the model cannot be loaded.
//--------------------------------------------------------------------------
kisEntityHandle kisWorldAddModel(kisWorld& world, const char* path, const kisTransform& transform);

//--------------------------------------------------------------------------
// Removes the entity and destroys its model.
//--------------------------------------------------------------------------
void kisWorldRemoveEntity(kisWorld& world, kisEntityHandle entity);

//--------------------------------------------------------------------------
//--------------------------------------------------------------------------
kisTransform& kisWorldGetTransform(kisWorld& world, kisEntityHandle entity);
kisModel& kisWorldGetModel(kisWorld& world, kisEntityHandle entity);
kisCamera& kisWorldGetCamera(kisWorld& world);
