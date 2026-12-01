#pragma once

#include <glm/vec3.hpp>

#include <string>

// Surface appearance parameters for the lit shader.
struct Material
{
    std::string name = "Default";

    // linear RGB; multiplied with the texture and the vertex color
    glm::vec3 baseColor { 0.8f };

    // index into the model's textures (ModelData::images on the CPU), -1 = none
    int baseColorTexture = -1;

    float shininess = 48.0f;        // Blinn-Phong exponent
    float specularStrength = 0.35f; // 0 = matte
};
