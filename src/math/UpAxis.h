#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>

// Which axis a model was authored with pointing "up". The engine is Y-up;
// CAD and 3D-printing tools (and so most STL files) are Z-up.
enum class UpAxis
{
    Y,
    Z
};

inline const char* ToString(UpAxis axis)
{
    return axis == UpAxis::Z ? "Z-up" : "Y-up";
}

// Rotation that brings a model authored with `axis` up into the engine's Y-up space.
// Z-up -> Y-up is -90 degrees about X: (x, y, z) -> (x, z, -y).
inline glm::mat4 UpAxisToYUp(UpAxis axis)
{
    if (axis == UpAxis::Z)
    {
        return glm::rotate(glm::mat4(1.0f), glm::radians(-90.0f), glm::vec3(1.0f, 0.0f, 0.0f));
    }

    return glm::mat4(1.0f);
}
