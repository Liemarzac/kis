#pragma once

#include <kisCore/kisMath.h>

//--------------------------------------------------------------------------
// Where an object is in the world: scaled, then rotated, then moved to its position. Units are
// metres, Z is up.
//--------------------------------------------------------------------------
struct kisTransform
{
    kisVec3 m_position = kisVec3(0.0f);
    kisQuat m_rotation = kisQuat(1.0f, 0.0f, 0.0f, 0.0f);
    kisVec3 m_scale = kisVec3(1.0f);
};

//--------------------------------------------------------------------------
// The matrix taking the object's local space to the world.
//--------------------------------------------------------------------------
inline kisMatrix4 kisTransformToMatrix(const kisTransform& transform)
{
    return glm::translate(kisMatrix4(1.0f), transform.m_position) * glm::mat4_cast(transform.m_rotation) * glm::scale(kisMatrix4(1.0f), transform.m_scale);
}

//--------------------------------------------------------------------------
// A rotation of the angle, in radians, around Z: turns an object on the ground.
//--------------------------------------------------------------------------
inline kisQuat kisQuatFromYaw(float yaw)
{
    return glm::angleAxis(yaw, kisVec3(0.0f, 0.0f, 1.0f));
}
