#pragma once

#include "graphics/Mesh.h"
#include "graphics/Shader.h"
#include "graphics/Texture.h"
#include "math/AABB.h"
#include "scene/OrbitCamera.h"
#include "scene/Scene.h"

#include <glm/glm.hpp>

// Draws a Scene. Owns GPU resources that are not part of any scene
// (shaders, the ground grid, debug geometry), but no scene content itself.
class Renderer
{
public:
    bool Initialize();

    // clears the framebuffer
    void BeginFrame();

    // draws the scene from the camera; aspectRatio = framebuffer width / height
    void Render(const Scene& scene, const OrbitCamera& camera, float aspectRatio);

    // reserved for end-of-frame work (post-processing, UI, etc.)
    void EndFrame();

    // debug overlay: outline each object's (and the whole scene's) world bounds
    void SetShowBounds(bool show) { m_ShowBounds = show; }
    bool GetShowBounds() const { return m_ShowBounds; }

private:
    void DrawGrid(float spacing);
    void DrawModels(const Scene& scene);
    void DrawBounds(const Scene& scene);

    // outlines one world-space box with the unit wire box mesh
    void DrawBox(const AABB& box, const glm::vec3& color);

private:
    Shader m_LitShader;   // Blinn-Phong lighting, for triangle meshes
    Shader m_UnlitShader; // vertex color * tint, for lines

    // ground reference grid + X/Z axes
    Mesh m_Grid;

    // unit cube outline, scaled to fit any box
    Mesh m_WireBox;

    // 1x1 white: bound for untextured materials, so the shader always samples a
    // texture (multiplying by white changes nothing) and needs no "has texture" branch
    Texture m_WhiteTexture;

    bool m_ShowBounds = false;
};
