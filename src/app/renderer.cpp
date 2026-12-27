#include "app/renderer.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <string>
#include <utility>

namespace pac {

namespace {

constexpr SDL_Color kYellow{255, 255, 0, 255};
constexpr SDL_Color kWhite{255, 255, 255, 255};
constexpr SDL_Color kOrange{255, 128, 32, 255};
constexpr SDL_Color kWall{224, 96, 0, 255};
constexpr SDL_Color kDoor{0, 168, 255, 255};
constexpr SDL_Color kDot{255, 200, 170, 255};
constexpr SDL_Color kCyan{0, 255, 255, 255};

constexpr float kTile = kTilePixels;
constexpr int kFrame = 25;  // sprite sheets are 4x4 frames of 25 px
constexpr float kSpriteSize = 26;

void set_color(SDL_Renderer* r, SDL_Color c) { SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a); }

SDL_FColor to_float(SDL_Color c) {
    return {static_cast<float>(c.r) / 255, static_cast<float>(c.g) / 255, static_cast<float>(c.b) / 255, 1};
}

SDL_FPoint centre_of(Cell c) {
    return {(static_cast<float>(c.x) + 0.5F) * kTile, (static_cast<float>(c.y) + 0.5F) * kTile};
}

SDL_FPoint centre_of(const Actor& a) {
    const Point p = position(a);
    constexpr float scale = kTile / kCellUnits;
    return {static_cast<float>(p.x) * scale + kTile / 2, static_cast<float>(p.y) * scale + kTile / 2};
}

}  // namespace

Renderer::Renderer(SDL_Renderer* sdl, const std::filesystem::path& images)
    : sdl_(sdl),
      menu_(load(images / "menu_game.png")),
      pacman_(load(images / "pacman.png")),
      ghosts_{load(images / "blinky.png"), load(images / "pinky.png"), load(images / "inky.png"),
              load(images / "clyde.png")} {}

SdlPtr<SDL_Texture> Renderer::load(const std::filesystem::path& file) {
    const std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)> surface(
        SDL_LoadPNG(file.string().c_str()), SDL_DestroySurface);
    if (!surface) throw_sdl("cannot load " + file.string());
    SdlPtr<SDL_Texture> texture(SDL_CreateTextureFromSurface(sdl_, surface.get()));
    if (!texture) throw_sdl("cannot create a texture for " + file.string());
    SDL_SetTextureScaleMode(texture.get(), SDL_SCALEMODE_PIXELART);
    return texture;
}

void Renderer::begin(int width, int height) {
    width_ = static_cast<float>(width);
    height_ = static_cast<float>(height);
    SDL_SetRenderLogicalPresentation(sdl_, width, height, SDL_LOGICAL_PRESENTATION_LETTERBOX);
    set_color(sdl_, {0, 0, 0, 255});
    SDL_RenderClear(sdl_);
}

void Renderer::text(std::string_view s, float centre_x, float y, float scale, SDL_Color color) {
    const std::string line(s);
    const float width = static_cast<float>(line.size()) * SDL_DEBUG_TEXT_FONT_CHARACTER_SIZE * scale;
    set_color(sdl_, color);
    SDL_SetRenderScale(sdl_, scale, scale);
    SDL_RenderDebugText(sdl_, (centre_x - width / 2) / scale, y / scale, line.c_str());
    SDL_SetRenderScale(sdl_, 1, 1);
}

void Renderer::menu(const HighScores& scores, std::size_t maze) {
    begin(kMenuWidth, kMenuHeight);
    SDL_RenderTexture(sdl_, menu_.get(), nullptr, nullptr);
    const Maze& m = Maze::all()[maze];
    text("< MAP " + std::to_string(maze + 1) + "/" + std::to_string(Maze::all().size()) + "  " +
             std::to_string(m.width()) + "X" + std::to_string(m.height()) + " >",
         width_ / 2, 535, 2, kYellow);
    text("BEST", width_ / 2, 572, 2, kCyan);
    std::string line;
    for (const long s : scores.all()) line += (line.empty() ? "" : "   ") + std::to_string(s);
    text(line, width_ / 2, 598, 2, kWhite);
}

void Renderer::help() {
    begin(kMenuWidth, kMenuHeight);
    text("HOW TO PLAY", width_ / 2, 70, 4, kYellow);
    const std::array lines{"ARROWS OR WASD   MOVE", "ESC             PAUSE", "",
                           "EAT EVERY DOT TO CLEAR", "THE LEVEL. BIG DOTS LET", "YOU EAT THE GHOSTS."};
    float y = 160;
    for (const char* line : lines) {
        text(line, width_ / 2, y, 2, kWhite);
        y += 32;
    }
    const std::array<std::pair<int, const char*>, 4> cast{{{0, "BLINKY  CHASES YOU  "},
                                                         {1, "PINKY   CUTS YOU OFF"},
                                                         {2, "INKY    FLANKS YOU  "},
                                                         {3, "CLYDE   GETS SCARED "}}};
    y = 385;
    for (const auto& [ghost, line] : cast) {
        sprite(ghosts_[static_cast<std::size_t>(ghost)].get(), 0, 1, {90, y + 8});
        text(line, width_ / 2 + 20, y, 2, kWhite);
        y += 38;
    }
    text("M: MENU   SPACE: PLAY", width_ / 2, 580, 2, kOrange);
}

void Renderer::game(const Game& game, long best) {
    const int board_width = game.maze().width() * kTilePixels;
    const int board_height = game.maze().height() * kTilePixels;
    begin(board_width, board_height + kHudHeight);
    const SDL_Rect board{0, 0, board_width, board_height};
    SDL_SetRenderClipRect(sdl_, &board);
    maze(game);
    if (game.phase() != Phase::GameOver) pacman(game);
    if (game.phase() != Phase::Dying && game.phase() != Phase::LevelClear)
        for (const Ghost& g : game.ghosts()) ghost(game, g);
    if (game.phase() == Phase::GhostEaten) {
        const SDL_FPoint at = centre_of(game.pacman());
        text(std::to_string(game.last_ghost_score()), at.x, at.y - 24, 1.5F, kCyan);
    }
    SDL_SetRenderClipRect(sdl_, nullptr);
    if (const auto house = game.maze().ghost_start(GhostName::Pinky); house && game.phase() == Phase::Ready) {
        const float y = centre_of(Cell{house->x, house->y + 2}).y;
        const SDL_FRect behind{width_ / 2 - 52, y - 9, 104, 18};  // hides the dots under the text
        set_color(sdl_, {0, 0, 0, 255});
        SDL_RenderFillRect(sdl_, &behind);
        text("READY!", width_ / 2, y - 8, 2, kYellow);
    }
    hud(game, best);
}

void Renderer::overlay(std::string_view title, std::string_view hint) {
    SDL_SetRenderDrawBlendMode(sdl_, SDL_BLENDMODE_BLEND);
    set_color(sdl_, {0, 0, 0, 190});
    SDL_RenderFillRect(sdl_, nullptr);
    SDL_SetRenderDrawBlendMode(sdl_, SDL_BLENDMODE_NONE);
    text(title, width_ / 2, height_ * 0.36F, 5, kYellow);
    text(hint, width_ / 2, height_ * 0.36F + 70, 1.5F, kWhite);
}

// Outlines the wall tiles, so the picture always matches the maze being played.
// Each quarter of a tile only needs to know its three neighbours on that side.
void Renderer::trace_walls(const Maze& m) {
    constexpr float half = kTile / 2;
    constexpr float inset = 7;  // from the tile centre to the outline
    walls_.clear();
    traced_ = m;
    const auto wall = [&](int x, int y) { return m.tile({x, y}) == Tile::Wall; };
    const auto line = [this](SDL_FPoint a, SDL_FPoint b) {  // two triangles, 2 px thick
        const float length = std::hypot(b.x - a.x, b.y - a.y);
        const float nx = (a.y - b.y) / length;
        const float ny = (b.x - a.x) / length;
        const SDL_FPoint corners[]{{a.x + nx, a.y + ny}, {a.x - nx, a.y - ny}, {b.x + nx, b.y + ny},
                                   {b.x + nx, b.y + ny}, {a.x - nx, a.y - ny}, {b.x - nx, b.y - ny}};
        for (const SDL_FPoint p : corners) walls_.push_back({p, {}, {}});
    };
    const auto arc = [&line](SDL_FPoint c, float radius, float sx, float sy) {
        constexpr int pieces = 6;
        SDL_FPoint from{c.x + sx * radius, c.y};
        for (int i = 1; i <= pieces; ++i) {
            const float a = static_cast<float>(i) / pieces * std::numbers::pi_v<float> / 2;
            const SDL_FPoint to{c.x + sx * radius * std::cos(a), c.y + sy * radius * std::sin(a)};
            line(from, to);
            from = to;
        }
    };
    for (int y = 0; y < m.height(); ++y)
        for (int x = 0; x < m.width(); ++x) {
            if (!wall(x, y)) continue;
            const SDL_FPoint c = centre_of(Cell{x, y});
            for (const int sx : {-1, 1})
                for (const int sy : {-1, 1}) {
                    const float fx = static_cast<float>(sx);
                    const float fy = static_cast<float>(sy);
                    const bool beside = wall(x + sx, y);
                    const bool above = wall(x, y + sy);
                    if (!beside && !above) {
                        arc(c, inset, fx, fy);
                    } else if (beside && !above) {
                        line({c.x, c.y + fy * inset}, {c.x + fx * half, c.y + fy * inset});
                    } else if (!beside) {
                        line({c.x + fx * inset, c.y}, {c.x + fx * inset, c.y + fy * half});
                    } else if (!wall(x + sx, y + sy)) {
                        arc({c.x + fx * half, c.y + fy * half}, half - inset, -fx, -fy);
                    }
                }
        }
}

void Renderer::disc(SDL_FPoint c, float radius, SDL_Color color) {
    constexpr int slices = 24;
    const SDL_FColor tint = to_float(color);
    std::array<SDL_Vertex, slices * 3> fan;
    const auto rim = [&](int i) {
        const float a = static_cast<float>(i) / slices * 2 * std::numbers::pi_v<float>;
        return SDL_Vertex{{c.x + radius * std::cos(a), c.y + radius * std::sin(a)}, tint, {}};
    };
    for (int i = 0; i < slices; ++i) {
        const auto at = static_cast<std::size_t>(i) * 3;
        fan[at] = {c, tint, {}};
        fan[at + 1] = rim(i);
        fan[at + 2] = rim(i + 1);
    }
    SDL_RenderGeometry(sdl_, nullptr, fan.data(), static_cast<int>(fan.size()), nullptr, 0);
}

void Renderer::maze(const Game& game) {
    const Maze& m = game.maze();
    if (traced_ != m) trace_walls(m);

    const bool flash = game.phase() == Phase::LevelClear && game.phase_ticks() / 30 % 2 == 1;
    const SDL_FColor tint = to_float(flash ? kWhite : kWall);
    for (SDL_Vertex& v : walls_) v.color = tint;
    SDL_RenderGeometry(sdl_, nullptr, walls_.data(), static_cast<int>(walls_.size()), nullptr, 0);

    const bool pellets_lit = game.phase() != Phase::Playing || game.phase_ticks() / 24 % 2 == 0;
    for (int y = 0; y < m.height(); ++y)
        for (int x = 0; x < m.width(); ++x) {
            const SDL_FPoint c = centre_of(Cell{x, y});
            if (m.tile({x, y}) == Tile::Door) {
                const SDL_FRect door{c.x - kTile / 2, c.y - 2, kTile, 4};
                set_color(sdl_, kDoor);
                SDL_RenderFillRect(sdl_, &door);
            }
            const Item item = game.item({x, y});
            if (item == Item::Dot) {
                const SDL_FRect dot{c.x - 2, c.y - 2, 4, 4};
                set_color(sdl_, kDot);
                SDL_RenderFillRect(sdl_, &dot);
            } else if (item == Item::Pellet && pellets_lit) {
                disc(c, 8, kDot);
            }
        }
}

void Renderer::sprite(SDL_Texture* sheet, int column, int row, SDL_FPoint c) {
    const SDL_FRect from{static_cast<float>(column * kFrame), static_cast<float>(row * kFrame), kFrame, kFrame};
    // Drawn on both edges of the board, so nobody pops in and out of the tunnel.
    for (const float shift : {-width_, 0.0F, width_}) {
        const float x = c.x - kSpriteSize / 2 + shift;
        if (x <= -kSpriteSize || x >= width_) continue;
        const SDL_FRect to{x, c.y - kSpriteSize / 2, kSpriteSize, kSpriteSize};
        SDL_RenderTexture(sdl_, sheet, &from, &to);
    }
}

void Renderer::pacman(const Game& game) {
    const SDL_FPoint at = centre_of(game.pacman());
    if (game.phase() == Phase::Dying) {
        const int frame = game.phase_ticks() * 8 / (kTicksPerSecond * 14 / 10);
        if (frame < 8) sprite(pacman_.get(), frame % 4, 2 + frame / 4, at);
        return;
    }
    const int chew = game.pacman_moving() ? game.phase_ticks() / 6 % 4 : 1;
    if (chew == 3 || game.phase() == Phase::Ready) {
        sprite(pacman_.get(), 0, 2, at);  // mouth closed
        return;
    }
    const int open = chew % 2;
    switch (game.pacman().dir) {
        case Dir::Left: sprite(pacman_.get(), open, 0, at); break;
        case Dir::Down: sprite(pacman_.get(), 2 + open, 0, at); break;
        case Dir::Right: sprite(pacman_.get(), open, 1, at); break;
        case Dir::Up: sprite(pacman_.get(), 2 + open, 1, at); break;
    }
}

void Renderer::ghost(const Game& game, const Ghost& g) {
    SDL_FPoint at = centre_of(g.actor);
    const int ticks = game.phase_ticks();
    const int step = ticks / 12 % 2;
    if (g.state == GhostState::Waiting)
        at.y += 3 * std::sin(static_cast<float>(g.release_ticks) / 12);

    SDL_Texture* sheet = ghosts_[static_cast<std::size_t>(g.name)].get();
    if (g.state == GhostState::Eaten) {  // only the eyes make it home
        constexpr std::array eyes{0, 3, 1, 2};
        sprite(sheet, eyes[static_cast<std::size_t>(g.actor.dir)], 3, at);
    } else if (g.frightened) {
        const int left = game.fright_ticks_left();
        const bool white = left < 2 * kTicksPerSecond && left / 24 % 2 == 0;
        sprite(sheet, (white ? 2 : 0) + step, 2, at);
    } else {
        switch (g.actor.dir) {
            case Dir::Up: sprite(sheet, step, 0, at); break;
            case Dir::Down: sprite(sheet, 2 + step, 0, at); break;
            case Dir::Right: sprite(sheet, step, 1, at); break;
            case Dir::Left: sprite(sheet, 2 + step, 1, at); break;
        }
    }
}

void Renderer::hud(const Game& game, long best) {
    const float label = height_ - kHudHeight + 18;
    const float value = height_ - kHudHeight + 42;
    text("SCORE", 90, label, 2, kOrange);
    text(std::to_string(game.score()), 90, value, 2, kWhite);
    text("BEST", width_ / 2, label, 2, kOrange);
    text(std::to_string(std::max(best, game.score())), width_ / 2, value, 2, kWhite);
    text("LEVEL", width_ - 90, label, 2, kOrange);
    text(std::to_string(game.level()), width_ - 90, value, 2, kWhite);
    for (int i = 0; i < game.lives(); ++i)
        sprite(pacman_.get(), 1, 1, {width_ / 2 + static_cast<float>(i * 34 - (game.lives() - 1) * 17), height_ - kHudHeight + 78});
}

}  // namespace pac
