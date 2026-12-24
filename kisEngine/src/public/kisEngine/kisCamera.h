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

//--------------------------------------------------------------------------
// The ray from the camera through a point of the view, (0, 0) at its top left and (1, 1) at its bottom
// right, for a view of this aspect ratio (width / height). direction_out is normalized.
//--------------------------------------------------------------------------
inline void kisCameraRay(const kisCamera& camera, float aspect, kisVec2 viewPoint, kisVec3& origin_out, kisVec3& direction_out)
{
    const kisVec3 forward = glm::normalize(camera.m_target - camera.m_position);
    const kisVec3 right = glm::normalize(glm::cross(forward, kisVec3(0.0f, 0.0f, 1.0f)));
    const kisVec3 up = glm::cross(right, forward);
    const float tanHalfFov = tanf(camera.m_fovY * 0.5f);
    const float x = (viewPoint.x * 2.0f - 1.0f) * tanHalfFov * aspect;
    const float y = (1.0f - viewPoint.y * 2.0f) * tanHalfFov;
    origin_out = camera.m_position;
    direction_out = glm::normalize(forward + right * x + up * y);
}

//--------------------------------------------------------------------------
// Where the ray meets the horizontal plane at height z, if it goes towards it.
//--------------------------------------------------------------------------
inline bool kisRayHitHorizontalPlane(const kisVec3& origin, const kisVec3& direction, float z, kisVec3& hit_out)
{
    if(fabsf(direction.z) < 1e-6f)
    {
        return false;
    }
    const float t = (z - origin.z) / direction.z;
    if(t <= 0.0f)
    {
        return false;
    }
    hit_out = origin + direction * t;
    return true;
}
