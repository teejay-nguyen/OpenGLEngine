#include "Scene.h"

#include <algorithm>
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

void Scene::PlaceBesideOthers(std::size_t index)
{
    if (index >= m_Objects.size())
    {
        return;
    }

    SceneObject& object = m_Objects[index];

    // the object's bounds as if it sat at the origin
    object.transform.position = glm::vec3(0.0f);
    const AABB own = GetWorldBounds(object);

    if (!own.IsValid())
    {
        return;
    }

    AABB others;

    for (std::size_t i = 0; i < m_Objects.size(); ++i)
    {
        if (i != index)
        {
            others.Expand(GetWorldBounds(m_Objects[i]));
        }
    }

    const glm::vec3 center = own.GetCenter();

    // resting on y = 0
    object.transform.position.y = -own.min.y;

    if (!others.IsValid())
    {
        object.transform.position.x = -center.x;
        object.transform.position.z = -center.z;
        return;
    }

    // a gap proportional to the larger footprint, so it reads the same at any scale
    const glm::vec3 ownSize = own.GetSize();
    const glm::vec3 otherSize = others.GetSize();
    const float gap = 0.25f * std::max({ ownSize.x, ownSize.z, otherSize.x, otherSize.z });

    object.transform.position.x = others.max.x + gap - own.min.x;
    object.transform.position.z = others.GetCenter().z - center.z;
}

void Scene::Clear()
{
    // objects point at models, so drop them first
    m_Objects.clear();
    m_Models.clear();
}
