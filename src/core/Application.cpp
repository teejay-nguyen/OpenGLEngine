#include "Application.h"

#include "graphics/Color.h"
#include "graphics/Model.h"
#include "graphics/ModelData.h"
#include "graphics/Renderer.h"
#include "graphics/Window.h"
#include "io/ObjLoader.h"
#include "scene/OrbitCamera.h"
#include "scene/Scene.h"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <initializer_list>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <utility>

namespace
{
    // Viewer-style controls:
    //   left drag          -> orbit
    //   right/middle drag  -> pan
    //   scroll             -> zoom
    //   R                  -> reset view
    void UpdateCameraFromInput(const Window& window, OrbitCamera& camera)
    {
        const glm::vec2 mouseDelta = window.GetMouseDelta();

        if (window.IsMouseButtonDown(MouseButton::Left))
        {
            camera.Orbit(mouseDelta.x, mouseDelta.y);
        }
        else if (window.IsMouseButtonDown(MouseButton::Right) ||
                 window.IsMouseButtonDown(MouseButton::Middle))
        {
            camera.Pan(mouseDelta.x, mouseDelta.y, static_cast<float>(window.GetHeight()));
        }

        const float scroll = window.GetScrollDelta();

        if (scroll != 0.0f)
        {
            camera.Zoom(scroll);
        }

        if (window.WasKeyPressed(Key::R))
        {
            camera.Reset();
        }
    }

    // Uploads CPU model data and hands it to the scene.
    // Every model takes this path, whether built in code or loaded from a file.
    const Model* AddModel(Scene& scene, const ModelData& data)
    {
        auto model = std::make_unique<Model>();

        if (!model->Create(data))
        {
            return nullptr;
        }

        std::cout << "Model '" << model->GetName() << "': "
                  << model->GetSubmeshes().size() << " submesh(es), "
                  << model->GetVertexCount() << " vertices, "
                  << model->GetTriangleCount() << " triangles" << std::endl;

        return scene.AddModel(std::move(model));
    }

    // Loads an OBJ file and uploads it. Returns nullptr (after printing why) on failure.
    // `tints` recolors named materials: until .mtl files are read, every OBJ
    // material is the default grey.
    const Model* LoadObjModel(Scene& scene, const std::filesystem::path& path,
        std::initializer_list<std::pair<const char*, glm::vec3>> tints = {})
    {
        const auto start = std::chrono::steady_clock::now();

        std::string error;
        std::optional<ModelData> data = ObjLoader::Load(path, error);

        if (!data)
        {
            std::cerr << "Failed to load OBJ: " << error << std::endl;
            return nullptr;
        }

        const auto elapsed = std::chrono::duration<double, std::milli>(
            std::chrono::steady_clock::now() - start);

        std::cout << "Loaded '" << path.string() << "' in " << elapsed.count() << " ms" << std::endl;

        // CPU-side data can still be edited freely before it goes to the GPU
        for (const auto& [name, srgbColor] : tints)
        {
            for (Material& material : data->materials)
            {
                if (material.name == name)
                {
                    material.baseColor = SrgbToLinear(srgbColor);
                }
            }
        }

        return AddModel(scene, *data);
    }

    // Temporary demo content until files can be chosen at runtime.
    // Returns false if nothing could be loaded; `spinningObject` is the object to animate.
    bool BuildDemoScene(Scene& scene, std::size_t& spinningObject)
    {
        // quads with v/vt only: normals generated, smooth across the UV seam
        const Model* torus = LoadObjModel(scene, "assets/models/torus.obj",
            { { "Default", { 0.85f, 0.45f, 0.30f } } });

        // n-gon caps, two materials, flat shading ("s off"), negative indices
        const Model* prism = LoadObjModel(scene, "assets/models/prism.obj",
            { { "Side", { 0.25f, 0.65f, 0.70f } }, { "Cap", { 0.92f, 0.88f, 0.78f } } });

        // explicit normals and per-vertex colors
        const Model* pyramid = LoadObjModel(scene, "assets/models/pyramid.obj");

        Transform t;

        if (torus)
        {
            // standing up, resting on the grid (outer radius 0.95)
            t = {};
            t.position = { 0.0f, 0.95f, 0.0f };
            t.rotation = { 90.0f, 0.0f, 0.0f };
            spinningObject = scene.AddObject("Torus", torus, t);
        }

        if (prism)
        {
            t = {};
            t.position = { -1.8f, 0.0f, 0.2f };
            t.rotation = { 0.0f, 15.0f, 0.0f };
            scene.AddObject("Prism", prism, t);
        }

        if (pyramid)
        {
            t = {};
            t.position = { 1.8f, 0.0f, 0.2f };
            t.rotation = { 0.0f, 30.0f, 0.0f };
            scene.AddObject("Pyramid", pyramid, t);
        }

        return !scene.GetObjects().empty();
    }
}

void Application::Run()
{
    Window window;

    // window creation, encapsulated within the Window class
    if (!window.Create())
        return;

    Renderer renderer;

    if (!renderer.Initialize())
        return;

    Scene scene;
    std::size_t spinningObject = SIZE_MAX; // none

    if (!BuildDemoScene(scene, spinningObject))
        return;

    OrbitCamera camera;

    double lastTime = window.GetTime();

    while (!window.ShouldClose())
    {
        // time since the previous frame, used for frame-rate independent motion
        const double currentTime = window.GetTime();
        const float deltaTime = static_cast<float>(currentTime - lastTime);
        lastTime = currentTime;

        UpdateCameraFromInput(window, camera);

        if (window.WasKeyPressed(Key::B))
        {
            renderer.SetShowBounds(!renderer.GetShowBounds());
        }

        // demo animation: spinning changes the object's world bounds every frame
        if (spinningObject < scene.GetObjects().size())
        {
            scene.GetObjects()[spinningObject].transform.rotation.y += 30.0f * deltaTime;
        }

        renderer.BeginFrame();
        renderer.Render(scene, camera, window.GetAspectRatio());
        renderer.EndFrame();

        // present the frame and poll events (gathers next frame's input)
        window.Update();
    }
}
