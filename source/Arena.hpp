#ifndef GAME_ARENA_HPP
#define GAME_ARENA_HPP

#include <random>
#include <vector>

#include "Global.hpp"
#include "Vector2D.hpp"
#include "Dungeon2D.hpp"
#include "Collision2D.hpp"
#include "Entity.hpp"
#include "TileMap.hpp"

/**
 * @file Arena.hpp
 * @brief The playing field: tile map, walls, wind zones, spikes and spawn cells.
 *
 * The arena is a Dungeon2D rasterized into a TileMap. It answers the
 * questions the game asks about the scenery: is this box inside a wall? Where
 * does a body end up after one step, without crossing walls? How hard does the
 * wind push here? Where can an enemy appear? Which way around the walls
 * leads to the hero?
 *
 * The arena knows nothing about SFML: it does not draw and reads no input.
 */
/**
 * @brief A strip of free cells where the wind pushes every body.
 * @details `cells` is in tile units, corners included (like Dungeon2D rooms).
 *          `acceleration` points along one axis, in pixels per second squared.
 */
struct WindZone {
    Rect     cells;
    Vector2D acceleration;
};

class Arena {
public:
    static constexpr int WIDTH_TILES  = 30;   ///< 30 x 64 = 1920 px.
    static constexpr int HEIGHT_TILES = 17;   ///< 17 x 64 = 1088 px.

    /**
     * @brief Builds a new arena from a seed.
     * @details Generates a 30 x 17 Dungeon2D. While fewer than 40% of the
     *          cells are free, tries the next seed (seed+1, seed+2, ...).
     *          Then chooses the hero's start cell, 2 to 4 wind zones (each a
     *          strip 2 tiles thick across a different room, blowing along the
     *          strip) and 3 to 6 spikes at least 3 tiles from the hero start.
     */
    void generate(unsigned seed);

    /// Uses an already built map (for example, loaded from a CSV), with no
    /// wind zones and no spikes.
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

    [[nodiscard]] const std::vector<WindZone>& windZones() const noexcept;

    /// Sum of the accelerations of the wind zones whose cells contain the point.
    [[nodiscard]] Vector2D windAt(const Vector2D& world) const;

    /// Centres of the spike cells.
    [[nodiscard]] const std::vector<Vector2D>& spikes() const noexcept;

    /**
     * @brief Centre of a random free cell at least @p minTiles tiles from @p from.
     * @details Draws with TileMap::randomEmptyCell up to 100 times. If no draw
     *          is far enough, returns the farthest cell drawn.
     */
    [[nodiscard]] Vector2D randomCellAwayFrom(const Vector2D& from, float minTiles) const;

    /**
     * @brief Next point to walk to, on a shortest path of free cells from
     *        @p from to @p to (breadth-first search, 4 neighbours).
     * @return The centre of the next cell on the path; @p to itself when both
     *         points are in the same cell or no path exists.
     */
    [[nodiscard]] Vector2D nextStepToward(const Vector2D& from, const Vector2D& to) const;

    /**
     * @brief True if a square box of half side @p halfExtent can travel in a
     *        straight line from @p from to @p to without touching a wall.
     * @details Slides the box along the segment in steps of at most
     *          @p halfExtent, so it cannot jump over the corner of a wall.
     */
    [[nodiscard]] bool hasClearShot(const Vector2D& from, const Vector2D& to,
                                    float halfExtent) const;

private:
    void placeWindZones(const std::vector<Rect>& rooms, std::mt19937& rng);
    void placeSpikes(std::mt19937& rng);

    TileMap               m_map;
    Vector2D              m_heroStart;
    std::vector<WindZone> m_windZones;
    std::vector<Vector2D> m_spikes;
};

#endif // GAME_ARENA_HPP
