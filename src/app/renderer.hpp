#pragma once

#include <array>
#include <filesystem>
#include <optional>
#include <string_view>
#include <vector>

#include "app/sdl.hpp"
#include "core/game.hpp"
#include "core/high_scores.hpp"

namespace pac {

inline constexpr int kTilePixels = 28;
inline constexpr int kHudHeight = 100;
// Size of the menu. In a game the canvas is as big as the maze and scaled to the window.
inline constexpr int kMenuWidth = 532;
inline constexpr int kMenuHeight = 632;

class Renderer {
public:
    Renderer(SDL_Renderer* sdl, const std::filesystem::path& images);

    void menu(const HighScores& scores, std::size_t maze);
    void help();
    void game(const Game& game, long best);
    void overlay(std::string_view title, std::string_view hint);

private:
    SdlPtr<SDL_Texture> load(const std::filesystem::path& file);
    void begin(int width, int height);
    void trace_walls(const Maze& maze);
    void maze(const Game& game);
    void disc(SDL_FPoint centre, float radius, SDL_Color color);
    void hud(const Game& game, long best);
    void pacman(const Game& game);
    void ghost(const Game& game, const Ghost& ghost);
    void sprite(SDL_Texture* sheet, int column, int row, SDL_FPoint centre);
    void text(std::string_view s, float centre_x, float y, float scale, SDL_Color color);

    SDL_Renderer* sdl_;
    float width_ = 0;  // of the canvas being drawn
    float height_ = 0;
    SdlPtr<SDL_Texture> menu_;
    SdlPtr<SDL_Texture> pacman_;
    std::array<SdlPtr<SDL_Texture>, 4> ghosts_;
    std::vector<SDL_Vertex> walls_;  // triangles
    std::optional<Maze> traced_;     // the maze that walls_ belongs to
};

}  // namespace pac
