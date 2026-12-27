#pragma once

#include <array>
#include <filesystem>
#include <string_view>
#include <vector>

#include "app/sdl.hpp"
#include "core/game.hpp"
#include "core/high_scores.hpp"

namespace pac {

inline constexpr int kTilePixels = 28;
inline constexpr int kScreenWidth = 19 * kTilePixels;
inline constexpr int kMazeHeight = 19 * kTilePixels;
inline constexpr int kScreenHeight = kMazeHeight + 100;

class Renderer {
public:
    Renderer(SDL_Renderer* sdl, const std::filesystem::path& images);

    void menu(const HighScores& scores);
    void help();
    void game(const Game& game, long best);
    void overlay(std::string_view title, std::string_view hint);

private:
    SdlPtr<SDL_Texture> load(const std::filesystem::path& file);
    void clear();
    void trace_walls(const Maze& maze);
    void maze(const Game& game);
    void hud(const Game& game, long best);
    void pacman(const Game& game);
    void ghost(const Game& game, const Ghost& ghost);
    void sprite(SDL_Texture* sheet, int column, int row, SDL_FPoint centre);
    void text(std::string_view s, float centre_x, float y, float scale, SDL_Color color);

    SDL_Renderer* sdl_;
    SdlPtr<SDL_Texture> menu_;
    SdlPtr<SDL_Texture> pacman_;
    std::array<SdlPtr<SDL_Texture>, 4> ghosts_;
    std::vector<SDL_Vertex> walls_;  // triangles, traced on first use
};

}  // namespace pac
