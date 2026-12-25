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

//--------------------------------------------------------------------------
// A drag pans only when the game asks for it, taking the pointer from the view; it still counts in the
// frame it ends in, and is over in the next.
//--------------------------------------------------------------------------
TEST(CameraOrbit, DragPans)
{
    kisInput input;
    kisInputPointerMove(input, 0.5f, 0.5f);
    kisInputDragPans(input);
    TEST_TRUE(input.m_bPointerInView);

    kisInputDragBegin(input, 0.25f, 0.75f);
    kisInputDragMove(input, 0.1f, 0.2f);
    TEST_APPROX_EQUAL(input.m_dragStart.y, 0.75f, 1e-6f);
    TEST_APPROX_EQUAL(input.m_pan.x, 0.0f, 1e-6f);
    kisInputDragPans(input);
    TEST_APPROX_EQUAL(input.m_pan.x, 0.1f, 1e-6f);
    TEST_APPROX_EQUAL(input.m_pan.y, 0.2f, 1e-6f);
    TEST_FALSE(input.m_bPointerInView);
    kisInputEndFrame(input);
    TEST_TRUE(input.m_bDragging);
    TEST_APPROX_EQUAL(input.m_drag.x, 0.0f, 1e-6f);

    kisInputPointerMove(input, 0.6f, 0.5f);
    kisInputDragMove(input, 0.3f, 0.0f);
    kisInputDragEnd(input);
    kisInputDragPans(input);
    TEST_APPROX_EQUAL(input.m_pan.x, 0.3f, 1e-6f);
    TEST_FALSE(input.m_bPointerInView);
    kisInputEndFrame(input);
    TEST_FALSE(input.m_bDragging);

    // Cancelled, it ends too, saying so for that frame only.
    kisInputDragCancel(input);
    TEST_FALSE(input.m_bDragCancelled);
    kisInputDragBegin(input, 0.5f, 0.5f);
    kisInputDragCancel(input);
    TEST_TRUE(input.m_bDragEnded && input.m_bDragCancelled);
    kisInputEndFrame(input);
    TEST_FALSE(input.m_bDragging || input.m_bDragCancelled);
}

//--------------------------------------------------------------------------
// A turn is spread over the updates, and ends exactly where asked.
//--------------------------------------------------------------------------
TEST(CameraOrbit, SmoothTurn)
{
    kisCameraOrbit orbit = southOrbit();
    const float yaw = orbit.m_yaw;
    const kisInput input;
    kisCameraOrbitTurn(orbit, 0.75f);
    kisCameraOrbitUpdate(orbit, input, 1.0f / 60.0f, 1.0f);
    TEST_TRUE(orbit.m_yaw < yaw && orbit.m_yaw > yaw - 0.75f);
    for(uint32_t i = 0; i < 120; ++i)
    {
        kisCameraOrbitUpdate(orbit, input, 1.0f / 60.0f, 1.0f);
    }
    TEST_APPROX_EQUAL(orbit.m_yaw, yaw - 0.75f, 1e-4f);
    TEST_APPROX_EQUAL(orbit.m_turnLeft, 0.0f, 1e-6f);
}
