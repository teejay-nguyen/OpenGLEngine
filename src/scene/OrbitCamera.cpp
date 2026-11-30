#include "OrbitCamera.h"

#include <glm/gtc/matrix_transform.hpp>

#include <algorithm>
#include <cmath>
#include <limits>

namespace
{
    // Stop just short of straight up/down: at exactly +-90 degrees the view
    // direction is parallel to the world up vector and lookAt() breaks down.
    constexpr float kMaxPitch = 89.0f;

    const glm::vec3 kWorldUp { 0.0f, 1.0f, 0.0f };
}

OrbitCamera::OrbitCamera() = default;

void OrbitCamera::Orbit(float deltaX, float deltaY)
{
    // dragging right spins the scene right (camera moves left around it)
    m_Yaw -= deltaX * m_OrbitSensitivity;

    // dragging down tilts the camera to look from above
    m_Pitch += deltaY * m_OrbitSensitivity;
    m_Pitch = std::clamp(m_Pitch, -kMaxPitch, kMaxPitch);

    // keep yaw in [0, 360) so it never grows without bound
    m_Yaw = std::fmod(m_Yaw, 360.0f);
    if (m_Yaw < 0.0f)
    {
        m_Yaw += 360.0f;
    }
}

void OrbitCamera::Pan(float deltaX, float deltaY, float viewportHeight)
{
    if (viewportHeight <= 0.0f)
    {
        return;
    }

    // Height of the visible region at the target's depth, in world units.
    // Converting pixels -> world units with it makes the point under the
    // cursor stay under the cursor, at any zoom level.
    const float visibleHeight = 2.0f * m_Distance * std::tan(glm::radians(m_FieldOfView) * 0.5f);
    const float worldPerPixel = visibleHeight / viewportHeight;

    // cursor right -> scene moves right -> target moves left (screen +y is down)
    m_Target += (-deltaX * GetRight() + deltaY * GetUp()) * worldPerPixel;
}

void OrbitCamera::Zoom(float scrollSteps)
{
    // Multiplicative zoom: each step covers the same *fraction* of the distance,
    // so it feels identical whether the model is 1 mm or 1 km away.
    m_Distance *= std::pow(m_ZoomFactor, scrollSteps);
    m_Distance = std::clamp(m_Distance, m_MinDistance, m_MaxDistance);
}

void OrbitCamera::ResetOrientation()
{
    const OrbitCamera defaults;
    m_Yaw = defaults.m_Yaw;
    m_Pitch = defaults.m_Pitch;
}

void OrbitCamera::SetTarget(const glm::vec3& target, float distance)
{
    m_Target = target;
    m_Distance = std::clamp(distance, m_MinDistance, m_MaxDistance);
}

glm::vec3 OrbitCamera::GetPosition() const
{
    // spherical -> Cartesian, offset from the target
    const float yaw = glm::radians(m_Yaw);
    const float pitch = glm::radians(m_Pitch);

    const glm::vec3 offset {
        std::cos(pitch) * std::sin(yaw),
        std::sin(pitch),
        std::cos(pitch) * std::cos(yaw)
    };

    return m_Target + offset * m_Distance;
}

glm::mat4 OrbitCamera::GetViewMatrix() const
{
    return glm::lookAt(GetPosition(), m_Target, kWorldUp);
}

void OrbitCamera::Frame(const AABB& bounds, float aspectRatio)
{
    if (bounds.IsValid())
    {
        const auto corners = bounds.GetCorners();
        Frame(std::vector<glm::vec3>(corners.begin(), corners.end()), aspectRatio);
    }
}

void OrbitCamera::Frame(const std::vector<glm::vec3>& points, float aspectRatio)
{
    if (points.empty() || aspectRatio <= 0.0f)
    {
        return;
    }

    // leave a border: fit the points into 85% of the screen in each direction
    constexpr float kFill = 0.85f;

    // the viewing direction depends only on yaw/pitch, so it is fixed while fitting
    const glm::vec3 forward = GetForward();
    const glm::vec3 right = GetRight();
    const glm::vec3 up = GetUp();

    const float tanHalfY = std::tan(glm::radians(m_FieldOfView) * 0.5f) * kFill;
    const float tanHalfX = tanHalfY * aspectRatio;

    // Work in camera axes: a point is (x, y, z) = its dot products with right, up,
    // forward, and the camera is (cx, cy, cz). The point is on screen horizontally when
    //     |x - cx| <= tanHalfX * (z - cz)
    // i.e.  cx - t*cz >= x - t*z   and   cx + t*cz <= x + t*z   for every point.
    // With A = max(x - t*z) and B = min(x + t*z), the closest camera (largest cz) is
    //     cx = (A + B) / 2,   cz = (B - A) / (2t)
    // and the same for y. The camera takes the smaller cz (it must satisfy both),
    // which is an exact, centered fit, unlike fitting a bounding sphere.
    float minusX = std::numeric_limits<float>::lowest(), plusX = std::numeric_limits<float>::max();
    float minusY = std::numeric_limits<float>::lowest(), plusY = std::numeric_limits<float>::max();

    AABB bounds;

    for (const glm::vec3& point : points)
    {
        const float x = glm::dot(point, right);
        const float y = glm::dot(point, up);
        const float z = glm::dot(point, forward);

        minusX = std::max(minusX, x - tanHalfX * z);
        plusX = std::min(plusX, x + tanHalfX * z);
        minusY = std::max(minusY, y - tanHalfY * z);
        plusY = std::min(plusY, y + tanHalfY * z);

        bounds.Expand(point);
    }

    const float cameraX = (minusX + plusX) * 0.5f;
    const float cameraY = (minusY + plusY) * 0.5f;
    const float cameraZ = std::min((plusX - minusX) / (2.0f * tanHalfX),
                                   (plusY - minusY) / (2.0f * tanHalfY));

    const glm::vec3 cameraPosition = cameraX * right + cameraY * up + cameraZ * forward;

    // Orbit around a point straight ahead, at the depth of the content's center,
    // so orbiting afterwards keeps the content in view.
    const float radius = std::max(bounds.GetRadius(), 1e-6f);
    float distance = glm::dot(bounds.GetCenter(), forward) - cameraZ;

    // Zoom limits relative to the content: the same scroll range works for a
    // 1 mm part and a 1 km terrain.
    m_MinDistance = radius * 0.01f;
    m_MaxDistance = std::max(radius * 100.0f, distance * 2.0f);

    distance = std::clamp(distance, m_MinDistance, m_MaxDistance);

    m_Target = cameraPosition + forward * distance;
    m_Distance = distance;
}

glm::mat4 OrbitCamera::GetProjectionMatrix(float aspectRatio, float nearPlane, float farPlane) const
{
    return glm::perspective(glm::radians(m_FieldOfView), aspectRatio, nearPlane, farPlane);
}

glm::vec3 OrbitCamera::GetForward() const
{
    return glm::normalize(m_Target - GetPosition());
}

glm::vec3 OrbitCamera::GetRight() const
{
    return glm::normalize(glm::cross(GetForward(), kWorldUp));
}

glm::vec3 OrbitCamera::GetUp() const
{
    return glm::cross(GetRight(), GetForward());
}
