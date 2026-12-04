#ifndef GAME_GAMEWORLD_HPP
#define GAME_GAMEWORLD_HPP

#include <cstddef>
#include <memory>
#include <vector>

#include "Global.hpp"
#include "Vector2D.hpp"
#include "NPC.hpp"
#include "Arena.hpp"
#include "BehaviorTree.hpp"
#include "CollisionManager.hpp"

/**
 * @file GameWorld.hpp
 * @brief Every rule of one match: movement, shots, enemies, damage, waves,
 *        items and score.
 *
 * GameWorld never opens a window, reads the keyboard or draws. The game loop
 * turns the keys into a PlayerInput, calls update() once per fixed step and
 * asks the renderer to draw what the queries return. This keeps every rule
 * testable without a display.
 */

/// What an actor is; the collision rules depend only on the two kinds.
enum class ActorKind { Hero, Chaser, Shooter, HeroShot, EnemyShot, Spike, Potion };

/**
 * @brief Anything that lives in the match. An NPC (body + box + sprite) with
 *        a kind. The world moves the body; the renderer draws the sprite.
 */
struct Actor : NPC {
    ActorKind kind{ActorKind::Hero};
    float     cooldown{0.0f};   ///< Hero: time to the next shot. Shooter: same.
};

/// The player's intent for one step. `move` components are in {-1, 0, 1}.
struct PlayerInput {
    Vector2D move;
    bool     fire{false};
};

enum class MatchStatus { Playing, Victory, Defeat };

class GameWorld {
public:
    /// New match: new arena from @p seed, hero at its start cell, 3 lives,
    /// 0 points, one spike actor per arena spike, wave 1 already spawned.
    void startMatch(unsigned seed);

    /**
     * @brief Starts a match on a ready arena with only the hero in it: no
     *        spikes and no waves (wave() is 0).
     * @details Used to build exact scenes (tests, demos) with spawn().
     */
    void startScene(const Arena& arena, const Vector2D& heroPosition);

    /**
     * @brief Advances the match by one fixed step.
     * @details Does nothing unless status() is Playing.
     * @pre startMatch() or startScene() was called.
     */
    void update(float dt, const PlayerInput& input);

    /**
     * @brief Creates an actor of @p kind at @p position and registers it in
     *        the CollisionManager.
     * @details The hero gets PLAYER_ID; every other actor a new id counted
     *          from INITIAL_ENTITY_ID. The reference stays valid until the
     *          actor is removed.
     */
    Actor& spawn(ActorKind kind, const Vector2D& position);

    // --- Queries (HUD, renderer, tests) -------------------------------------
    [[nodiscard]] int         lives() const noexcept;
    [[nodiscard]] int         score() const noexcept;
    [[nodiscard]] int         wave() const noexcept;
    [[nodiscard]] MatchStatus status() const noexcept;

    /// True during the 1.0 s after the hero takes damage.
    [[nodiscard]] bool        heroInvulnerable() const noexcept;

    /// Unit vector of the last direction the player moved: where the ship
    /// points and where its shots go. (1, 0) before any movement.
    [[nodiscard]] Vector2D    heroFacing() const noexcept;

    /// @pre startMatch() or startScene() was called.
    [[nodiscard]] Actor&       hero() noexcept;
    [[nodiscard]] const Actor& hero() const noexcept;

    [[nodiscard]] const std::vector<std::unique_ptr<Actor>>& actors() const noexcept;
    [[nodiscard]] const Arena&            arena() const noexcept;
    [[nodiscard]] const CollisionManager& collisions() const noexcept;

private:
    void begin(const Vector2D& heroPosition);
    void updateTimers(float dt);
    void steerHero(const PlayerInput& input);
    void fireHeroShot();
    void steerEnemies();
    void moveActors(float dt);
    void handleCollisions();
    bool resolve(Actor& a, Actor& b);   ///< One ordered pair; false if no rule.
    void damageHero();
    void sweep();
    void spawnWave();
    void updateWave(float dt);
    [[nodiscard]] Actor* find(EntityId id) const;

    Arena                               m_arena;
    CollisionManager                    m_collisions;
    std::vector<std::unique_ptr<Actor>> m_actors;   ///< Owns every actor.
    Actor*                              m_hero{nullptr};
    EntityId                            m_nextId{INITIAL_ENTITY_ID};
    Vector2D                            m_facing{1.0f, 0.0f};   ///< Last movement direction.

    /// Chaser: chase the hero along the path step while the hero is alive.
    BehaviorTree m_chaserTree{
        Selector(Sequence(Condition("HeroAlive"), Action("Chase")),
                 Action("Stop")) };

    /// Shooter: shoot when in range and ready; back away when too close;
    /// hold in range; otherwise approach.
    BehaviorTree m_shooterTree{
        Selector(Sequence(Condition("HeroInRange"), Condition("CanShoot"), Action("Shoot")),
                 Sequence(Condition("HeroTooClose"), Action("Retreat")),
                 Sequence(Condition("HeroInRange"), Action("Hold")),
                 Action("Approach")) };

    int         m_lives{0};
    int         m_score{0};
    int         m_wave{0};
    float       m_invulnerable{0.0f};   ///< Seconds of invulnerability left.
    float       m_nextWaveIn{0.0f};     ///< Seconds to the next wave; 0 = not waiting.
    MatchStatus m_status{MatchStatus::Playing};
};

#endif // GAME_GAMEWORLD_HPP
