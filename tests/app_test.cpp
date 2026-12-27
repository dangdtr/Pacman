// Drives the real application without a display. Usage: app_test <assets> quit|score
#include <SDL3/SDL.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <initializer_list>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>

#include "app/app.hpp"
#include "check.hpp"

namespace {

using Script = std::initializer_list<std::pair<int, SDL_Keycode>>;  // milliseconds to wait, then key
constexpr SDL_Keycode kCloseWindow = 0;

// 2021: quitting from the menu or the pause screen left the process running forever.
// CTest's timeout turns that into a failure.
void play(const std::filesystem::path& assets, const std::filesystem::path& scores, Script script) {
    pac::App app(assets, scores);
    std::thread player([script] {
        for (const auto& [wait, key] : script) {
            std::this_thread::sleep_for(std::chrono::milliseconds(wait));
            SDL_Event e{};
            e.type = key == kCloseWindow ? SDL_EVENT_QUIT : SDL_EVENT_KEY_DOWN;
            if (key != kCloseWindow) e.key.key = key;
            SDL_PushEvent(&e);
        }
    });
    app.run();
    player.join();
}

void every_way_out_works(const std::filesystem::path& assets, const std::filesystem::path& scores) {
    play(assets, scores, {{50, SDLK_Q}});
    play(assets, scores, {{50, kCloseWindow}});
    play(assets, scores, {{50, SDLK_H}, {50, SDLK_M}, {50, SDLK_Q}});
    play(assets, scores, {{50, SDLK_LEFT}, {50, SDLK_SPACE}, {100, SDLK_ESCAPE}, {50, SDLK_Q}});
    play(assets, scores, {{50, SDLK_SPACE}, {100, SDLK_ESCAPE}, {50, SDLK_SPACE}, {50, kCloseWindow}});
}

// A score earned in the real app has to reach the file, even when the player just quits.
void quitting_keeps_the_score(const std::filesystem::path& assets, const std::filesystem::path& scores) {
    std::ofstream{scores} << "3 2 1\n";
    play(assets, scores, {{50, SDLK_SPACE}, {2600, SDLK_ESCAPE}, {50, SDLK_Q}});
    CHECK(pac::HighScores{scores}.best() >= 10);
}

void missing_assets_are_reported(const std::filesystem::path& scores) {
    bool threw = false;
    try {
        pac::App app("no-such-directory", scores);
    } catch (const std::runtime_error&) {
        threw = true;
    }
    CHECK(threw);
}

}  // namespace

int main(int argc, char* argv[]) {
    if (argc < 3) return 2;
    SDL_SetHint(SDL_HINT_VIDEO_DRIVER, "dummy");
    SDL_SetHint(SDL_HINT_AUDIO_DRIVER, "dummy");
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
    const std::filesystem::path assets = argv[1];
    const std::string suite = argv[2];
    const auto scores = std::filesystem::temp_directory_path() / ("pacman_app_test_" + suite + ".txt");
    std::filesystem::remove(scores);
    if (suite == "score") {
        quitting_keeps_the_score(assets, scores);
    } else {
        every_way_out_works(assets, scores);
        missing_assets_are_reported(scores);
    }
    std::filesystem::remove(scores);
    return report(argv[2]);
}
