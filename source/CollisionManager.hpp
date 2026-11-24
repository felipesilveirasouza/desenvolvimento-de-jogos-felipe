#ifndef GAME_COLLISIONMANAGER_HPP
#define GAME_COLLISIONMANAGER_HPP

#include <cstddef>
#include <vector>

#include "Global.hpp"
#include "Entity.hpp"

/**
 * @file CollisionManager.hpp
 * @brief Keeps the list of collidable entities and finds the overlapping pairs.
 *
 * This is the broad phase of the game: the manager knows every entity that can
 * collide and, once per frame, tests them two by two with the narrow-phase
 * AABB test of Collision2D. The game then handles each pair in one place.
 *
 * The manager does NOT own the entities. It keeps pointers, so it always reads
 * their current position and active flag. The owner must remove an entity
 * (by its id) before destroying it.
 */

/// Two entities whose boxes overlap. `first` was registered before `second`.
struct CollisionPair {
    EntityId first{0};
    EntityId second{0};
};

class CollisionManager {
public:
    /**
     * @brief Registers an entity under its id.
     * @details If the id is already registered, the old entry is replaced in
     *          place, so each id has a single entry.
     * @pre The entity outlives its registration.
     */
    void add(Entity& entity);

    /// Removes the entity with this id. An unknown id does nothing.
    void remove(EntityId id);

    /// Removes every entity.
    void clear() noexcept;

    /// Number of registered entities.
    [[nodiscard]] std::size_t size() const noexcept;

    /**
     * @brief Every pair of active entities whose boxes intersect.
     * @post Each pair appears once; no pair has the same id twice; inactive
     *       entities appear in no pair.
     */
    [[nodiscard]] std::vector<CollisionPair> findCollisions() const;

private:
    std::vector<Entity*> m_entities;   ///< Registration order; not owned.
};

#endif // GAME_COLLISIONMANAGER_HPP
