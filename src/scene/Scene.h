#pragma once

#include "graphics/Model.h"
#include "math/AABB.h"
#include "math/UpAxis.h"
#include "scene/Light.h"
#include "scene/Transform.h"

#include <cstddef>
#include <memory>
#include <string>
#include <vector>

// An instance of a model placed in the world. Many objects can share one Model
// (the GPU data is stored once; each object only adds a transform).
struct SceneObject
{
    std::string name;
    const Model* model = nullptr;
    Transform transform;

    // How the model's own axes are oriented. Applied before the transform, so the
    // transform always works in the engine's Y-up space (e.g. rotation.y spins
    // the object around the vertical axis even for a Z-up STL).
    UpAxis upAxis = UpAxis::Y;

    // object space -> world space
    glm::mat4 GetWorldMatrix() const
    {
        return transform.GetMatrix() * UpAxisToYUp(upAxis);
    }
};

// Everything that gets drawn: the models (assets), the objects that place
// them in the world, and the lighting.
class Scene
{
public:
    Scene() = default;

    // Objects hold raw pointers to models owned here; copying would leave
    // them pointing into the original Scene.
    Scene(const Scene&) = delete;
    Scene& operator=(const Scene&) = delete;

    // Takes ownership of a model. The returned pointer stays valid for the
    // Scene's lifetime (models live behind unique_ptr, so the vector can grow).
    const Model* AddModel(std::unique_ptr<Model> model);

    // Places a model in the world, with the up axis of the model's file format.
    // Returns the object's index.
    std::size_t AddObject(std::string name, const Model* model, const Transform& transform = {});

    std::vector<SceneObject>& GetObjects() { return m_Objects; }
    const std::vector<SceneObject>& GetObjects() const { return m_Objects; }

    // one object's model bounds, moved into world space by its transform
    static AABB GetWorldBounds(const SceneObject& object);

    // bounds of every object in the scene (invalid if the scene is empty)
    AABB GetWorldBounds() const;

    // Corners of every object's model bounds, in world space. A tighter set of points
    // to frame than the corners of the scene's AABB (which is mostly empty space).
    std::vector<glm::vec3> GetFramingPoints() const;

    // Moves an object vertically so the bottom of its world bounds touches y = 0.
    static void PlaceOnGround(SceneObject& object);

    // Positions a newly added object on the ground: centered on the origin if it is
    // the only object, otherwise in a row to the +X side of the others. Its own
    // translation is replaced, so files authored far from the origin land in view.
    void PlaceBesideOthers(std::size_t index);

    // Removes every object and model (freeing their GPU data). Lighting is kept.
    void Clear();

    DirectionalLight& GetLight() { return m_Light; }
    const DirectionalLight& GetLight() const { return m_Light; }

    HemisphereAmbient& GetAmbient() { return m_Ambient; }
    const HemisphereAmbient& GetAmbient() const { return m_Ambient; }

private:
    std::vector<std::unique_ptr<Model>> m_Models;
    std::vector<SceneObject> m_Objects;

    DirectionalLight m_Light;
    HemisphereAmbient m_Ambient;
};
