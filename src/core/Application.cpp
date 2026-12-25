#include "Application.h"

#include "graphics/Color.h"
#include "graphics/Model.h"
#include "graphics/ModelData.h"
#include "graphics/Renderer.h"
#include "graphics/Window.h"
#include "io/ModelLoader.h"
#include "platform/FileDialog.h"
#include "scene/OrbitCamera.h"
#include "scene/Scene.h"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <initializer_list>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <system_error>
#include <utility>
#include <vector>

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

    // UTF-8 text of a path, for names and the window title. (path::string() uses the
    // platform's narrow encoding, which is not UTF-8 everywhere.)
    std::string ToUtf8(const std::filesystem::path& path)
    {
        const std::u8string text = path.u8string();
        return std::string(text.begin(), text.end());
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
                  << model->GetTriangleCount() << " triangles, "
                  << model->GetTextureCount() << " texture(s)" << std::endl;

        return scene.AddModel(std::move(model));
    }

    // Loads a model file (OBJ or STL) and uploads it. Returns nullptr (after printing
    // why) on failure. `tints` recolors named materials, for formats that carry no
    // colors of their own (STL, or an OBJ without a .mtl library).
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

        std::cout << "Loaded '" << ToUtf8(path) << "' in " << elapsed.count() << " ms" << std::endl;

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

    // Supported model files directly inside a folder, in name order.
    std::vector<std::filesystem::path> ListModelFiles(const std::filesystem::path& folder)
    {
        std::vector<std::filesystem::path> files;
        std::error_code error;

        for (const auto& entry : std::filesystem::directory_iterator(folder, error))
        {
            if (entry.is_regular_file(error) && ModelLoader::IsSupported(entry.path()))
            {
                files.push_back(entry.path());
            }
        }

        std::sort(files.begin(), files.end());
        return files;
    }

    // Loads files from the command line, drag-and-drop or the file dialog. Each one
    // becomes an object named after the file, set on the ground beside what is already
    // in the scene. Folders open every model file directly inside them. Files that
    // fail are reported and skipped. Returns how many objects were added.
    std::size_t OpenFiles(Scene& scene, const std::vector<std::filesystem::path>& paths)
    {
        std::vector<std::filesystem::path> files;

        for (const std::filesystem::path& path : paths)
        {
            std::error_code error;

            if (std::filesystem::is_directory(path, error))
            {
                const auto inFolder = ListModelFiles(path);

                if (inFolder.empty())
                {
                    std::cerr << "No .obj or .stl files in '" << ToUtf8(path) << "'" << std::endl;
                }

                files.insert(files.end(), inFolder.begin(), inFolder.end());
            }
            else if (ModelLoader::IsSupported(path))
            {
                files.push_back(path);
            }
            else
            {
                std::cerr << "Skipping '" << ToUtf8(path) << "': not a supported model file (.obj, .stl)" << std::endl;
            }
        }

        std::size_t added = 0;

        for (const std::filesystem::path& file : files)
        {
            if (const Model* model = LoadModelFile(scene, file))
            {
                const std::size_t index = scene.AddObject(ToUtf8(file.stem()), model);
                scene.PlaceBesideOthers(index);
                ++added;
            }
        }

        return added;
    }

    // "Graphics Engine - pawn" for one object, "Graphics Engine - 5 objects" for more
    void UpdateTitle(Window& window, const Scene& scene)
    {
        std::string title = "Graphics Engine";
        const auto& objects = scene.GetObjects();

        if (objects.size() == 1)
        {
            title += " - " + objects.front().name;
        }
        else if (objects.size() > 1)
        {
            title += " - " + std::to_string(objects.size()) + " objects";
        }

        window.SetTitle(title);
    }

    // Demo content shown when the engine is started without files.
    // Returns false if nothing could be loaded; `spinningObject` is the object to animate.
    bool BuildDemoScene(Scene& scene, std::size_t& spinningObject)
    {
        // quads with v/vt only: normals generated, smooth across the UV seam;
        // torus.mtl maps a labeled UV test grid (PNG) onto it
        const Model* torus = LoadModelFile(scene, "assets/models/torus.obj");

        // n-gon caps, flat shading ("s off"), negative indices;
        // two materials whose colors come from prism.mtl
        const Model* prism = LoadModelFile(scene, "assets/models/prism.obj");

        // textured cube: JPEG texture via crate.mtl, explicit normals and UVs
        const Model* crate = LoadModelFile(scene, "assets/models/crate.obj");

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

        if (crate)
        {
            t = {};
            t.position = { 1.6f, 0.0f, 1.7f };
            t.rotation = { 0.0f, -25.0f, 0.0f };
            scene.AddObject("Crate", crate, t);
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

void Application::Run(const std::vector<std::filesystem::path>& files)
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

    // files given on the command line (e.g. "Open with", or a file dropped onto the
    // exe) replace the demo; an empty scene is fine, files can be opened later
    if (files.empty())
    {
        BuildDemoScene(scene, spinningObject);
    }
    else
    {
        OpenFiles(scene, files);
    }

    UpdateTitle(window, scene);

    // start with everything in view
    OrbitCamera camera;
    camera.Frame(scene.GetFramingPoints(), window.GetAspectRatio());

    std::cout << "Drop .obj/.stl files (or folders) onto the window, or press O to open; "
                 "Delete clears the scene" << std::endl;

    double lastTime = window.GetTime();

    while (!window.ShouldClose())
    {
        // time since the previous frame, used for frame-rate independent motion
        const double currentTime = window.GetTime();
        const float deltaTime = static_cast<float>(currentTime - lastTime);
        lastTime = currentTime;

        // --- Opening files: drag-and-drop and the file dialog add to the scene ---
        std::vector<std::filesystem::path> toOpen = window.TakeDroppedPaths();

        if (window.WasKeyPressed(Key::O))
        {
            // modal: the loop (and rendering) pauses until the dialog closes
            const auto chosen = FileDialog::OpenModelFiles(window.GetNativeHandle(),
                [&window] { window.PollEventsIgnoringInput(); });
            toOpen.insert(toOpen.end(), chosen.begin(), chosen.end());
        }

        if (!toOpen.empty() && OpenFiles(scene, toOpen) > 0)
        {
            // keep the viewing angle, bring everything (old and new) into view
            camera.Frame(scene.GetFramingPoints(), window.GetAspectRatio());
            UpdateTitle(window, scene);
        }

        if (window.WasKeyPressed(Key::Delete) && !scene.GetObjects().empty())
        {
            scene.Clear();
            spinningObject = SIZE_MAX;
            UpdateTitle(window, scene);
            std::cout << "Scene cleared" << std::endl;
        }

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
