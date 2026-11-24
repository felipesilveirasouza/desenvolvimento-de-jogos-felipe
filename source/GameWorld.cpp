#include "GameWorld.hpp"

#include <algorithm>

namespace {

constexpr int   START_LIVES   = 3;
constexpr float HERO_SPEED    = 240.0f;   ///< Pixels per second.
constexpr float STEERING_GAIN = 12.0f;    ///< 1 / seconds: how fast velocity follows the input.

constexpr float HERO_SHOT_SPEED    = 600.0f;   ///< Pixels per second.
constexpr float HERO_FIRE_INTERVAL = 0.25f;    ///< Seconds between two hero shots.

/// Half side of the box of each kind, in pixels.
[[nodiscard]] float halfExtentFor(ActorKind kind) {
    switch (kind) {
        case ActorKind::HeroShot:
        case ActorKind::EnemyShot: return 6.0f;
        case ActorKind::Spike:
        case ActorKind::Potion:    return 20.0f;
        default:                   return 24.0f;   // hero and enemies fit 3-tile corridors
    }
}

[[nodiscard]] bool isShot(ActorKind kind) {
    return kind == ActorKind::HeroShot || kind == ActorKind::EnemyShot;
}

/// Spikes and potions stay where they were placed; everything else moves.
[[nodiscard]] bool moves(ActorKind kind) {
    return kind != ActorKind::Spike && kind != ActorKind::Potion;
}

/// Steering: accelerate toward the desired velocity instead of overwriting it,
/// so other forces (the wind) still act on the body.
void steer(Actor& actor, const Vector2D& desired) {
    actor.body.acceleration += (desired - actor.body.velocity) * STEERING_GAIN;
}

} // namespace

// --- Match setup -------------------------------------------------------------

void GameWorld::startMatch(unsigned seed) {
    m_arena.generate(seed);
    begin(m_arena.heroStart());
    m_wave = 1;
}

void GameWorld::startScene(const Arena& arena, const Vector2D& heroPosition) {
    m_arena = arena;
    begin(heroPosition);
    m_wave = 0;
}

void GameWorld::begin(const Vector2D& heroPosition) {
    m_collisions.clear();
    m_actors.clear();
    m_nextId = INITIAL_ENTITY_ID;
    m_lives  = START_LIVES;
    m_score  = 0;
    m_status = MatchStatus::Playing;
    m_facing = Vector2D(1.0f, 0.0f);   // before any movement, shots go right
    m_hero   = &spawn(ActorKind::Hero, heroPosition);
}

Actor& GameWorld::spawn(ActorKind kind, const Vector2D& position) {
    auto actor = std::make_unique<Actor>();
    actor->kind = kind;
    actor->id   = (kind == ActorKind::Hero) ? PLAYER_ID : m_nextId++;
    actor->body.position = position;
    const float half = halfExtentFor(kind);
    actor->collision.halfExtents = Vector2D(half, half);

    Actor& ref = *actor;
    m_actors.push_back(std::move(actor));
    m_collisions.add(ref);
    return ref;
}

// --- One step ----------------------------------------------------------------

void GameWorld::update(float dt, const PlayerInput& input) {
    if (m_status != MatchStatus::Playing) {
        return;
    }
    updateTimers(dt);
    // Forces are rebuilt every step: steering, then wind.
    for (auto& actor : m_actors) {
        actor->body.acceleration = Vector2D();
    }
    steerHero(input);
    if (input.fire) {
        fireHeroShot();
    }
    moveActors(dt);
    sweep();
}

void GameWorld::updateTimers(float dt) {
    m_hero->cooldown = std::max(0.0f, m_hero->cooldown - dt);
}

void GameWorld::steerHero(const PlayerInput& input) {
    Vector2D desired;
    if (input.move.length() > EPSILON) {
        // Normalized, so the diagonal is as fast as a single arrow.
        m_facing = input.move.normalized();
        desired  = m_facing * HERO_SPEED;
    }
    steer(*m_hero, desired);
}

void GameWorld::fireHeroShot() {
    if (m_hero->cooldown > 0.0f) {
        return;
    }
    Actor& shot = spawn(ActorKind::HeroShot, m_hero->body.position);
    shot.body.velocity = m_facing * HERO_SHOT_SPEED;
    m_hero->cooldown   = HERO_FIRE_INTERVAL;
}

void GameWorld::moveActors(float dt) {
    for (auto& actor : m_actors) {
        if (!actor->active || !moves(actor->kind)) {
            continue;
        }
        // Shots have no steering: only the wind bends them.
        actor->body.acceleration += m_arena.windAt(actor->body.position);
        const bool hitWall = m_arena.moveBody(*actor, dt);
        if (hitWall && isShot(actor->kind)) {
            actor->active = false;   // removed by the sweep at the end of the step
        }
    }
}

void GameWorld::sweep() {
    // Leave the manager first: it holds raw pointers to the actors.
    for (const auto& actor : m_actors) {
        if (!actor->active) {
            m_collisions.remove(actor->id);
        }
    }
    m_actors.erase(std::remove_if(m_actors.begin(), m_actors.end(),
                                  [](const std::unique_ptr<Actor>& a) { return !a->active; }),
                   m_actors.end());
}

// --- Queries -----------------------------------------------------------------

int GameWorld::lives() const noexcept { return m_lives; }
int GameWorld::score() const noexcept { return m_score; }
int GameWorld::wave() const noexcept { return m_wave; }
MatchStatus GameWorld::status() const noexcept { return m_status; }

Actor& GameWorld::hero() noexcept { return *m_hero; }
const Actor& GameWorld::hero() const noexcept { return *m_hero; }

const std::vector<std::unique_ptr<Actor>>& GameWorld::actors() const noexcept { return m_actors; }
const Arena& GameWorld::arena() const noexcept { return m_arena; }
const CollisionManager& GameWorld::collisions() const noexcept { return m_collisions; }
