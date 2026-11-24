#ifndef GAME_GAMERENDERER_HPP
#define GAME_GAMERENDERER_HPP

#include <string>

#include <SFML/Graphics.hpp>

#include "GameWorld.hpp"

/**
 * @file GameRenderer.hpp
 * @brief Everything visible: tiles, wind, actors, the text HUD and the
 *        screen overlays.
 *
 * The renderer only reads the GameWorld. It owns the textures and the font,
 * copies each actor's body position into its sprite and draws it. The game
 * loop (main.cpp) decides which screen is shown.
 */

/// The screens of the game; main.cpp uses them as its state machine.
enum class Screen { Title, Playing, Paused, GameOver, Victory };

class GameRenderer {
public:
    /**
     * @brief Loads every texture and the font from @p assetDir.
     * @return false on the first file that fails to load, after printing its
     *         path to stderr.
     */
    [[nodiscard]] bool load(const std::string& assetDir);

    /**
     * @brief Draws floor and wall tiles, the wind zones and every active actor,
     *        in world coordinates (the caller sets the view).
     * @details Writes each actor's sprite (texture, origin, position,
     *          rotation): the sprite is the drawing part of the NPC. The hero
     *          blinks while invulnerable.
     */
    void drawWorld(sf::RenderTarget& target, const GameWorld& world);

    /// One sf::Text at the top of the screen: "♥ L   ★ P   ☠ N/5".
    void drawHud(sf::RenderTarget& target, const GameWorld& world);

    /// Overlay of @p screen (nothing for Playing); shows @p score at the end.
    void drawScreen(sf::RenderTarget& target, Screen screen, int score);

private:
    [[nodiscard]] const sf::Texture& textureOf(ActorKind kind) const;
    void drawActor(sf::RenderTarget& target, Actor& actor, const GameWorld& world);
    void drawCentred(sf::RenderTarget& target, const std::string& utf8,
                     unsigned size, float y, sf::Color color);

    sf::Texture m_floor, m_wall, m_wind;
    sf::Texture m_hero, m_chaser, m_shooter, m_heroShot, m_enemyShot, m_spike, m_potion;
    sf::Font    m_font;
    float       m_heroAngle{0.0f};   ///< Degrees; last direction the hero moved.
    sf::Clock   m_clock;             ///< Drives the invulnerability blink.
};

#endif // GAME_GAMERENDERER_HPP
