/**
 * @file main.cpp
 * @brief Arena: window, keyboard, fixed time step and the screen state machine.
 *
 * GameWorld holds the rules and GameRenderer draws; main only connects them
 * to SFML: it turns keys into a PlayerInput, steps the world at 1/60 s and
 * switches between the Title, Playing, Paused, GameOver and Victory screens.
 */

#include <filesystem>
#include <random>
#include <string>

#include <SFML/Graphics.hpp>

#include "GameRenderer.hpp"
#include "GameWorld.hpp"

namespace {

constexpr unsigned WINDOW_WIDTH  = 1280;
constexpr unsigned WINDOW_HEIGHT = 720;
constexpr float    STEP          = 1.0f / 60.0f;   ///< Fixed simulation step (s).
constexpr float    MAX_FRAME     = 0.25f;          ///< Longer frames are cut (no spiral).

/**
 * @brief Folder with the assets: next to the executable, then the current
 *        directory, then source/. The first one that has font.ttf wins.
 * @details If none has it, the executable's folder is returned and
 *          GameRenderer::load reports the first missing file.
 */
std::string findAssetDir(const char* argv0) {
    namespace fs = std::filesystem;
    fs::path exeDir = fs::path(argv0).parent_path();
    if (exeDir.empty()) {
        exeDir = ".";
    }
    for (const fs::path& dir : {exeDir, fs::path("."), fs::path("source")}) {
        std::error_code error;
        if (fs::exists(dir / "font.ttf", error)) {
            return dir.string();
        }
    }
    return exeDir.string();
}

/// View over the whole 1920 x 1088 world, letterboxed in the window so the
/// map keeps its proportions (spec: whole map on screen, no camera movement).
sf::View worldView() {
    const float worldW = Arena::WIDTH_TILES * TILE_SIZE;
    const float worldH = Arena::HEIGHT_TILES * TILE_SIZE;
    sf::View view(sf::FloatRect(0.0f, 0.0f, worldW, worldH));

    const float windowRatio = static_cast<float>(WINDOW_WIDTH) / WINDOW_HEIGHT;
    const float worldRatio  = worldW / worldH;
    if (windowRatio > worldRatio) {          // window wider: bars left and right
        const float width = worldRatio / windowRatio;
        view.setViewport(sf::FloatRect((1.0f - width) * 0.5f, 0.0f, width, 1.0f));
    } else {                                 // window taller: bars top and bottom
        const float height = windowRatio / worldRatio;
        view.setViewport(sf::FloatRect(0.0f, (1.0f - height) * 0.5f, 1.0f, height));
    }
    return view;
}

PlayerInput readInput() {
    using Key = sf::Keyboard;
    PlayerInput input;
    input.move.x = static_cast<float>(Key::isKeyPressed(Key::Right) - Key::isKeyPressed(Key::Left));
    input.move.y = static_cast<float>(Key::isKeyPressed(Key::Down) - Key::isKeyPressed(Key::Up));
    input.fire   = Key::isKeyPressed(Key::Space);
    return input;
}

} // namespace

int main(int /*argc*/, char* argv[]) {
    GameRenderer renderer;
    if (!renderer.load(findAssetDir(argv[0]))) {
        return 1;
    }

    sf::RenderWindow window(sf::VideoMode(WINDOW_WIDTH, WINDOW_HEIGHT), "Arena",
                            sf::Style::Titlebar | sf::Style::Close);
    window.setFramerateLimit(60);
    const sf::View view = worldView();

    std::random_device entropy;
    GameWorld world;
    world.startMatch(entropy());   // backdrop of the title screen; never updated there
    Screen screen = Screen::Title;

    sf::Clock clock;
    float accumulator = 0.0f;

    while (window.isOpen()) {
        sf::Event event;
        while (window.pollEvent(event)) {
            if (event.type == sf::Event::Closed) {
                window.close();
            } else if (event.type == sf::Event::LostFocus) {
                if (screen == Screen::Playing) {
                    screen = Screen::Paused;
                }
            } else if (event.type == sf::Event::KeyPressed) {
                switch (event.key.code) {
                    case sf::Keyboard::Escape:
                        window.close();
                        break;
                    case sf::Keyboard::Enter:
                        if (screen == Screen::Title || screen == Screen::GameOver
                            || screen == Screen::Victory) {
                            world.startMatch(entropy());
                            screen      = Screen::Playing;
                            accumulator = 0.0f;
                        }
                        break;
                    case sf::Keyboard::P:
                        if (screen == Screen::Playing) {
                            screen = Screen::Paused;
                        } else if (screen == Screen::Paused) {
                            screen = Screen::Playing;
                        }
                        break;
                    default:
                        break;
                }
            }
        }

        float frame = clock.restart().asSeconds();
        if (frame > MAX_FRAME) {
            frame = MAX_FRAME;
        }
        if (screen == Screen::Playing) {
            accumulator += frame;
            // isKeyPressed reads the global keyboard: ignore keys typed in other windows.
            const PlayerInput input = window.hasFocus() ? readInput() : PlayerInput{};
            while (accumulator >= STEP && world.status() == MatchStatus::Playing) {
                world.update(STEP, input);
                accumulator -= STEP;
            }
            if (world.status() == MatchStatus::Victory) {
                screen = Screen::Victory;
            } else if (world.status() == MatchStatus::Defeat) {
                screen = Screen::GameOver;
            }
        } else {
            accumulator = 0.0f;   // a paused or idle game does not pile up steps
        }

        window.clear(sf::Color::Black);
        window.setView(view);
        renderer.drawWorld(window, world);
        if (screen == Screen::Playing || screen == Screen::Paused) {
            renderer.drawHud(window, world);
        }
        renderer.drawScreen(window, screen, world.score());
        window.display();
    }
    return 0;
}
