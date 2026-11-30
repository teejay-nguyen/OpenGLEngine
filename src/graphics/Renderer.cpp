#include "Renderer.h"

#include "graphics/Primitives.h"

#include <glad/glad.h>
#include <glm/gtc/color_space.hpp>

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

    // Colors are *authored* in sRGB (what color pickers and hex codes use) but
    // lighting math must happen in linear space. Convert once, on the CPU.
    glm::vec3 SrgbToLinear(const glm::vec3& srgb)
    {
        return glm::convertSRGBToLinear(srgb);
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

    // Geometry: white vertex colors, so each object's color comes from uBaseColor
    const glm::vec3 white { 1.0f };

    if (!m_CubeMesh.Create(Primitives::CreateCube(1.0f, white)) ||
        !m_SphereMesh.Create(Primitives::CreateSphere(0.5f, 48, 24, white)))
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

    // Demo scene: flat-shaded cubes next to a smooth-shaded sphere.
    // Positions rest each object on the grid (y = half its height).
    DemoObject bigCube { &m_CubeMesh };
    bigCube.transform.position = { -1.3f, 0.5f, 0.0f };
    bigCube.transform.rotation = { 0.0f, 20.0f, 0.0f };
    bigCube.baseColor = SrgbToLinear({ 0.80f, 0.80f, 0.82f });

    DemoObject sphere { &m_SphereMesh };
    sphere.transform.position = { 0.0f, 0.5f, 0.0f };
    sphere.baseColor = SrgbToLinear({ 0.25f, 0.55f, 0.95f });

    DemoObject smallCube { &m_CubeMesh };
    smallCube.transform.position = { 1.2f, 0.3f, 0.0f };
    smallCube.transform.scale = glm::vec3(0.6f);
    smallCube.baseColor = SrgbToLinear({ 0.95f, 0.55f, 0.20f });

    // Non-uniformly scaled box: only lights correctly thanks to the normal matrix
    DemoObject slab { &m_CubeMesh };
    slab.transform.position = { 0.0f, 0.15f, 1.3f };
    slab.transform.scale = { 2.0f, 0.3f, 0.6f };
    slab.transform.rotation = { 0.0f, -15.0f, 0.0f };
    slab.baseColor = SrgbToLinear({ 0.55f, 0.80f, 0.45f });

    m_Objects = { bigCube, sphere, smallCube, slab };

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

void Renderer::Update(float deltaTime)
{
    // Spin the small cube (index 2) so its faces sweep through the light.
    // Degrees per second scaled by deltaTime -> frame-rate independent.
    m_Objects[2].transform.rotation.y += 30.0f * deltaTime;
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

void Renderer::Render(const OrbitCamera& camera, float aspectRatio)
{
    const glm::mat4 view = camera.GetViewMatrix();
    const glm::mat4 projection = camera.GetProjectionMatrix(aspectRatio);

    // --- Unlit pass: grid ---
    m_UnlitShader.SetMat4("uView", view);
    m_UnlitShader.SetMat4("uProjection", projection);
    m_UnlitShader.SetMat4("uModel", glm::mat4(1.0f));

    m_UnlitShader.Bind();
    m_Grid.Draw();

    // --- Lit pass: solid objects ---
    // per-frame uniforms
    m_LitShader.SetMat4("uView", view);
    m_LitShader.SetMat4("uProjection", projection);
    m_LitShader.SetVec3("uCameraPosition", camera.GetPosition());

    m_LitShader.SetVec3("uLight.direction", glm::normalize(m_Light.direction));
    m_LitShader.SetVec3("uLight.color", m_Light.color);
    m_LitShader.SetFloat("uLight.intensity", m_Light.intensity);

    m_LitShader.SetVec3("uSkyColor", m_Ambient.skyColor);
    m_LitShader.SetVec3("uGroundColor", m_Ambient.groundColor);

    // shared material settings for now (per-object materials come with model loading)
    m_LitShader.SetFloat("uShininess", 48.0f);
    m_LitShader.SetFloat("uSpecularStrength", 0.35f);

    m_LitShader.Bind();

    // per-object uniforms
    for (const DemoObject& object : m_Objects)
    {
        const glm::mat4 model = object.transform.GetMatrix();

        m_LitShader.SetMat4("uModel", model);
        m_LitShader.SetMat3("uNormalMatrix", ComputeNormalMatrix(model));
        m_LitShader.SetVec3("uBaseColor", object.baseColor);

        object.mesh->Draw();
    }
}

void Renderer::EndFrame()
{

}
