#include "Application.h"

#include "graphics/Color.h"
#include "graphics/Model.h"
#include "graphics/ModelData.h"
#include "graphics/Primitives.h"
#include "graphics/Renderer.h"
#include "graphics/Window.h"
#include "scene/OrbitCamera.h"
#include "scene/Scene.h"

#include <cstddef>
#include <iostream>
#include <memory>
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

    Material MakeMaterial(std::string name, const glm::vec3& srgbColor)
    {
        Material material;
        material.name = std::move(name);
        material.baseColor = SrgbToLinear(srgbColor);
        return material;
    }

    // Moves every vertex of a mesh (used to stack primitives inside one model).
    void Translate(MeshData& mesh, const glm::vec3& offset)
    {
        for (Vertex& vertex : mesh.vertices)
        {
            vertex.position += offset;
        }
    }

    // Uploads CPU model data and hands it to the scene.
    // This is the same path loaded OBJ/STL files will take.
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

    // Single-submesh model from one primitive and one color.
    const Model* AddPrimitiveModel(Scene& scene, std::string name, MeshData mesh, const glm::vec3& srgbColor)
    {
        ModelData data;
        data.name = std::move(name);
        data.materials.push_back(MakeMaterial(data.name, srgbColor));
        data.submeshes.push_back({ std::move(mesh), 0 });

        return AddModel(scene, data);
    }

    // Temporary demo content until models can be loaded from files.
    // Returns the index of the object to spin, or false on failure.
    bool BuildDemoScene(Scene& scene, std::size_t& spinningObject)
    {
        const glm::vec3 white { 1.0f };

        const Model* greyCube = AddPrimitiveModel(scene, "Grey Cube",
            Primitives::CreateCube(1.0f, white), { 0.80f, 0.80f, 0.82f });

        const Model* blueSphere = AddPrimitiveModel(scene, "Blue Sphere",
            Primitives::CreateSphere(0.5f, 48, 24, white), { 0.25f, 0.55f, 0.95f });

        const Model* orangeCube = AddPrimitiveModel(scene, "Orange Cube",
            Primitives::CreateCube(1.0f, white), { 0.95f, 0.55f, 0.20f });

        const Model* greenCube = AddPrimitiveModel(scene, "Green Cube",
            Primitives::CreateCube(1.0f, white), { 0.55f, 0.80f, 0.45f });

        // One model, two submeshes with different materials: a cube base with
        // a sphere on top (exercises the multi-material path OBJ files use).
        ModelData totemData;
        totemData.name = "Totem";
        totemData.materials.push_back(MakeMaterial("Base", { 0.65f, 0.20f, 0.25f }));
        totemData.materials.push_back(MakeMaterial("Orb", { 0.95f, 0.80f, 0.30f }));

        MeshData base = Primitives::CreateCube(0.8f, white);
        Translate(base, { 0.0f, 0.4f, 0.0f });

        MeshData orb = Primitives::CreateSphere(0.3f, 32, 16, white);
        Translate(orb, { 0.0f, 1.1f, 0.0f });

        totemData.submeshes.push_back({ std::move(base), 0 });
        totemData.submeshes.push_back({ std::move(orb), 1 });

        const Model* totem = AddModel(scene, totemData);

        if (!greyCube || !blueSphere || !orangeCube || !greenCube || !totem)
        {
            return false;
        }

        // Place objects. Positions rest each one on the grid (y = half its height).
        Transform t;

        t = {};
        t.position = { -1.3f, 0.5f, 0.0f };
        t.rotation = { 0.0f, 20.0f, 0.0f };
        scene.AddObject("Grey Cube", greyCube, t);

        t = {};
        t.position = { 0.0f, 0.5f, 0.0f };
        scene.AddObject("Blue Sphere", blueSphere, t);

        // the same orange model placed twice: GPU data is shared
        t = {};
        t.position = { 1.2f, 0.3f, 0.0f };
        t.scale = glm::vec3(0.6f);
        spinningObject = scene.AddObject("Orange Cube A", orangeCube, t);

        t = {};
        t.position = { 1.4f, 0.3f, -1.3f };
        t.scale = glm::vec3(0.6f);
        t.rotation = { 0.0f, 40.0f, 0.0f };
        scene.AddObject("Orange Cube B", orangeCube, t);

        // non-uniform scale: only lights correctly thanks to the normal matrix
        t = {};
        t.position = { 0.0f, 0.15f, 1.3f };
        t.scale = { 2.0f, 0.3f, 0.6f };
        t.rotation = { 0.0f, -15.0f, 0.0f };
        scene.AddObject("Green Slab", greenCube, t);

        t = {};
        t.position = { -1.0f, 0.0f, -1.6f };
        scene.AddObject("Totem", totem, t);

        return true;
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
    std::size_t spinningObject = 0;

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
        scene.GetObjects()[spinningObject].transform.rotation.y += 30.0f * deltaTime;

        renderer.BeginFrame();
        renderer.Render(scene, camera, window.GetAspectRatio());
        renderer.EndFrame();

        // present the frame and poll events (gathers next frame's input)
        window.Update();
    }
}
