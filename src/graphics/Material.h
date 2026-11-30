#pragma once

#include <glm/vec3.hpp>

#include <string>

// Surface appearance parameters for the lit shader.
// (Textures will be added here in the texture milestone.)
struct Material
{
    std::string name = "Default";

    glm::vec3 baseColor { 0.8f }; // linear RGB

    float shininess = 48.0f;        // Blinn-Phong exponent
    float specularStrength = 0.35f; // 0 = matte
};
