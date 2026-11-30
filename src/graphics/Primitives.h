#pragma once

#include "MeshData.h"

#include <glm/vec3.hpp>

// Procedural geometry generators. All triangle meshes use counter-clockwise
// winding when viewed from outside (matches glFrontFace(GL_CCW) + back-face culling).
namespace Primitives
{
    // Axis-aligned cube centered at the origin with *flat* normals.
    // 24 vertices (4 per face): a corner shared by 3 faces needs 3 different
    // normals, so it cannot be a single indexed vertex.
    MeshData CreateCube(float size, const glm::vec3& color);

    // UV sphere centered at the origin with *smooth* normals
    // (each vertex normal is just its direction from the center).
    // segments = slices around the Y axis, rings = stacks from pole to pole.
    MeshData CreateSphere(float radius, int segments, int rings, const glm::vec3& color);

    // Wireframe of a unit cube spanning [-0.5, 0.5] (draw with PrimitiveType::Lines).
    // Scale/translate it to outline any axis-aligned box, e.g. an AABB.
    MeshData CreateWireBox(const glm::vec3& color);

    // Line grid on the XZ plane (draw with PrimitiveType::Lines), spanning
    // [-halfExtent, halfExtent] * spacing. The center lines are colored as the
    // X and Z axes.
    MeshData CreateGrid(
        int halfExtent,
        float spacing,
        const glm::vec3& lineColor,
        const glm::vec3& xAxisColor,
        const glm::vec3& zAxisColor
    );
}
