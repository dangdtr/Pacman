#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string_view>
#include <vector>

namespace pac {

struct Cell {
    int x = 0;
    int y = 0;
    friend bool operator==(const Cell&, const Cell&) = default;
};

// The order doubles as the arcade tie-break when two directions are equally good.
enum class Dir : std::uint8_t { Up, Left, Down, Right };
inline constexpr std::array kDirs{Dir::Up, Dir::Left, Dir::Down, Dir::Right};

constexpr Dir opposite(Dir d) { return static_cast<Dir>((static_cast<int>(d) + 2) % 4); }

constexpr Cell delta(Dir d) {
    switch (d) {
        case Dir::Up: return {0, -1};
        case Dir::Left: return {-1, 0};
        case Dir::Down: return {0, 1};
        case Dir::Right: return {1, 0};
    }
    return {};
}

enum class Tile : std::uint8_t { Wall, Door, House, Floor };
enum class Item : std::uint8_t { None, Dot, Pellet };
enum class GhostName : std::uint8_t { Blinky, Pinky, Inky, Clyde };

// Immutable level layout, parsed from ASCII:
//   #  wall     -  ghost house door    .  dot    o  power pellet
//   P  Pac-Man  1  Blinky (outside)    2 3 4  Pinky, Inky, Clyde (inside the house)
// Rows wrap horizontally, so an opening on both edges is a tunnel.
class Maze {
public:
    explicit Maze(std::string_view ascii);  // throws std::invalid_argument

    // The built-in levels, smallest first. The first one is the 2021 maze.
    static const std::vector<Maze>& all();
    static const Maze& classic() { return all().front(); }

    friend bool operator==(const Maze&, const Maze&) = default;

    int width() const { return width_; }
    int height() const { return height_; }

    Cell wrap(Cell c) const;
    Cell step(Cell c, Dir d) const;
    int index(Cell c) const;  // c must be inside the maze vertically
    Tile tile(Cell c) const;  // anything above or below the maze is a wall
    bool is_tunnel(Cell c) const;

    const std::vector<Item>& items() const { return items_; }
    Cell pacman_start() const { return pacman_start_; }
    std::optional<Cell> ghost_start(GhostName g) const { return ghost_starts_[static_cast<std::size_t>(g)]; }

    // Steps from every cell to `target` through anything but walls; -1 if unreachable.
    std::vector<int> distances_to(Cell target) const;

private:
    int width_ = 0;
    int height_ = 0;
    std::vector<Tile> tiles_;
    std::vector<Item> items_;
    Cell pacman_start_;
    std::array<std::optional<Cell>, 4> ghost_starts_;
};

}  // namespace pac
