#pragma once

#include "graphics/Shader.h"
#include "graphics/Mesh.h"
#include "scene/Light.h"
#include "scene/OrbitCamera.h"
#include "scene/Transform.h"

#include <glm/vec3.hpp>

#include <vector>

class Renderer
{
public:
    Renderer() = default;

    // Demo objects hold pointers to the meshes owned here, so the Renderer must not move.
    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    bool Initialize();

    // advances the demo scene (temporary until a real Scene exists)
    void Update(float deltaTime);

    // clears the framebuffer
    void BeginFrame();

    // draws the scene from the camera; aspectRatio = framebuffer width / height
    void Render(const OrbitCamera& camera, float aspectRatio);

    // reserved for end-of-frame work (post-processing, UI, etc.)
    void EndFrame();

private:
    // A mesh placed in the world with a color. Temporary stand-in for the
    // Model / scene classes coming in milestone 5.
    struct DemoObject
    {
        const Mesh* mesh = nullptr;
        Transform transform;
        glm::vec3 baseColor { 1.0f }; // linear RGB
    };

private:
    Shader m_LitShader;   // Blinn-Phong lighting, for triangle meshes
    Shader m_UnlitShader; // vertex color only, for lines

    // ground reference grid + X/Z axes (unlit)
    Mesh m_Grid;

    // shared geometry, drawn by any number of DemoObjects
    Mesh m_CubeMesh;
    Mesh m_SphereMesh;

    std::vector<DemoObject> m_Objects;

    DirectionalLight m_Light;
    HemisphereAmbient m_Ambient;
};
