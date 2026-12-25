#pragma once

#include <kisEngine/kisCamera.h>
#include <kisEngine/kisInput.h>

//--------------------------------------------------------------------------
// A camera orbiting a point of the ground, as a builder looks over a layout: it stays at m_distance from
// m_target, at m_pitch above the ground, from the direction m_yaw (radians anticlockwise from +X, from
// the target towards the camera). kisCameraOrbitUpdate moves it with the player's gestures and keys:
// - pan (kisInput::m_pan) drags the ground with the view, and W A S D or the arrow keys move over it;
// - zoom (kisInput::m_zoom) brings it nearer, between m_minDistance and m_maxDistance, and so do + and -;
// - rotate (kisInput::m_rotate) turns the ground with the view, and so do Q and E.
// The target stays inside m_boundsMin to m_boundsMax.
//--------------------------------------------------------------------------
struct kisCameraOrbit
{
    kisVec3 m_target = kisVec3(0.0f);
    float m_distance = 100.0f;
    float m_yaw = -0.5f * (float)k_kisPI;          // From the south.
    float m_pitch = 0.25f * (float)k_kisPI;
    float m_minDistance = 30.0f;
    float m_maxDistance = 600.0f;
    kisVec2 m_boundsMin = kisVec2(-1000.0f);
    kisVec2 m_boundsMax = kisVec2(1000.0f);
    float m_keyPanSpeed = 0.8f;                     // View heights per second.
    float m_keyRotateSpeed = 0.5f * (float)k_kisPI; // Radians per second.
    float m_keyZoomSpeed = 2.0f;                    // Times nearer per second.
    float m_turnLeft = 0.0f;                        // Still to turn, from kisCameraOrbitTurn.
    float m_turnRate = 8.0f;                        // How fast it does: the share of it per second.
};

//--------------------------------------------------------------------------
// The orbit that puts the camera where it is.
//--------------------------------------------------------------------------
inline void kisCameraOrbitFromCamera(const kisCamera& camera, kisCameraOrbit& orbit)
{
    const kisVec3 offset = camera.m_position - camera.m_target;
    orbit.m_target = camera.m_target;
    orbit.m_distance = glm::length(offset);
    orbit.m_pitch = asinf(offset.z / orbit.m_distance);
    orbit.m_yaw = atan2f(offset.y, offset.x);
}

//--------------------------------------------------------------------------
// Puts the camera where the orbit says.
//--------------------------------------------------------------------------
inline void kisCameraOrbitApply(const kisCameraOrbit& orbit, kisCamera& camera)
{
    const float horizontal = cosf(orbit.m_pitch);
    const kisVec3 offset(cosf(orbit.m_yaw) * horizontal, sinf(orbit.m_yaw) * horizontal, sinf(orbit.m_pitch));
    camera.m_target = orbit.m_target;
    camera.m_position = orbit.m_target + offset * orbit.m_distance;
}

//--------------------------------------------------------------------------
// The directions on the ground the camera looks along (forward) and to its right.
//--------------------------------------------------------------------------
inline void kisCameraOrbitGroundAxes(const kisCameraOrbit& orbit, kisVec3& forward_out, kisVec3& right_out)
{
    forward_out = kisVec3(-cosf(orbit.m_yaw), -sinf(orbit.m_yaw), 0.0f);
    right_out = kisVec3(-sinf(orbit.m_yaw), cosf(orbit.m_yaw), 0.0f);
}

//--------------------------------------------------------------------------
// The axis of a pair of keys held down: +1, -1 or 0.
//--------------------------------------------------------------------------
inline float kisCameraOrbitKeyAxis(const kisInput& input, uint32_t positive, uint32_t positive2, uint32_t negative, uint32_t negative2)
{
    float axis = 0.0f;
    axis += kisInputKeyDown(input, positive) || kisInputKeyDown(input, positive2) ? 1.0f : 0.0f;
    axis -= kisInputKeyDown(input, negative) || kisInputKeyDown(input, negative2) ? 1.0f : 0.0f;
    return axis;
}

//--------------------------------------------------------------------------
// Turns the view's content by an angle, in radians anticlockwise, smoothly over the next updates.
//--------------------------------------------------------------------------
inline void kisCameraOrbitTurn(kisCameraOrbit& orbit, float angle)
{
    orbit.m_turnLeft += angle;
}

//--------------------------------------------------------------------------
// Moves the orbit with this frame's input, dt seconds long, for a camera with this vertical field of
// view.
//--------------------------------------------------------------------------
inline void kisCameraOrbitUpdate(kisCameraOrbit& orbit, const kisInput& input, float dt, float fovY)
{
    // Zoom first, so a pan in the same frame moves by the new scale.
    float zoom = input.m_zoom;
    const float keyZoom = kisCameraOrbitKeyAxis(input, '=', '+', '-', '_');
    zoom *= powf(orbit.m_keyZoomSpeed, keyZoom * dt);
    if(zoom > 0.0f)
    {
        orbit.m_distance /= zoom;
    }
    orbit.m_distance = glm::clamp(orbit.m_distance, orbit.m_minDistance, orbit.m_maxDistance);

    // Turning the view's content anticlockwise turns the camera the other way round the target.
    orbit.m_yaw -= input.m_rotate;
    const float turn = fabsf(orbit.m_turnLeft) < 1e-3f ? orbit.m_turnLeft : orbit.m_turnLeft * (1.0f - expf(-orbit.m_turnRate * dt));
    orbit.m_yaw -= turn;
    orbit.m_turnLeft -= turn;
    orbit.m_yaw += kisCameraOrbitKeyAxis(input, 'q', 'q', 'e', 'e') * orbit.m_keyRotateSpeed * dt;

    // A view height covers this much ground across, and more along, foreshortened by the pitch.
    const float viewHeight = 2.0f * orbit.m_distance * tanf(fovY * 0.5f);
    const float along = viewHeight / glm::max(sinf(orbit.m_pitch), 0.1f);
    kisVec3 forward, right;
    kisCameraOrbitGroundAxes(orbit, forward, right);

    // Dragging the content right brings what was on the left to the middle; down, what was ahead.
    kisVec2 pan = input.m_pan;
    pan.x -= kisCameraOrbitKeyAxis(input, 'd', k_kisKeyRight, 'a', k_kisKeyLeft) * orbit.m_keyPanSpeed * dt;
    pan.y += kisCameraOrbitKeyAxis(input, 'w', k_kisKeyUp, 's', k_kisKeyDown) * orbit.m_keyPanSpeed * dt;
    orbit.m_target += -right * (pan.x * viewHeight) + forward * (pan.y * along);
    orbit.m_target.x = glm::clamp(orbit.m_target.x, orbit.m_boundsMin.x, orbit.m_boundsMax.x);
    orbit.m_target.y = glm::clamp(orbit.m_target.y, orbit.m_boundsMin.y, orbit.m_boundsMax.y);
}
