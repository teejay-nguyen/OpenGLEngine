#include "Scene.h"

#include <utility>

const Model* Scene::AddModel(std::unique_ptr<Model> model)
{
    if (!model)
    {
        return nullptr;
    }

    m_Models.push_back(std::move(model));
    return m_Models.back().get();
}

std::size_t Scene::AddObject(std::string name, const Model* model, const Transform& transform)
{
    SceneObject object;
    object.name = std::move(name);
    object.model = model;
    object.transform = transform;
    object.upAxis = model ? model->GetUpAxis() : UpAxis::Y;

    m_Objects.push_back(std::move(object));
    return m_Objects.size() - 1;
}

AABB Scene::GetWorldBounds(const SceneObject& object)
{
    if (!object.model)
    {
        return {};
    }

    return object.model->GetBounds().Transformed(object.GetWorldMatrix());
}

AABB Scene::GetWorldBounds() const
{
    AABB bounds;

    for (const SceneObject& object : m_Objects)
    {
        bounds.Expand(GetWorldBounds(object));
    }

    return bounds;
}

void Scene::PlaceOnGround(SceneObject& object)
{
    const AABB bounds = GetWorldBounds(object);

    if (bounds.IsValid())
    {
        object.transform.position.y -= bounds.min.y;
    }
}

std::vector<glm::vec3> Scene::GetFramingPoints() const
{
    std::vector<glm::vec3> points;
    points.reserve(m_Objects.size() * 8);

    for (const SceneObject& object : m_Objects)
    {
        if (!object.model || !object.model->GetBounds().IsValid())
        {
            continue;
        }

        const glm::mat4 world = object.GetWorldMatrix();

        for (const glm::vec3& corner : object.model->GetBounds().GetCorners())
        {
            points.push_back(glm::vec3(world * glm::vec4(corner, 1.0f)));
        }
    }

    return points;
}
