#include "Arena.hpp"

#include "Dungeon2D.hpp"

namespace {

/// Minimum share of free cells, in percent, for a map to be playable.
constexpr int MIN_FREE_PERCENT = 40;

} // namespace

bool Arena::isPlayable(const TileMap& map) {
    int free = 0;
    for (int row = 0; row < map.height(); ++row) {
        for (int col = 0; col < map.width(); ++col) {
            if (!map.isWall(col, row)) {
                ++free;
            }
        }
    }
    // Integer comparison: free / total >= 40 / 100.
    return free * 100 >= MIN_FREE_PERCENT * map.width() * map.height();
}

void Arena::generate(unsigned seed) {
    for (unsigned s = seed; ; ++s) {
        Dungeon2D dungeon(WIDTH_TILES, HEIGHT_TILES);
        dungeon.generate(s);
        m_map.loadFromDungeon(dungeon);
        if (isPlayable(m_map)) {
            break;
        }
    }

    int col = 0, row = 0;
    m_map.randomEmptyCell(col, row);
    m_heroStart = m_map.toWorld(col, row);
}

void Arena::loadMap(const TileMap& map) {
    m_map = map;
    int col = 0, row = 0;
    m_map.randomEmptyCell(col, row);
    m_heroStart = m_map.toWorld(col, row);
}

const TileMap& Arena::map() const noexcept {
    return m_map;
}

Vector2D Arena::heroStart() const noexcept {
    return m_heroStart;
}

bool Arena::overlapsWall(const AABB& box) const {
    int firstCol = 0, firstRow = 0, lastCol = 0, lastRow = 0;
    m_map.toIndices(box.min, firstCol, firstRow);
    // Pull the far edge back a hair: a box that only TOUCHES the next cell
    // (max exactly on the border) is not inside it.
    m_map.toIndices(box.max - Vector2D(EPSILON, EPSILON), lastCol, lastRow);

    for (int row = firstRow; row <= lastRow; ++row) {
        for (int col = firstCol; col <= lastCol; ++col) {
            const bool outside = col < 0 || row < 0
                              || col >= m_map.width() || row >= m_map.height();
            if (outside || m_map.isWall(col, row)) {
                return true;
            }
        }
    }
    return false;
}

bool Arena::moveBody(Entity& entity, float dt) const {
    RigidBody2D& body = entity.body;
    const Vector2D start = body.position;

    body.integrate(dt);                 // new velocity and the target position
    const Vector2D target = body.position;
    bool hitWall = false;

    // X first, with the old Y.
    body.position = Vector2D(target.x, start.y);
    if (overlapsWall(entity.bounds())) {
        body.position.x = start.x;
        body.velocity.x = 0.0f;
        hitWall = true;
    }

    // Then Y, keeping whatever X was accepted.
    body.position.y = target.y;
    if (overlapsWall(entity.bounds())) {
        body.position.y = start.y;
        body.velocity.y = 0.0f;
        hitWall = true;
    }
    return hitWall;
}
