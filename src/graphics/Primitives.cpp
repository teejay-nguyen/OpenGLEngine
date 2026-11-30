#include "Primitives.h"

#include <glm/glm.hpp>
#include <glm/gtc/constants.hpp>

#include <array>
#include <cmath>

namespace Primitives
{
    MeshData CreateCube(float size, const glm::vec3& color)
    {
        // Each face is described by its outward normal plus two in-plane axes
        // (u, v) chosen so that cross(u, v) == normal. Walking the corners
        // (-u-v) -> (+u-v) -> (+u+v) -> (-u+v) is then counter-clockwise when
        // seen from outside.
        struct Face
        {
            glm::vec3 normal;
            glm::vec3 u;
            glm::vec3 v;
        };

        const std::array<Face, 6> faces
        {{
            { {  1,  0,  0 }, {  0,  0, -1 }, { 0, 1,  0 } }, // +X
            { { -1,  0,  0 }, {  0,  0,  1 }, { 0, 1,  0 } }, // -X
            { {  0,  1,  0 }, {  1,  0,  0 }, { 0, 0, -1 } }, // +Y
            { {  0, -1,  0 }, {  1,  0,  0 }, { 0, 0,  1 } }, // -Y
            { {  0,  0,  1 }, {  1,  0,  0 }, { 0, 1,  0 } }, // +Z
            { {  0,  0, -1 }, { -1,  0,  0 }, { 0, 1,  0 } }, // -Z
        }};

        const float h = size * 0.5f;

        MeshData data;
        data.vertices.reserve(24);
        data.indices.reserve(36);

        for (const Face& face : faces)
        {
            const auto base = static_cast<std::uint32_t>(data.vertices.size());
            const glm::vec3 center = face.normal * h;

            // all 4 corners of a face share the face's normal -> flat shading
            data.vertices.push_back({ center + (-face.u - face.v) * h, face.normal, color });
            data.vertices.push_back({ center + ( face.u - face.v) * h, face.normal, color });
            data.vertices.push_back({ center + ( face.u + face.v) * h, face.normal, color });
            data.vertices.push_back({ center + (-face.u + face.v) * h, face.normal, color });

            data.indices.insert(data.indices.end(), {
                base + 0, base + 1, base + 2,
                base + 2, base + 3, base + 0
            });
        }

        return data;
    }

    MeshData CreateSphere(float radius, int segments, int rings, const glm::vec3& color)
    {
        MeshData data;

        if (segments < 3 || rings < 2)
        {
            return data;
        }

        // (rings + 1) x (segments + 1) grid of vertices over (theta, phi).
        // The extra column duplicates the seam at phi = 0 / 2*pi so the grid
        // indexes cleanly (it will also be needed for texture coordinates).
        for (int ring = 0; ring <= rings; ++ring)
        {
            // theta: 0 at the north pole (+Y) to pi at the south pole
            const float theta = glm::pi<float>() * static_cast<float>(ring) / static_cast<float>(rings);

            for (int segment = 0; segment <= segments; ++segment)
            {
                // phi: angle around the Y axis
                const float phi = glm::two_pi<float>() * static_cast<float>(segment) / static_cast<float>(segments);

                const glm::vec3 direction {
                    std::sin(theta) * std::cos(phi),
                    std::cos(theta),
                    std::sin(theta) * std::sin(phi)
                };

                // smooth shading: the normal is the direction from the center
                data.vertices.push_back({ direction * radius, direction, color });
            }
        }

        const auto stride = static_cast<std::uint32_t>(segments + 1);

        for (int ring = 0; ring < rings; ++ring)
        {
            for (int segment = 0; segment < segments; ++segment)
            {
                // a = this ring, b = the ring below; +1 = next segment
                const std::uint32_t a = static_cast<std::uint32_t>(ring) * stride + static_cast<std::uint32_t>(segment);
                const std::uint32_t b = a + stride;

                // ordered to be counter-clockwise from outside
                // (triangles touching a pole are degenerate and simply rasterize nothing)
                data.indices.insert(data.indices.end(), {
                    a,     a + 1, b,
                    a + 1, b + 1, b
                });
            }
        }

        return data;
    }

    MeshData CreateWireBox(const glm::vec3& color)
    {
        const glm::vec3 up { 0.0f, 1.0f, 0.0f }; // unused by the unlit shader

        MeshData data;

        // the 8 corners: bit 0 = x, bit 1 = y, bit 2 = z (0 -> -0.5, 1 -> +0.5)
        for (int i = 0; i < 8; ++i)
        {
            const glm::vec3 corner {
                (i & 1) ? 0.5f : -0.5f,
                (i & 2) ? 0.5f : -0.5f,
                (i & 4) ? 0.5f : -0.5f
            };

            data.vertices.push_back({ corner, up, color });
        }

        // 12 edges as index pairs: corners that differ in exactly one bit
        data.indices = {
            0, 1,  2, 3,  4, 5,  6, 7, // edges along X
            0, 2,  1, 3,  4, 6,  5, 7, // edges along Y
            0, 4,  1, 5,  2, 6,  3, 7  // edges along Z
        };

        return data;
    }

    MeshData CreateGrid(
        int halfExtent,
        float spacing,
        const glm::vec3& lineColor,
        const glm::vec3& xAxisColor,
        const glm::vec3& zAxisColor)
    {
        // Lines are drawn unlit; the normal is unused but set to "up" for completeness.
        const glm::vec3 up { 0.0f, 1.0f, 0.0f };
        const float extent = static_cast<float>(halfExtent) * spacing;

        MeshData data;
        data.vertices.reserve(static_cast<std::size_t>(halfExtent * 2 + 1) * 4);

        // GL_LINES: every pair of vertices is one segment
        for (int i = -halfExtent; i <= halfExtent; ++i)
        {
            const float offset = static_cast<float>(i) * spacing;

            // line parallel to X (constant z); the one at z = 0 is the X axis
            const glm::vec3 xColor = (i == 0) ? xAxisColor : lineColor;
            data.vertices.push_back({ { -extent, 0.0f, offset }, up, xColor });
            data.vertices.push_back({ {  extent, 0.0f, offset }, up, xColor });

            // line parallel to Z (constant x); the one at x = 0 is the Z axis
            const glm::vec3 zColor = (i == 0) ? zAxisColor : lineColor;
            data.vertices.push_back({ { offset, 0.0f, -extent }, up, zColor });
            data.vertices.push_back({ { offset, 0.0f,  extent }, up, zColor });
        }

        return data;
    }
}
