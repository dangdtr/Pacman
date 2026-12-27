#include "core/maze.hpp"

#include <algorithm>
#include <queue>
#include <stdexcept>
#include <string>

namespace pac {

namespace {

// Same layout as the 2021 version, where it lived in three places at once.
constexpr std::string_view kClassic =
    "###################\n"
    "#........#........#\n"
    "#.##.###.#.###.##.#\n"
    "#.................#\n"
    "#o##.#.#####.#.##o#\n"
    "#....#...#...#....#\n"
    "####.###.#.###.####\n"
    "####.#...1...#.####\n"
    "####.#.##-##.#.####\n"
    ".......#324#.......\n"
    "####.#.#####.#.####\n"
    "####.#.......#.####\n"
    "####.###.#.###.####\n"
    "#....#...#...#....#\n"
    "#o##.#.#####.#.##o#\n"
    "#........P........#\n"
    "#.##.###.#.###.##.#\n"
    "#........#........#\n"
    "###################\n";

constexpr std::string_view kMedium =
    "#######################\n"
    "#..........#..........#\n"
    "#.####.###.#.###.####.#\n"
    "#o####.###.#.###.####o#\n"
    "#....#...#.#.#...#....#\n"
    "####.###.#.#.#.###.####\n"
    "#......#...#...#......#\n"
    "#.####.###.#.###.####.#\n"
    "#....#.#...1...#.#....#\n"
    "####.#.#.##-##.#.#.####\n"
    ".......#.#324#.#.......\n"
    "########.#####.########\n"
    "#......#.......#......#\n"
    "#.####.###.#.###.####.#\n"
    "#.##.......#.......##.#\n"
    "#.##.###.#####.###.##.#\n"
    "#....#...#.P.#...#....#\n"
    "####.#.###.#.###.#.####\n"
    "#....#.....#.....#....#\n"
    "#o####.#.#####.#.####o#\n"
    "#.####.#.#####.#.####.#\n"
    "#......#.......#......#\n"
    "#######################\n";

constexpr std::string_view kLarge =
    "###########################\n"
    "#............#............#\n"
    "#.##.#######.#.#######.##.#\n"
    "#.##.#######.#.#######.##.#\n"
    "#o##.........#.........##o#\n"
    "#.#####.###########.#####.#\n"
    "#....##......#......##....#\n"
    "####.#######.#.#######.####\n"
    "#....##......#......##....#\n"
    "#.#####.###########.#####.#\n"
    "#....##.##...1...##.##....#\n"
    "####.##.##.##-##.##.##.####\n"
    ".....##.##.#324#.##.##.....\n"
    "#######.##.#####.##.#######\n"
    "#....##.##.......##.##....#\n"
    "#.##.##.##.#####.##.##.##.#\n"
    "#.##....##.#...#.##....##.#\n"
    "#.########.#.#.#.########.#\n"
    "#.##....##.#.#.#.##....##.#\n"
    "#.##.##.##.#.#.#.##.##.##.#\n"
    "#.##.##.##...P...##.##.##.#\n"
    "#.##.##.####.#.####.##.##.#\n"
    "#o##.##....#.#.#....##.##o#\n"
    "#.##.##.##.#.#.#.##.##.##.#\n"
    "#.##.##.##.#.#.#.##.##.##.#\n"
    "#.......##.......##.......#\n"
    "###########################\n";

constexpr std::string_view kHuge =
    "###############################\n"
    "#..............#..............#\n"
    "#.##.#########.#.#########.##.#\n"
    "#.##.#########.#.#########.##.#\n"
    "#o##...........#...........##o#\n"
    "#.##.####.##.#.#.#.##.####.##.#\n"
    "#.........##.#.#.#.##.........#\n"
    "#########.##.#.#.#.##.#########\n"
    "#########.##.#.#.#.##.#########\n"
    "...............#...............\n"
    "####.#.#####.#####.#####.#.####\n"
    "####.#.#####.#####.#####.#.####\n"
    "#....#.##......1......##.#....#\n"
    "#.##.#.##.##.##-##.##.##.#.##.#\n"
    "#.##.#.##.##.#324#.##.##.#.##.#\n"
    "#.##.#o##.##.#####.##.##o#.##.#\n"
    "#......##.............##......#\n"
    "############.#####.############\n"
    ".....#....##...#...##....#.....\n"
    "####.#.##.####.#.####.##.#.####\n"
    "#....#.##.##.......##.##.#....#\n"
    "#.####.##.##.#####.##.##.####.#\n"
    "#.####.##.##.#####.##.##.####.#\n"
    "#.##...##.##...P...##.##...##.#\n"
    "#.##.####.####.#.####.####.##.#\n"
    "#.##.####.####.#.####.####.##.#\n"
    "#o...#....##...#...##....#...o#\n"
    "#.##.#.#####.#.#.#.#####.#.##.#\n"
    "#.##.#.#####.#.#.#.#####.#.##.#\n"
    "#....#.......#...#.......#....#\n"
    "###############################\n";

}  // namespace

const std::vector<Maze>& Maze::all() {
    static const std::vector<Maze> mazes{Maze{kClassic}, Maze{kMedium}, Maze{kLarge}, Maze{kHuge}};
    return mazes;
}

Maze::Maze(std::string_view ascii) {
    bool has_pacman = false;
    while (!ascii.empty()) {
        const auto end = std::min(ascii.find('\n'), ascii.size());
        const std::string_view row = ascii.substr(0, end);
        ascii.remove_prefix(std::min(end + 1, ascii.size()));
        if (row.empty()) continue;  // a stray blank line must not wreck the level

        if (width_ == 0) width_ = static_cast<int>(row.size());
        if (static_cast<int>(row.size()) != width_)
            throw std::invalid_argument("maze row " + std::to_string(height_) + " has the wrong width");

        for (int x = 0; x < width_; ++x) {
            const char ch = row[static_cast<std::size_t>(x)];
            Tile tile = Tile::Floor;
            Item item = Item::None;
            switch (ch) {
                case '#': tile = Tile::Wall; break;
                case '-': tile = Tile::Door; break;
                case '.': item = Item::Dot; break;
                case 'o': item = Item::Pellet; break;
                case ' ': break;
                case 'P':
                    pacman_start_ = {x, height_};
                    has_pacman = true;
                    break;
                case '1': case '2': case '3': case '4':
                    ghost_starts_[static_cast<std::size_t>(ch - '1')] = Cell{x, height_};
                    if (ch != '1') tile = Tile::House;
                    break;
                default: throw std::invalid_argument(std::string("unknown maze character '") + ch + "'");
            }
            tiles_.push_back(tile);
            items_.push_back(item);
        }
        ++height_;
    }
    if (!has_pacman) throw std::invalid_argument("maze has no Pac-Man start");
    for (const auto& start : ghost_starts_)
        if (start && !ghost_starts_[0]) throw std::invalid_argument("maze has ghosts but no Blinky");
}

Cell Maze::wrap(Cell c) const { return {(c.x % width_ + width_) % width_, c.y}; }

Cell Maze::step(Cell c, Dir d) const {
    const Cell by = delta(d);
    return wrap({c.x + by.x, c.y + by.y});
}

int Maze::index(Cell c) const { return c.y * width_ + wrap(c).x; }

Tile Maze::tile(Cell c) const {
    if (c.y < 0 || c.y >= height_) return Tile::Wall;
    return tiles_[static_cast<std::size_t>(index(c))];
}

bool Maze::is_tunnel(Cell c) const {
    if (tile({0, c.y}) == Tile::Wall || tile({width_ - 1, c.y}) == Tile::Wall) return false;
    const auto corridor = [&](int x) {
        return tile({x, c.y}) == Tile::Floor && tile({x, c.y - 1}) == Tile::Wall &&
               tile({x, c.y + 1}) == Tile::Wall;
    };
    const int inward = c.x < width_ / 2 ? 1 : -1;
    for (int x = inward > 0 ? 0 : width_ - 1;; x += inward) {
        if (!corridor(x)) return false;
        if (x == c.x) return true;
    }
}

std::vector<int> Maze::distances_to(Cell target) const {
    std::vector<int> dist(tiles_.size(), -1);
    std::queue<Cell> open;
    dist[static_cast<std::size_t>(index(target))] = 0;
    open.push(target);
    while (!open.empty()) {
        const Cell at = open.front();
        open.pop();
        for (const Dir d : kDirs) {
            const Cell next = step(at, d);
            if (tile(next) == Tile::Wall) continue;
            int& seen = dist[static_cast<std::size_t>(index(next))];
            if (seen >= 0) continue;
            seen = dist[static_cast<std::size_t>(index(at))] + 1;
            open.push(next);
        }
    }
    return dist;
}

}  // namespace pac
