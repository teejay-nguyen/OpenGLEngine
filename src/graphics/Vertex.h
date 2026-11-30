#pragma once

#include <glm/vec3.hpp>

// Interleaved vertex layout. Attribute locations (must match the shaders):
//   0 = position, 1 = normal, 2 = color
struct Vertex
{
    glm::vec3 position;

    // Unit vector perpendicular to the surface at this vertex (object space).
    // Lighting depends on it: it is what tells the shader which way a surface faces.
    glm::vec3 normal;

    // Linear-space RGB (see Renderer: the framebuffer converts to sRGB on output)
    glm::vec3 color;
};
