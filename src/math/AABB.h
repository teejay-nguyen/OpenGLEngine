#pragma once

#include <glm/glm.hpp>

#include <array>
#include <limits>

// Axis-aligned bounding box: the smallest box, with edges parallel to the
// X/Y/Z axes, that contains a set of points.
//
// A default-constructed AABB is "empty" (min > max), so the first Expand()
// call sets it to exactly that point.
struct AABB
{
    glm::vec3 min { std::numeric_limits<float>::max() };
    glm::vec3 max { std::numeric_limits<float>::lowest() };

    bool IsValid() const
    {
        return min.x <= max.x && min.y <= max.y && min.z <= max.z;
    }

    void Expand(const glm::vec3& point)
    {
        min = glm::min(min, point);
        max = glm::max(max, point);
    }

    void Expand(const AABB& other)
    {
        if (other.IsValid())
        {
            Expand(other.min);
            Expand(other.max);
        }
    }

    glm::vec3 GetCenter() const { return (min + max) * 0.5f; }
    glm::vec3 GetSize() const { return max - min; }

    // radius of the sphere that encloses the box (half its diagonal)
    float GetRadius() const { return glm::length(GetSize()) * 0.5f; }

    std::array<glm::vec3, 8> GetCorners() const
    {
        return
        {{
            { min.x, min.y, min.z }, { max.x, min.y, min.z },
            { min.x, max.y, min.z }, { max.x, max.y, min.z },
            { min.x, min.y, max.z }, { max.x, min.y, max.z },
            { min.x, max.y, max.z }, { max.x, max.y, max.z },
        }};
    }

    // Box enclosing this box after a transform. Rotation makes the result
    // larger than a tight fit (the 8 corners are transformed, then re-boxed),
    // but it is cheap and always conservative.
    AABB Transformed(const glm::mat4& transform) const
    {
        AABB result;

        if (!IsValid())
        {
            return result;
        }

        for (const glm::vec3& corner : GetCorners())
        {
            result.Expand(glm::vec3(transform * glm::vec4(corner, 1.0f)));
        }

        return result;
    }
};
