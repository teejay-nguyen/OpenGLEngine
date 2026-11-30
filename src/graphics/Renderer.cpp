#include "Renderer.h"

#include "graphics/Color.h"
#include "graphics/Primitives.h"

#include <glad/glad.h>
#include <glm/gtc/matrix_transform.hpp>

#include <iostream>

namespace
{
    void APIENTRY GLDebugCallback(
        GLenum source,
        GLenum type,
        GLuint id,
        GLenum severity,
        GLsizei length,
        const GLchar* message,
        const void* userParam)
    {
        // notifications are very chatty (buffer usage hints, etc.)
        if (severity == GL_DEBUG_SEVERITY_NOTIFICATION)
        {
            return;
        }

        const char* severityName =
            severity == GL_DEBUG_SEVERITY_HIGH   ? "HIGH" :
            severity == GL_DEBUG_SEVERITY_MEDIUM ? "MEDIUM" :
                                                   "LOW";

        std::cerr << "[OpenGL " << severityName << "] (" << id << ") "
                  << message << std::endl;
    }

    void EnableDebugOutput()
    {
        GLint flags = 0;
        glGetIntegerv(GL_CONTEXT_FLAGS, &flags);

        // only active when the window was created with a debug context (Debug builds)
        if (flags & GL_CONTEXT_FLAG_DEBUG_BIT)
        {
            glEnable(GL_DEBUG_OUTPUT);
            glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
            glDebugMessageCallback(GLDebugCallback, nullptr);
        }
    }

    // Normals must be transformed by the inverse-transpose of the model matrix:
    // with non-uniform scale, the plain model matrix would tilt them off the surface.
    glm::mat3 ComputeNormalMatrix(const glm::mat4& model)
    {
        return glm::transpose(glm::inverse(glm::mat3(model)));
    }
}

bool Renderer::Initialize()
{
    EnableDebugOutput();

    if (!m_LitShader.Create("assets/shaders/lit.vert", "assets/shaders/lit.frag"))
    {
        return false;
    }

    if (!m_UnlitShader.Create("assets/shaders/basic.vert", "assets/shaders/basic.frag"))
    {
        return false;
    }

    const MeshData grid = Primitives::CreateGrid(
        10,
        1.0f,
        SrgbToLinear({ 0.35f, 0.38f, 0.42f }), // grid lines
        SrgbToLinear({ 0.85f, 0.25f, 0.25f }), // X axis
        SrgbToLinear({ 0.25f, 0.45f, 0.90f })  // Z axis
    );

    if (!m_Grid.Create(grid, PrimitiveType::Lines))
    {
        return false;
    }

    // white vertices; the color comes from uTint when drawn
    if (!m_WireBox.Create(Primitives::CreateWireBox(glm::vec3(1.0f)), PrimitiveType::Lines))
    {
        return false;
    }

    glEnable(GL_DEPTH_TEST);

    // Skip triangles facing away from the camera
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glFrontFace(GL_CCW);

    // Shaders output linear color; the GPU encodes it to sRGB when writing
    // to the (sRGB-capable) default framebuffer.
    glEnable(GL_FRAMEBUFFER_SRGB);

    return true;
}

void Renderer::BeginFrame()
{
    // glClearColor takes linear values when GL_FRAMEBUFFER_SRGB is on
    const glm::vec3 clear = SrgbToLinear({ 0.1f, 0.15f, 0.2f });

    glClearColor(clear.r, clear.g, clear.b, 1.0f);

    glClear(
        GL_COLOR_BUFFER_BIT |
        GL_DEPTH_BUFFER_BIT
    );
}

void Renderer::Render(const Scene& scene, const OrbitCamera& camera, float aspectRatio)
{
    const glm::mat4 view = camera.GetViewMatrix();
    const glm::mat4 projection = camera.GetProjectionMatrix(aspectRatio);

    // per-frame uniforms for both shaders
    m_UnlitShader.SetMat4("uView", view);
    m_UnlitShader.SetMat4("uProjection", projection);

    m_LitShader.SetMat4("uView", view);
    m_LitShader.SetMat4("uProjection", projection);
    m_LitShader.SetVec3("uCameraPosition", camera.GetPosition());

    DrawGrid();
    DrawModels(scene);

    if (m_ShowBounds)
    {
        DrawBounds(scene);
    }
}

void Renderer::EndFrame()
{

}

void Renderer::DrawGrid()
{
    m_UnlitShader.SetMat4("uModel", glm::mat4(1.0f));
    m_UnlitShader.SetVec3("uTint", glm::vec3(1.0f));

    m_UnlitShader.Bind();
    m_Grid.Draw();
}

void Renderer::DrawModels(const Scene& scene)
{
    // lighting: once per frame
    const DirectionalLight& light = scene.GetLight();
    const HemisphereAmbient& ambient = scene.GetAmbient();

    m_LitShader.SetVec3("uLight.direction", glm::normalize(light.direction));
    m_LitShader.SetVec3("uLight.color", light.color);
    m_LitShader.SetFloat("uLight.intensity", light.intensity);

    m_LitShader.SetVec3("uSkyColor", ambient.skyColor);
    m_LitShader.SetVec3("uGroundColor", ambient.groundColor);

    m_LitShader.Bind();

    for (const SceneObject& object : scene.GetObjects())
    {
        if (!object.model)
        {
            continue;
        }

        // per object: transform
        const glm::mat4 model = object.transform.GetMatrix();

        m_LitShader.SetMat4("uModel", model);
        m_LitShader.SetMat3("uNormalMatrix", ComputeNormalMatrix(model));

        // per submesh: material
        for (const Model::Submesh& submesh : object.model->GetSubmeshes())
        {
            const Material& material = object.model->GetMaterial(submesh.materialIndex);

            m_LitShader.SetVec3("uBaseColor", material.baseColor);
            m_LitShader.SetFloat("uShininess", material.shininess);
            m_LitShader.SetFloat("uSpecularStrength", material.specularStrength);

            submesh.mesh.Draw();
        }
    }
}

void Renderer::DrawBounds(const Scene& scene)
{
    const glm::vec3 objectColor = SrgbToLinear({ 1.0f, 0.85f, 0.2f });
    const glm::vec3 sceneColor = SrgbToLinear({ 0.95f, 0.95f, 0.95f });

    m_UnlitShader.Bind();

    for (const SceneObject& object : scene.GetObjects())
    {
        DrawBox(Scene::GetWorldBounds(object), objectColor);
    }

    DrawBox(scene.GetWorldBounds(), sceneColor);
}

void Renderer::DrawBox(const AABB& box, const glm::vec3& color)
{
    if (!box.IsValid())
    {
        return;
    }

    // stretch the unit box [-0.5, 0.5] to the AABB
    const glm::mat4 model =
        glm::translate(glm::mat4(1.0f), box.GetCenter()) *
        glm::scale(glm::mat4(1.0f), box.GetSize());

    m_UnlitShader.SetMat4("uModel", model);
    m_UnlitShader.SetVec3("uTint", color);

    m_WireBox.Draw();
}
