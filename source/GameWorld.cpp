#include "GameWorld.hpp"

#include <algorithm>
#include <string>

namespace {

constexpr int   START_LIVES   = 3;
constexpr int   MAX_LIVES     = 5;
constexpr float INVULNERABLE_TIME = 1.0f;   ///< Seconds without damage after a hit.
constexpr float HERO_SPEED    = 240.0f;   ///< Pixels per second.
constexpr float STEERING_GAIN = 12.0f;    ///< 1 / seconds: how fast velocity follows the input.

constexpr float HERO_SHOT_SPEED    = 600.0f;   ///< Pixels per second.
constexpr float HERO_FIRE_INTERVAL = 0.25f;    ///< Seconds between two hero shots.

constexpr float CHASER_SPEED  = 150.0f;   ///< Pixels per second.
constexpr int   CHASER_POINTS = 10;

constexpr float SHOOTER_SPEED      = 110.0f;   ///< Pixels per second.
constexpr float SHOOTER_RANGE      = 8.0f;     ///< Tiles: fires within this distance.
constexpr float SHOOTER_TOO_CLOSE  = 4.0f;     ///< Tiles: backs away below this distance.
constexpr float SHOOTER_INTERVAL   = 1.5f;     ///< Seconds between two shots.
constexpr float ENEMY_SHOT_SPEED   = 320.0f;   ///< Pixels per second.
constexpr int   SHOOTER_POINTS     = 20;

constexpr int   LAST_WAVE       = 5;
constexpr int   WAVE_POINTS     = 50;
constexpr float WAVE_DELAY      = 2.0f;   ///< Seconds between a cleared wave and the next.
constexpr float SPAWN_DISTANCE  = 5.0f;   ///< Tiles: enemies appear at least this far from the hero.
constexpr float POTION_DISTANCE = 3.0f;   ///< Tiles: a new potion is not picked up at once.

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

[[nodiscard]] bool isEnemy(ActorKind kind) {
    return kind == ActorKind::Chaser || kind == ActorKind::Shooter;
}

/// Desired velocity of @p speed from @p from toward @p to (zero when already there).
[[nodiscard]] Vector2D toward(const Vector2D& from, const Vector2D& to, float speed) {
    const Vector2D offset = to - from;
    return offset.length() > EPSILON ? offset.normalized() * speed : Vector2D();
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
    for (const Vector2D& cell : m_arena.spikes()) {
        spawn(ActorKind::Spike, cell);
    }
    m_wave = 1;
    spawnWave();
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
    m_invulnerable = 0.0f;
    m_nextWaveIn   = 0.0f;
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
    if (kind == ActorKind::Shooter) {
        actor->cooldown = SHOOTER_INTERVAL;   // first shot 1.5 s after it appears
    }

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
    steerEnemies();
    moveActors(dt);
    handleCollisions();
    sweep();
    if (m_lives <= 0) {
        m_status = MatchStatus::Defeat;
        return;
    }
    updateWave(dt);
}

void GameWorld::updateTimers(float dt) {
    m_hero->cooldown = std::max(0.0f, m_hero->cooldown - dt);
    m_invulnerable   = std::max(0.0f, m_invulnerable - dt);
    for (auto& actor : m_actors) {
        if (actor->kind == ActorKind::Shooter) {
            actor->cooldown = std::max(0.0f, actor->cooldown - dt);
        }
    }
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

void GameWorld::steerEnemies() {
    const Vector2D heroAt = m_hero->body.position;
    const BTContext chaserFacts{ { "HeroAlive", m_lives > 0 ? 1 : 0 } };

    // By index: a shooter's "Shoot" adds an actor to the vector. The actors
    // themselves do not move (unique_ptr), so the reference stays valid.
    const std::size_t count = m_actors.size();
    for (std::size_t i = 0; i < count; ++i) {
        Actor& actor = *m_actors[i];
        if (!actor.active) {
            continue;
        }
        const Vector2D at = actor.body.position;
        Vector2D desired;   // "Stop" and "Hold"

        if (actor.kind == ActorKind::Chaser) {
            if (m_chaserTree.tick(chaserFacts) == "Chase") {
                // Next cell on the shortest path, so walls are walked around.
                desired = toward(at, m_arena.nextStepToward(at, heroAt), CHASER_SPEED);
            }
        } else if (actor.kind == ActorKind::Shooter) {
            const float distance = (heroAt - at).length();
            // Behind a wall the hero does not count as near: the shooter
            // walks around the wall (Approach) instead of firing into it.
            const bool clear = distance <= SHOOTER_RANGE * TILE_SIZE
                            && m_arena.hasClearShot(at, heroAt, halfExtentFor(ActorKind::EnemyShot));
            const BTContext facts{
                { "HeroInRange",  clear ? 1 : 0 },
                { "CanShoot",     actor.cooldown <= 0.0f ? 1 : 0 },
                { "HeroTooClose", clear && distance < SHOOTER_TOO_CLOSE * TILE_SIZE ? 1 : 0 } };
            const std::string command = m_shooterTree.tick(facts);
            if (command == "Shoot") {
                Actor& shot = spawn(ActorKind::EnemyShot, at);
                shot.body.velocity = toward(at, heroAt, ENEMY_SHOT_SPEED);
                actor.cooldown = SHOOTER_INTERVAL;
            } else if (command == "Retreat") {
                desired = toward(heroAt, at, SHOOTER_SPEED);   // straight away from the hero
            } else if (command == "Approach") {
                desired = toward(at, m_arena.nextStepToward(at, heroAt), SHOOTER_SPEED);
            }
        } else {
            continue;
        }
        steer(actor, desired);
    }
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

void GameWorld::handleCollisions() {
    for (const CollisionPair& pair : m_collisions.findCollisions()) {
        Actor* a = find(pair.first);
        Actor* b = find(pair.second);
        // Pairs come in registration order: try the rules both ways.
        if (a != nullptr && b != nullptr && !resolve(*a, *b)) {
            resolve(*b, *a);
        }
    }
}

bool GameWorld::resolve(Actor& a, Actor& b) {
    // Something already used up in this step (a dead enemy, a spent shot)
    // takes part in no other pair: a double hit counts once.
    if (!a.active || !b.active) {
        return true;
    }
    if (a.kind == ActorKind::HeroShot && isEnemy(b.kind)) {
        a.active = false;
        b.active = false;
        m_score += (b.kind == ActorKind::Chaser) ? CHASER_POINTS : SHOOTER_POINTS;
        return true;
    }
    if (a.kind == ActorKind::Hero && (b.kind == ActorKind::Chaser || b.kind == ActorKind::Spike)) {
        damageHero();   // the chaser and the spike stay
        return true;
    }
    if (a.kind == ActorKind::Hero && b.kind == ActorKind::EnemyShot) {
        damageHero();
        b.active = false;   // the shot is spent even if the hero is invulnerable
        return true;
    }
    if (a.kind == ActorKind::Hero && b.kind == ActorKind::Potion) {
        m_lives  = std::min(m_lives + 1, MAX_LIVES);
        b.active = false;   // consumed even at 5 lives
        return true;
    }
    return false;
}

void GameWorld::damageHero() {
    if (m_invulnerable > 0.0f) {
        return;   // a second source in the same step lands here too
    }
    --m_lives;
    m_invulnerable = INVULNERABLE_TIME;
}

Actor* GameWorld::find(EntityId id) const {
    for (const auto& actor : m_actors) {
        if (actor->id == id) {
            return actor.get();
        }
    }
    return nullptr;
}

void GameWorld::spawnWave() {
    // Wave n: 2+n chasers and n-1 shooters, each on a free cell far from the hero.
    const Vector2D heroAt = m_hero->body.position;
    for (int i = 0; i < 2 + m_wave; ++i) {
        spawn(ActorKind::Chaser, m_arena.randomCellAwayFrom(heroAt, SPAWN_DISTANCE));
    }
    for (int i = 0; i < m_wave - 1; ++i) {
        spawn(ActorKind::Shooter, m_arena.randomCellAwayFrom(heroAt, SPAWN_DISTANCE));
    }
}

void GameWorld::updateWave(float dt) {
    if (m_wave == 0) {
        return;   // a scene has no waves
    }
    if (m_nextWaveIn > 0.0f) {
        m_nextWaveIn -= dt;
        if (m_nextWaveIn <= 0.0f) {
            ++m_wave;
            spawnWave();
        }
        return;
    }
    const bool enemyLeft = std::any_of(m_actors.begin(), m_actors.end(),
        [](const std::unique_ptr<Actor>& a) { return isEnemy(a->kind); });
    if (enemyLeft) {
        return;
    }
    // The wave is cleared (checked once: afterwards m_nextWaveIn > 0 or the match is won).
    m_score += WAVE_POINTS;
    if (m_wave == LAST_WAVE) {
        m_status = MatchStatus::Victory;
        return;
    }
    m_nextWaveIn = WAVE_DELAY;
    spawn(ActorKind::Potion, m_arena.randomCellAwayFrom(m_hero->body.position, POTION_DISTANCE));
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
bool GameWorld::heroInvulnerable() const noexcept { return m_invulnerable > 0.0f; }

Vector2D GameWorld::heroFacing() const noexcept { return m_facing; }

Actor& GameWorld::hero() noexcept { return *m_hero; }
const Actor& GameWorld::hero() const noexcept { return *m_hero; }

const std::vector<std::unique_ptr<Actor>>& GameWorld::actors() const noexcept { return m_actors; }
const Arena& GameWorld::arena() const noexcept { return m_arena; }
const CollisionManager& GameWorld::collisions() const noexcept { return m_collisions; }
