#include "CollisionManager.hpp"

#include <algorithm>

void CollisionManager::add(Entity& entity) {
    for (Entity*& registered : m_entities) {
        if (registered->id == entity.id) {
            registered = &entity;   // same id: replace, keep its position in the list
            return;
        }
    }
    m_entities.push_back(&entity);
}

void CollisionManager::remove(EntityId id) {
    m_entities.erase(std::remove_if(m_entities.begin(), m_entities.end(),
                                    [id](const Entity* e) { return e->id == id; }),
                     m_entities.end());
}

void CollisionManager::clear() noexcept {
    m_entities.clear();
}

std::size_t CollisionManager::size() const noexcept {
    return m_entities.size();
}

std::vector<CollisionPair> CollisionManager::findCollisions() const {
    std::vector<CollisionPair> pairs;

    // j starts at i + 1: never (a,a), and (b,a) is never tested after (a,b).
    for (std::size_t i = 0; i < m_entities.size(); ++i) {
        const Entity& a = *m_entities[i];
        if (!a.active) {
            continue;
        }
        const AABB boxA = a.bounds();

        for (std::size_t j = i + 1; j < m_entities.size(); ++j) {
            const Entity& b = *m_entities[j];
            if (b.active && boxA.intersects(b.bounds())) {
                pairs.push_back({a.id, b.id});
            }
        }
    }
    return pairs;
}
