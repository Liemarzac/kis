#include "UnitCpp/UnitCpp.h"
#include <kisEngine/kisCameraOrbit.h>

//--------------------------------------------------------------------------
// A camera south of its target, looking north and down.
//--------------------------------------------------------------------------
static kisCameraOrbit southOrbit()
{
    kisCamera camera;
    camera.m_target = kisVec3(10.0f, 20.0f, 0.0f);
    camera.m_position = kisVec3(10.0f, -80.0f, 100.0f);
    kisCameraOrbit orbit;
    kisCameraOrbitFromCamera(camera, orbit);
    return orbit;
}

//--------------------------------------------------------------------------
// The orbit taken from a camera puts it back where it was.
//--------------------------------------------------------------------------
TEST(CameraOrbit, FromCameraAndBack)
{
    const kisCameraOrbit orbit = southOrbit();
    TEST_APPROX_EQUAL(orbit.m_distance, sqrtf(2.0f) * 100.0f, 1e-3f);
    TEST_APPROX_EQUAL(orbit.m_pitch, (float)k_kisPI * 0.25f, 1e-5f);
    TEST_APPROX_EQUAL(orbit.m_yaw, -(float)k_kisPI * 0.5f, 1e-5f);
    kisCamera camera;
    kisCameraOrbitApply(orbit, camera);
    TEST_APPROX_EQUAL(glm::distance(camera.m_position, kisVec3(10.0f, -80.0f, 100.0f)), 0.0f, 1e-3f);
    TEST_APPROX_EQUAL(glm::distance(camera.m_target, kisVec3(10.0f, 20.0f, 0.0f)), 0.0f, 1e-3f);
}

//--------------------------------------------------------------------------
// Dragging the view's content right moves the target west, for a camera looking north; down, north;
// keys move it too, and it stays in its bounds.
//--------------------------------------------------------------------------
TEST(CameraOrbit, Pan)
{
    kisCameraOrbit orbit = southOrbit();
    kisInput input;
    kisInputPan(input, 0.5f, 0.0f);
    kisCameraOrbitUpdate(orbit, input, 0.0f, 1.0f);
    TEST_TRUE(orbit.m_target.x < 10.0f);
    TEST_APPROX_EQUAL(orbit.m_target.y, 20.0f, 1e-3f);

    orbit = southOrbit();
    input = kisInput();
    kisInputPan(input, 0.0f, 0.5f);
    kisCameraOrbitUpdate(orbit, input, 0.0f, 1.0f);
    TEST_APPROX_EQUAL(orbit.m_target.x, 10.0f, 1e-3f);
    TEST_TRUE(orbit.m_target.y > 20.0f);

    orbit = southOrbit();
    input = kisInput();
    kisInputKeyState(input, 'D', true);
    kisCameraOrbitUpdate(orbit, input, 0.5f, 1.0f);
    TEST_TRUE(orbit.m_target.x > 10.0f);
    kisInputKeyState(input, 'd', false);
    TEST_FALSE(kisInputKeyDown(input, 'd'));

    orbit = southOrbit();
    orbit.m_boundsMax = kisVec2(12.0f, 25.0f);
    input = kisInput();
    kisInputPan(input, -5.0f, 5.0f);
    kisCameraOrbitUpdate(orbit, input, 0.0f, 1.0f);
    TEST_APPROX_EQUAL(orbit.m_target.x, 12.0f, 1e-5f);
    TEST_APPROX_EQUAL(orbit.m_target.y, 25.0f, 1e-5f);
}

//--------------------------------------------------------------------------
// Zooming in brings the camera nearer, within its limits; rotating keeps its distance and target.
//--------------------------------------------------------------------------
TEST(CameraOrbit, ZoomAndRotate)
{
    kisCameraOrbit orbit = southOrbit();
    const float distance = orbit.m_distance;
    kisInput input;
    kisInputZoom(input, 2.0f);
    kisCameraOrbitUpdate(orbit, input, 0.0f, 1.0f);
    TEST_APPROX_EQUAL(orbit.m_distance, distance * 0.5f, 1e-3f);

    kisInputZoom(input, 100.0f);
    kisCameraOrbitUpdate(orbit, input, 0.0f, 1.0f);
    TEST_APPROX_EQUAL(orbit.m_distance, orbit.m_minDistance, 1e-5f);

    orbit = southOrbit();
    input = kisInput();
    kisInputRotate(input, 0.5f);
    kisCameraOrbitUpdate(orbit, input, 0.0f, 1.0f);
    TEST_APPROX_EQUAL(orbit.m_yaw, -(float)k_kisPI * 0.5f - 0.5f, 1e-5f);
    TEST_APPROX_EQUAL(orbit.m_distance, distance, 1e-3f);
    TEST_APPROX_EQUAL(orbit.m_target.x, 10.0f, 1e-3f);

    // The frame's gestures are forgotten after it.
    kisInputEndFrame(input);
    TEST_APPROX_EQUAL(input.m_rotate, 0.0f, 1e-6f);
    TEST_APPROX_EQUAL(input.m_zoom, 1.0f, 1e-6f);
}
