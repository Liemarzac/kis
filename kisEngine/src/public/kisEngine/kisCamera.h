#pragma once

#include <kisCore/kisMath.h>

//--------------------------------------------------------------------------
// What the world is seen from: a perspective camera at a position, looking at a target, Z up.
//--------------------------------------------------------------------------
struct kisCamera
{
    kisVec3 m_position = kisVec3(0.0f, -10.0f, 2.0f);
    kisVec3 m_target = kisVec3(0.0f, 0.0f, 2.0f);
    float m_fovY = kisDegToRad(45.0f);      // Vertical field of view, radians.
    float m_nearZ = 0.1f;
    float m_farZ = 1000.0f;
};

//--------------------------------------------------------------------------
// The matrix taking the world to the camera's space.
//--------------------------------------------------------------------------
inline kisMatrix4 kisCameraViewMatrix(const kisCamera& camera)
{
    return glm::lookAt(camera.m_position, camera.m_target, kisVec3(0.0f, 0.0f, 1.0f));
}
