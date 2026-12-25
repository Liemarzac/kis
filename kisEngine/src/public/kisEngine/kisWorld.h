#pragma once

#include <kisEngine/kisCamera.h>
#include <kisEngine/kisInput.h>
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
const uint32_t k_kisWorldMaxEntities = 512;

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
// Advances the game by dt seconds, then gives kisGraphics the camera and every entity's transform, and
// forgets this frame's input events. Call it once per frame, before kisGraphicsRender.
//--------------------------------------------------------------------------
void kisWorldUpdate(kisWorld* world, float dt);

//--------------------------------------------------------------------------
// Adds an entity drawing the built .kmesh at path, relative to the data folder. Entities drawing the
// same path share one copy of its meshes, materials and textures, loaded with the first of them and
// freed with the last; each has its own mesh instances. Returns k_kisInvalidEntity, and logs why, if
// the model cannot be loaded.
//--------------------------------------------------------------------------
kisEntityHandle kisWorldAddModel(kisWorld& world, const char* path, const kisTransform& transform);

//--------------------------------------------------------------------------
// Removes the entity and its mesh instances, and destroys its model if no other entity uses it.
//--------------------------------------------------------------------------
void kisWorldRemoveEntity(kisWorld& world, kisEntityHandle entity);

//--------------------------------------------------------------------------
// The entity's model: its own instances, and the meshes, materials and textures it shares with every
// entity of the same path. Change an instance's material rather than a shared material.
//--------------------------------------------------------------------------
kisTransform& kisWorldGetTransform(kisWorld& world, kisEntityHandle entity);
kisModel& kisWorldGetModel(kisWorld& world, kisEntityHandle entity);
kisCamera& kisWorldGetCamera(kisWorld& world);

//--------------------------------------------------------------------------
// The player's input this frame; the engine fills it from the app's events.
//--------------------------------------------------------------------------
kisInput& kisWorldGetInput(kisWorld& world);

//--------------------------------------------------------------------------
// Pixels per point of the screen the world is drawn on (2 on Retina screens); the app sets it. User
// interfaces are sized in points. 1 until set.
//--------------------------------------------------------------------------
void kisWorldSetContentScale(kisWorld& world, float contentScale);
float kisWorldGetContentScale(const kisWorld& world);

//--------------------------------------------------------------------------
// The height in points at the top of the view the screen covers (a phone's status bar and camera): the
// user interface stays below it. 0 unless the app sets it.
//--------------------------------------------------------------------------
void kisWorldSetTopInset(kisWorld& world, float topInset);
float kisWorldGetTopInset(const kisWorld& world);

//--------------------------------------------------------------------------
// The ray from the camera through a point of the view, as kisCameraRay, for the aspect ratio of the
// image kisGraphics draws.
//--------------------------------------------------------------------------
void kisWorldViewRay(const kisWorld& world, kisVec2 viewPoint, kisVec3& origin_out, kisVec3& direction_out);
