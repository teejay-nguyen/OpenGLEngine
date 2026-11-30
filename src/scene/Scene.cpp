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
    m_Objects.push_back({ std::move(name), model, transform });
    return m_Objects.size() - 1;
}

AABB Scene::GetWorldBounds(const SceneObject& object)
{
    if (!object.model)
    {
        return {};
    }

    return object.model->GetBounds().Transformed(object.transform.GetMatrix());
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
