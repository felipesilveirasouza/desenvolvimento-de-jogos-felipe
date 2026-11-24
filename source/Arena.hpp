#ifndef GAME_ARENA_HPP
#define GAME_ARENA_HPP

#include "Global.hpp"
#include "Vector2D.hpp"
#include "Collision2D.hpp"
#include "Entity.hpp"
#include "TileMap.hpp"

/**
 * @file Arena.hpp
 * @brief The playing field: the tile map and the walls.
 *
 * The arena is a Dungeon2D rasterized into a TileMap. It answers the
 * questions the game asks about the scenery: is this box inside a wall? Where
 * does a body end up after one step, without crossing walls?
 *
 * The arena knows nothing about SFML: it does not draw and reads no input.
 */
class Arena {
public:
    static constexpr int WIDTH_TILES  = 30;   ///< 30 x 64 = 1920 px.
    static constexpr int HEIGHT_TILES = 17;   ///< 17 x 64 = 1088 px.

    /**
     * @brief Builds a new arena from a seed.
     * @details Generates a 30 x 17 Dungeon2D. While fewer than 40% of the
     *          cells are free, tries the next seed (seed+1, seed+2, ...).
     *          Then chooses the hero's start cell.
     */
    void generate(unsigned seed);

    /// Uses an already built map (for example, loaded from a CSV).
    void loadMap(const TileMap& map);

    [[nodiscard]] const TileMap& map() const noexcept;

    /// True when at least 40% of the map's cells are free.
    [[nodiscard]] static bool isPlayable(const TileMap& map);

    /// Centre of the free cell where the hero starts.
    [[nodiscard]] Vector2D heroStart() const noexcept;

    /// True if any cell under the box is a wall or lies outside the map.
    [[nodiscard]] bool overlapsWall(const AABB& box) const;

    /**
     * @brief Moves a body one step without letting it enter a wall.
     * @details Integrates the body (RigidBody2D), then applies the movement
     *          one axis at a time: an axis that would put the box in a wall is
     *          undone and its velocity becomes zero, so the body slides along
     *          the wall on the other axis.
     * @return true if a wall blocked the body on any axis.
     */
    bool moveBody(Entity& entity, float dt) const;

private:
    TileMap  m_map;
    Vector2D m_heroStart;
};

#endif // GAME_ARENA_HPP
