#include <SDL3/SDL_main.h>

#include <exception>

#include "app/app.hpp"

int main(int, char*[]) {
    try {
        const char* base = SDL_GetBasePath();
        char* pref = SDL_GetPrefPath("dangdtr", "Pacman");
        const std::filesystem::path data = pref ? pref : "";
        SDL_free(pref);
        pac::App app(std::filesystem::path(base ? base : "") / "assets", data / "high_scores.txt");
        app.run();
        return 0;
    } catch (const std::exception& e) {
        SDL_Log("%s", e.what());
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Pac-Man", e.what(), nullptr);
        return 1;
    }
}
