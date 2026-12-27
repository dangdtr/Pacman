#pragma once

#include <filesystem>
#include <optional>

#include "app/audio.hpp"
#include "app/renderer.hpp"
#include "app/sdl.hpp"
#include "core/game.hpp"
#include "core/high_scores.hpp"

namespace pac {

class App {
public:
    App(const std::filesystem::path& assets, const std::filesystem::path& score_file);
    void run();  // returns once the player quits

private:
    enum class Screen : std::uint8_t { Menu, Help, Playing, Paused, GameOver };

    void handle(const SDL_Event& event);
    void press(SDL_Keycode key);
    void advance(Uint64 elapsed_ns);
    void draw();
    void start_game();
    void leave_game(Screen next);  // keeps the score, however the game ended

    SdlSession sdl_{SDL_INIT_VIDEO};
    SdlPtr<SDL_Window> window_;
    SdlPtr<SDL_Renderer> sdl_renderer_;
    std::optional<Renderer> renderer_;
    Audio audio_;
    HighScores scores_;

    Screen screen_ = Screen::Menu;
    std::size_t first_maze_ = 0;  // picked in the menu
    std::optional<Game> game_;
    Uint64 unspent_ns_ = 0;
    bool quit_ = false;
};

}  // namespace pac
