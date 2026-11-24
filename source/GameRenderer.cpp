#include "GameRenderer.hpp"

#include <cmath>
#include <iostream>

namespace {

constexpr float PI = 3.14159265f;

/// Below this speed (px/s) the hero keeps its last angle, so the wind drift
/// (about 42 px/s) or a wall stop does not turn the ship around.
constexpr float TURN_MIN_SPEED = 100.0f;

/// Blink period while invulnerable: visible half of it, hidden the other half.
constexpr float BLINK_PERIOD = 0.2f;

constexpr unsigned HUD_SIZE = 30;

float degrees(const Vector2D& v) {
    return std::atan2(v.y, v.x) * 180.0f / PI;
}

/// Kinds in drawing order: floor items first, the hero on top.
constexpr ActorKind DRAW_ORDER[] = {
    ActorKind::Spike, ActorKind::Potion, ActorKind::Chaser, ActorKind::Shooter,
    ActorKind::EnemyShot, ActorKind::HeroShot, ActorKind::Hero };

} // namespace

bool GameRenderer::load(const std::string& assetDir) {
    const struct { sf::Texture* texture; const char* file; } textures[] = {
        {&m_floor, "floor.png"},   {&m_wall, "wall.png"},       {&m_wind, "wind.png"},
        {&m_hero, "hero.png"},     {&m_chaser, "chaser.png"},   {&m_shooter, "shooter.png"},
        {&m_heroShot, "hero_shot.png"}, {&m_enemyShot, "enemy_shot.png"},
        {&m_spike, "spike.png"},   {&m_potion, "potion.png"} };

    for (const auto& entry : textures) {
        const std::string path = assetDir + "/" + entry.file;
        if (!entry.texture->loadFromFile(path)) {
            std::cerr << "Missing asset: " << path << '\n';
            return false;
        }
    }
    const std::string fontPath = assetDir + "/font.ttf";
    if (!m_font.loadFromFile(fontPath)) {
        std::cerr << "Missing asset: " << fontPath << '\n';
        return false;
    }
    return true;
}

const sf::Texture& GameRenderer::textureOf(ActorKind kind) const {
    switch (kind) {
        case ActorKind::Hero:      return m_hero;
        case ActorKind::Chaser:    return m_chaser;
        case ActorKind::Shooter:   return m_shooter;
        case ActorKind::HeroShot:  return m_heroShot;
        case ActorKind::EnemyShot: return m_enemyShot;
        case ActorKind::Spike:     return m_spike;
        case ActorKind::Potion:    return m_potion;
    }
    return m_hero;
}

void GameRenderer::drawWorld(sf::RenderTarget& target, const GameWorld& world) {
    const Arena&   arena = world.arena();
    const TileMap& map   = arena.map();

    sf::Sprite tile;
    for (int row = 0; row < map.height(); ++row) {
        for (int col = 0; col < map.width(); ++col) {
            tile.setTexture(map.isWall(col, row) ? m_wall : m_floor);
            tile.setPosition(col * TILE_SIZE, row * TILE_SIZE);
            target.draw(tile);
        }
    }

    // The wind sprite blows to +x; rotate it to the zone's direction.
    sf::Sprite wind(m_wind);
    wind.setOrigin(TILE_SIZE * 0.5f, TILE_SIZE * 0.5f);
    for (const WindZone& zone : arena.windZones()) {
        wind.setRotation(degrees(zone.acceleration));
        for (int row = zone.cells.top; row <= zone.cells.bottom; ++row) {
            for (int col = zone.cells.left; col <= zone.cells.right; ++col) {
                const Vector2D centre = map.toWorld(col, row);
                wind.setPosition(centre.x, centre.y);
                target.draw(wind);
            }
        }
    }

    for (ActorKind kind : DRAW_ORDER) {
        for (const auto& actor : world.actors()) {
            if (actor->active && actor->kind == kind) {
                drawActor(target, *actor, world);
            }
        }
    }
}

void GameRenderer::drawActor(sf::RenderTarget& target, Actor& actor, const GameWorld& world) {
    sf::Sprite& sprite = actor.sprite;
    sprite.setTexture(textureOf(actor.kind), true);
    sprite.setOrigin(TILE_SIZE * 0.5f, TILE_SIZE * 0.5f);
    sprite.setPosition(actor.body.position.x, actor.body.position.y);
    sprite.setScale(1.0f, 1.0f);

    if (actor.kind == ActorKind::Hero) {
        // GameWorld does not expose the facing; the velocity gives it.
        if (actor.body.velocity.length() > TURN_MIN_SPEED) {
            m_heroAngle = degrees(actor.body.velocity);
        }
        sprite.setRotation(m_heroAngle);
        if (world.heroInvulnerable()
            && std::fmod(m_clock.getElapsedTime().asSeconds(), BLINK_PERIOD) > BLINK_PERIOD * 0.5f) {
            return;
        }
    } else if (actor.kind == ActorKind::Shooter) {
        // The gun points right; mirror it when the hero is on the left.
        if (world.hero().body.position.x < actor.body.position.x) {
            sprite.setScale(-1.0f, 1.0f);
        }
    }
    target.draw(sprite);
}

void GameRenderer::drawHud(sf::RenderTarget& target, const GameWorld& world) {
    const sf::View worldView = target.getView();
    target.setView(target.getDefaultView());

    const std::string line = "\xE2\x99\xA5 " + std::to_string(world.lives())      // ♥
                           + "   \xE2\x98\x85 " + std::to_string(world.score())   // ★
                           + "   \xE2\x98\xA0 " + std::to_string(world.wave()) + "/5";  // ☠
    sf::Text hud(sf::String::fromUtf8(line.begin(), line.end()), m_font, HUD_SIZE);
    hud.setFillColor(sf::Color::White);
    hud.setOutlineColor(sf::Color::Black);
    hud.setOutlineThickness(2.0f);
    hud.setPosition(16.0f, 4.0f);
    target.draw(hud);

    target.setView(worldView);
}

void GameRenderer::drawCentred(sf::RenderTarget& target, const std::string& utf8,
                               unsigned size, float y, sf::Color color) {
    sf::Text text(sf::String::fromUtf8(utf8.begin(), utf8.end()), m_font, size);
    const sf::FloatRect bounds = text.getLocalBounds();
    text.setOrigin(bounds.left + bounds.width * 0.5f, 0.0f);
    text.setPosition(target.getSize().x * 0.5f, y);
    text.setFillColor(color);
    text.setOutlineColor(sf::Color::Black);
    text.setOutlineThickness(2.0f);
    target.draw(text);
}

void GameRenderer::drawScreen(sf::RenderTarget& target, Screen screen, int score) {
    if (screen == Screen::Playing) {
        return;
    }
    const sf::View worldView = target.getView();
    target.setView(target.getDefaultView());

    const sf::Vector2f size(target.getSize());
    sf::RectangleShape shade(size);
    shade.setFillColor(sf::Color(0, 0, 0, screen == Screen::Paused ? 120 : 170));
    target.draw(shade);

    const float mid = size.y * 0.5f;
    const sf::Color gold(255, 220, 80);
    switch (screen) {
        case Screen::Title:
            drawCentred(target, "ARENA", 96, mid - 170, gold);
            drawCentred(target, "Sobreviva a 5 ondas de inimigos", 30, mid - 30, sf::Color::White);
            drawCentred(target, "Setas: mover   Espa\xC3\xA7o: atirar   P: pausa   Esc: sair",
                        24, mid + 20, sf::Color(200, 200, 210));
            drawCentred(target, "Enter para jogar", 40, mid + 110, gold);
            break;
        case Screen::Paused:
            drawCentred(target, "Pausado", 72, mid - 60, sf::Color::White);
            drawCentred(target, "P para continuar", 28, mid + 40, sf::Color(200, 200, 210));
            break;
        case Screen::GameOver:
        case Screen::Victory:
            drawCentred(target, screen == Screen::Victory ? "Vit\xC3\xB3ria!" : "Fim de jogo", 80,
                        mid - 150, screen == Screen::Victory ? gold : sf::Color(255, 90, 90));
            drawCentred(target, "\xE2\x98\x85 " + std::to_string(score) + " pontos", 44, mid - 20,
                        sf::Color::White);
            drawCentred(target, "Enter para jogar de novo", 32, mid + 90, gold);
            break;
        case Screen::Playing:
            break;
    }
    target.setView(worldView);
}
