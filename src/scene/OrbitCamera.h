#pragma once

#include "math/AABB.h"

#include <glm/glm.hpp>

#include <vector>

// A camera that orbits a target point, like the viewport in Blender or a CAD viewer.
//
// Its state is spherical coordinates around the target:
//   - distance: radius of the sphere
//   - yaw:      angle around the world Y axis (degrees)
//   - pitch:    angle above/below the horizon (degrees)
// The eye position is derived from these each frame, so the camera always
// looks at the target and can never roll.
class OrbitCamera
{
public:
    OrbitCamera();

    // Rotate around the target. Inputs are mouse movement in pixels.
    void Orbit(float deltaX, float deltaY);

    // Slide the target (and camera) parallel to the view plane, so the scene
    // follows the cursor. viewportHeight is in the same units as the deltas.
    void Pan(float deltaX, float deltaY, float viewportHeight);

    // Move toward/away from the target. Positive = zoom in.
    void Zoom(float scrollSteps);

    // Back to the default viewing angle (target and distance are kept).
    void ResetOrientation();

    // Point the camera at a new target from a given distance.
    void SetTarget(const glm::vec3& target, float distance);

    // Auto-framing: keeps the current viewing angle and moves to the closest position
    // from which every point is on screen, centered. Also scales the zoom limits to
    // the size of what is framed. Does nothing for an empty list.
    void Frame(const std::vector<glm::vec3>& points, float aspectRatio);

    // convenience: frames the 8 corners of a box
    void Frame(const AABB& bounds, float aspectRatio);

    glm::vec3 GetPosition() const;
    const glm::vec3& GetTarget() const { return m_Target; }
    float GetDistance() const { return m_Distance; }

    glm::mat4 GetViewMatrix() const;
    float GetFieldOfView() const { return m_FieldOfView; }

    // Near/far planes are chosen per frame by the renderer to fit the scene.
    glm::mat4 GetProjectionMatrix(float aspectRatio, float nearPlane, float farPlane) const;

private:
    // camera basis vectors in world space
    glm::vec3 GetForward() const;
    glm::vec3 GetRight() const;
    glm::vec3 GetUp() const;

private:
    glm::vec3 m_Target { 0.0f };
    float m_Distance = 5.0f;
    float m_Yaw = 30.0f;
    float m_Pitch = 25.0f;

    float m_FieldOfView = 45.0f; // vertical, degrees

    // tuning
    float m_OrbitSensitivity = 0.3f; // degrees per pixel
    float m_ZoomFactor = 0.9f;       // distance multiplier per scroll step
    float m_MinDistance = 0.05f; // both rescaled by Frame()
    float m_MaxDistance = 500.0f;
};
