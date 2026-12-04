#include "Arena.hpp"

#include <algorithm>
#include <cmath>
#include <queue>

namespace {

/// Minimum share of free cells, in percent, for a map to be playable.
constexpr int MIN_FREE_PERCENT = 40;

constexpr int   MIN_WIND_ZONES    = 2;
constexpr int   MAX_WIND_ZONES    = 4;
constexpr int   WIND_STRIP_TILES  = 2;        ///< Thickness of a wind strip.
constexpr float WIND_ACCELERATION = 500.0f;   ///< Pixels per second squared.

constexpr int   MIN_SPIKES          = 3;
constexpr int   MAX_SPIKES          = 6;
constexpr float SPIKE_SAFE_DISTANCE = 3.0f;   ///< Tiles from the hero start.

constexpr int   SPAWN_TRIES = 100;

/// Uniform integer in [lo, hi].
[[nodiscard]] int randomInt(std::mt19937& rng, int lo, int hi) {
    return std::uniform_int_distribution<int>(lo, hi)(rng);
}

/// Collects the room of every leaf of the BSP tree.
void collectRooms(const BSPNode& node, std::vector<Rect>& rooms) {
    if (node.isLeaf()) {
        rooms.push_back(node.room);
        return;
    }
    collectRooms(*node.left, rooms);
    collectRooms(*node.right, rooms);
}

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
    std::vector<Rect> rooms;
    unsigned usedSeed = seed;
    for (;; ++usedSeed) {
        Dungeon2D dungeon(WIDTH_TILES, HEIGHT_TILES);
        dungeon.generate(usedSeed);
        m_map.loadFromDungeon(dungeon);
        if (isPlayable(m_map)) {
            rooms.clear();
            collectRooms(*dungeon.root, rooms);
            break;
        }
    }

    int col = 0, row = 0;
    m_map.randomEmptyCell(col, row);
    m_heroStart = m_map.toWorld(col, row);

    // Wind and spikes come from the seed, so the same map gets the same zones.
    std::mt19937 rng(usedSeed);
    placeWindZones(rooms, rng);
    placeSpikes(rng);
}

void Arena::loadMap(const TileMap& map) {
    m_map = map;
    int col = 0, row = 0;
    m_map.randomEmptyCell(col, row);
    m_heroStart = m_map.toWorld(col, row);
    m_windZones.clear();
    m_spikes.clear();
}

void Arena::placeWindZones(const std::vector<Rect>& rooms, std::mt19937& rng) {
    m_windZones.clear();
    if (rooms.empty()) {
        return;
    }
    std::vector<Rect> shuffled = rooms;
    std::shuffle(shuffled.begin(), shuffled.end(), rng);

    const int count = randomInt(rng, MIN_WIND_ZONES, MAX_WIND_ZONES);
    for (int i = 0; i < count; ++i) {
        // One zone per room; only a map with fewer rooms than zones reuses one.
        const Rect& room = shuffled[static_cast<std::size_t>(i) % shuffled.size()];
        const float sign = randomInt(rng, 0, 1) == 0 ? 1.0f : -1.0f;

        WindZone zone;
        if (randomInt(rng, 0, 1) == 0) {
            // Horizontal strip across the room, wind blowing along X.
            const int top = randomInt(rng, room.top, room.bottom - WIND_STRIP_TILES + 1);
            zone.cells = Rect{ room.left, top, room.right, top + WIND_STRIP_TILES - 1 };
            zone.acceleration = Vector2D(sign * WIND_ACCELERATION, 0.0f);
        } else {
            // Vertical strip down the room, wind blowing along Y.
            const int left = randomInt(rng, room.left, room.right - WIND_STRIP_TILES + 1);
            zone.cells = Rect{ left, room.top, left + WIND_STRIP_TILES - 1, room.bottom };
            zone.acceleration = Vector2D(0.0f, sign * WIND_ACCELERATION);
        }
        m_windZones.push_back(zone);
    }
}

void Arena::placeSpikes(std::mt19937& rng) {
    std::vector<Vector2D> candidates;
    for (int row = 0; row < m_map.height(); ++row) {
        for (int col = 0; col < m_map.width(); ++col) {
            const Vector2D centre = m_map.toWorld(col, row);
            if (!m_map.isWall(col, row)
                && (centre - m_heroStart).length() >= SPIKE_SAFE_DISTANCE * TILE_SIZE) {
                candidates.push_back(centre);
            }
        }
    }
    std::shuffle(candidates.begin(), candidates.end(), rng);

    const int wanted = randomInt(rng, MIN_SPIKES, MAX_SPIKES);
    const std::size_t count = std::min(candidates.size(), static_cast<std::size_t>(wanted));
    m_spikes.assign(candidates.begin(), candidates.begin() + static_cast<std::ptrdiff_t>(count));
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

const std::vector<WindZone>& Arena::windZones() const noexcept {
    return m_windZones;
}

Vector2D Arena::windAt(const Vector2D& world) const {
    int col = 0, row = 0;
    m_map.toIndices(world, col, row);

    Vector2D total;
    for (const WindZone& zone : m_windZones) {
        if (col >= zone.cells.left && col <= zone.cells.right
            && row >= zone.cells.top && row <= zone.cells.bottom) {
            total += zone.acceleration;
        }
    }
    return total;
}

const std::vector<Vector2D>& Arena::spikes() const noexcept {
    return m_spikes;
}

Vector2D Arena::randomCellAwayFrom(const Vector2D& from, float minTiles) const {
    const float minDistance = minTiles * TILE_SIZE;
    Vector2D farthest;
    float farthestDistance = -1.0f;

    for (int i = 0; i < SPAWN_TRIES; ++i) {
        int col = 0, row = 0;
        m_map.randomEmptyCell(col, row);
        const Vector2D centre = m_map.toWorld(col, row);
        const float distance = (centre - from).length();
        if (distance >= minDistance) {
            return centre;
        }
        if (distance > farthestDistance) {
            farthest = centre;
            farthestDistance = distance;
        }
    }
    return farthest;   // no draw was far enough: the best one found
}

Vector2D Arena::nextStepToward(const Vector2D& from, const Vector2D& to) const {
    const int width  = m_map.width();
    const int height = m_map.height();
    int fromCol = 0, fromRow = 0, toCol = 0, toRow = 0;
    m_map.toIndices(from, fromCol, fromRow);
    m_map.toIndices(to, toCol, toRow);

    auto inside = [&](int col, int row) {
        return col >= 0 && row >= 0 && col < width && row < height;
    };
    if ((fromCol == toCol && fromRow == toRow)
        || !inside(fromCol, fromRow) || !inside(toCol, toRow)
        || m_map.isWall(toCol, toRow)) {
        return to;
    }

    // Breadth-first search FROM THE TARGET: afterwards distance[cell] is the
    // number of steps from that cell to the target.
    std::vector<int> distance(static_cast<std::size_t>(width) * height, -1);
    std::queue<int> frontier;
    distance[toRow * width + toCol] = 0;
    frontier.push(toRow * width + toCol);

    constexpr int DCOL[4] = { 1, -1, 0, 0 };
    constexpr int DROW[4] = { 0, 0, 1, -1 };

    while (!frontier.empty()) {
        const int cell = frontier.front();
        frontier.pop();
        const int col = cell % width;
        const int row = cell / width;
        for (int k = 0; k < 4; ++k) {
            const int nCol = col + DCOL[k];
            const int nRow = row + DROW[k];
            if (!inside(nCol, nRow) || m_map.isWall(nCol, nRow)) {
                continue;
            }
            const int next = nRow * width + nCol;
            if (distance[next] == -1) {
                distance[next] = distance[cell] + 1;
                frontier.push(next);
            }
        }
    }

    // Step to the neighbour that is one step closer to the target.
    const int here = distance[fromRow * width + fromCol];
    if (here <= 0) {
        return to;   // the target cannot be reached from here
    }
    for (int k = 0; k < 4; ++k) {
        const int nCol = fromCol + DCOL[k];
        const int nRow = fromRow + DROW[k];
        if (inside(nCol, nRow) && distance[nRow * width + nCol] == here - 1) {
            return m_map.toWorld(nCol, nRow);
        }
    }
    return to;
}

bool Arena::hasClearShot(const Vector2D& from, const Vector2D& to, float halfExtent) const {
    const Vector2D offset = to - from;
    const Vector2D half(halfExtent, halfExtent);
    // A step no longer than the half side: consecutive boxes overlap, so no
    // wall cell can fit between two of them.
    const int steps = std::max(1, static_cast<int>(std::ceil(offset.length() / halfExtent)));
    for (int i = 0; i <= steps; ++i) {
        const Vector2D centre = from + offset * (static_cast<float>(i) / steps);
        if (overlapsWall(AABB{centre - half, centre + half})) {
            return false;
        }
    }
    return true;
}
