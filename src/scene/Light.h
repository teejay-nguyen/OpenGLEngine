#pragma once

#include <glm/glm.hpp>

// A light infinitely far away (like the sun): every ray is parallel, so it has
// a direction but no position, and its brightness does not fall off with distance.
struct DirectionalLight
{
    // direction the light travels (from the light toward the scene); kept normalized
    glm::vec3 direction = glm::normalize(glm::vec3(-0.4f, -1.0f, -0.6f));

    // linear RGB
    glm::vec3 color { 1.0f, 0.97f, 0.92f };

    // no tone mapping yet, so keep lit colors from clipping past 1.0
    float intensity = 1.6f;
};

// Cheap stand-in for light bouncing around the environment: surfaces facing
// up get the sky color, surfaces facing down get the ground color, and
// everything in between blends. Keeps the unlit side of objects from being black.
struct HemisphereAmbient
{
    glm::vec3 skyColor { 0.16f, 0.19f, 0.25f };    // linear RGB
    glm::vec3 groundColor { 0.05f, 0.045f, 0.04f }; // linear RGB
};
