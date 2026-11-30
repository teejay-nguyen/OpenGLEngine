#include "Application.h"

#include "graphics/Color.h"
#include "graphics/Model.h"
#include "graphics/ModelData.h"
#include "graphics/Renderer.h"
#include "graphics/Window.h"
#include "io/ModelLoader.h"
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
    //   R                  -> reset view (default angle, whole scene framed)
    //   F                  -> frame the whole scene from the current angle
    void UpdateCameraFromInput(const Window& window, OrbitCamera& camera, const Scene& scene)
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
            camera.ResetOrientation();
            camera.Frame(scene.GetFramingPoints(), window.GetAspectRatio());
        }

        if (window.WasKeyPressed(Key::F))
        {
            camera.Frame(scene.GetFramingPoints(), window.GetAspectRatio());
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

    // Loads a model file (OBJ or STL) and uploads it. Returns nullptr (after printing
    // why) on failure. `tints` recolors named materials: STL has no materials and
    // .mtl files are not read yet, so everything starts as the default grey.
    const Model* LoadModelFile(Scene& scene, const std::filesystem::path& path,
        std::initializer_list<std::pair<const char*, glm::vec3>> tints = {})
    {
        const auto start = std::chrono::steady_clock::now();

        std::string error;
        std::optional<ModelData> data = ModelLoader::Load(path, error);

        if (!data)
        {
            std::cerr << "Failed to load model: " << error << std::endl;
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
        const Model* torus = LoadModelFile(scene, "assets/models/torus.obj",
            { { "Default", { 0.85f, 0.45f, 0.30f } } });

        // n-gon caps, two materials, flat shading ("s off"), negative indices
        const Model* prism = LoadModelFile(scene, "assets/models/prism.obj",
            { { "Side", { 0.25f, 0.65f, 0.70f } }, { "Cap", { 0.92f, 0.88f, 0.78f } } });

        // explicit normals and per-vertex colors
        const Model* pyramid = LoadModelFile(scene, "assets/models/pyramid.obj");

        // binary STL (header starts with "solid"): smooth curves and sharp edges
        // from one crease angle
        const Model* pawn = LoadModelFile(scene, "assets/models/pawn.stl",
            { { "Default", { 0.90f, 0.86f, 0.78f } } });

        // ASCII STL: a CAD-style part with only sharp edges
        const Model* gear = LoadModelFile(scene, "assets/models/gear.stl",
            { { "Default", { 0.55f, 0.60f, 0.68f } } });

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

        // STL files are Z-up (CAD / 3D printing convention). The scene object picks
        // that up from the model and corrects it, so no manual rotation is needed.
        if (pawn)
        {
            t = {};
            t.position = { -1.1f, 0.0f, 1.9f };
            scene.AddObject("Pawn", pawn, t);
        }

        if (gear)
        {
            // lies flat, as it would on a print bed (press U to flip it to Y-up)
            t = {};
            t.position = { 0.7f, 0.0f, -2.3f };
            scene.AddObject("Gear", gear, t);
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

    // start with everything in view
    OrbitCamera camera;
    camera.Frame(scene.GetFramingPoints(), window.GetAspectRatio());

    double lastTime = window.GetTime();

    while (!window.ShouldClose())
    {
        // time since the previous frame, used for frame-rate independent motion
        const double currentTime = window.GetTime();
        const float deltaTime = static_cast<float>(currentTime - lastTime);
        lastTime = currentTime;

        UpdateCameraFromInput(window, camera, scene);

        if (window.WasKeyPressed(Key::B))
        {
            renderer.SetShowBounds(!renderer.GetShowBounds());
        }

        // Up-axis conventions are only a guess (an OBJ can be Z-up too), so let the
        // user flip the newest object. It is then set back down on the grid.
        if (window.WasKeyPressed(Key::U) && !scene.GetObjects().empty())
        {
            SceneObject& object = scene.GetObjects().back();
            object.upAxis = (object.upAxis == UpAxis::Y) ? UpAxis::Z : UpAxis::Y;
            Scene::PlaceOnGround(object);

            std::cout << "'" << object.name << "' is now " << ToString(object.upAxis) << std::endl;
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
