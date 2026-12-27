#include "core/game.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <limits>
#include <stdexcept>
#include <utility>

namespace pac {

namespace {

constexpr int seconds(double s) { return static_cast<int>(s * kTicksPerSecond); }

constexpr int kReadyTicks = seconds(2);
constexpr int kGhostEatenTicks = seconds(0.5);
constexpr int kDyingTicks = seconds(1.6);
constexpr int kLevelClearTicks = seconds(2);

// Scatter, chase, scatter, chase... then chase for the rest of the level.
constexpr std::array kModeTicks{seconds(7), seconds(20), seconds(7), seconds(20),
                                seconds(5), seconds(20), seconds(5)};
// Indexed by GhostName.
constexpr std::array kReleaseTicks{0, seconds(1), seconds(4), seconds(8)};

// Units per tick, i.e. ten times the speed in tiles per second.
constexpr int kPacmanSpeed = 80;
constexpr int kGhostSpeed = 64;
constexpr int kGhostSpeedPerLevel = 3;
constexpr int kGhostSpeedMax = 78;
constexpr int kFrightenedSpeed = 45;
constexpr int kTunnelSpeed = 45;
constexpr int kEatenSpeed = 160;

constexpr int kTouchDistance = kCellUnits * 6 / 10;

constexpr int fright_ticks(int level) { return seconds(std::max(9 - level, 3)); }

int squared_distance(Cell a, Cell b) {
    const int dx = a.x - b.x;
    const int dy = a.y - b.y;
    return dx * dx + dy * dy;
}

Cell ahead(const Actor& a, int cells) {
    const Cell by = delta(a.dir);
    return {a.cell.x + by.x * cells, a.cell.y + by.y * cells};
}

}  // namespace

Point position(const Actor& a) {
    const Cell by = delta(a.dir);
    return {a.cell.x * kCellUnits + by.x * a.progress, a.cell.y * kCellUnits + by.y * a.progress};
}

Game::Game(std::vector<Maze> mazes, std::uint32_t seed, std::size_t first)
    : mazes_(std::move(mazes)), current_(first), rng_(seed) {
    if (current_ >= mazes_.size()) throw std::out_of_range("no such maze");
    start_level();
}

void Game::enter(Phase p) {
    phase_ = p;
    phase_ticks_ = 0;
}

void Game::start_level() {
    if (const auto exit = maze().ghost_start(GhostName::Blinky)) {
        to_exit_ = maze().distances_to(*exit);
        to_home_ = maze().distances_to(maze().ghost_start(GhostName::Pinky).value_or(*exit));
    }
    items_ = maze().items();
    items_left_ = static_cast<int>(std::ranges::count_if(items_, [](Item i) { return i != Item::None; }));
    reset_actors();
}

void Game::reset_actors() {
    pacman_ = {maze().pacman_start(), Dir::Left, 0};
    wanted_ = Dir::Left;
    pacman_moving_ = false;
    mode_ = 0;
    mode_ticks_ = 0;
    fright_ticks_ = 0;
    combo_ = 0;

    ghosts_.clear();
    for (const GhostName name : {GhostName::Blinky, GhostName::Pinky, GhostName::Inky, GhostName::Clyde}) {
        const auto start = maze().ghost_start(name);
        if (!start) continue;
        Ghost g;
        g.name = name;
        g.state = name == GhostName::Blinky ? GhostState::Roaming : GhostState::Waiting;
        g.release_ticks = kReleaseTicks[static_cast<std::size_t>(name)];
        g.actor.cell = *start;
        ghosts_.push_back(g);
    }
    for (Ghost& g : ghosts_) {
        if (g.state != GhostState::Roaming) continue;
        if (maze().tile(maze().step(g.actor.cell, g.actor.dir)) != Tile::Floor) g.actor.dir = choose_dir(g);
    }
    enter(Phase::Ready);
}

void Game::tick() {
    events_.clear();
    ++phase_ticks_;
    switch (phase_) {
        case Phase::Ready:
            if (phase_ticks_ >= kReadyTicks) enter(Phase::Playing);
            break;
        case Phase::Playing: play(); break;
        case Phase::GhostEaten:
            if (phase_ticks_ >= kGhostEatenTicks) enter(Phase::Playing);
            break;
        case Phase::Dying:
            if (phase_ticks_ < kDyingTicks) break;
            if (lives_ > 0) {
                reset_actors();
            } else {
                events_.push_back(Event::GameOver);
                enter(Phase::GameOver);
            }
            break;
        case Phase::LevelClear:
            if (phase_ticks_ < kLevelClearTicks) break;
            ++level_;
            current_ = (current_ + 1) % mazes_.size();
            start_level();
            break;
        case Phase::GameOver: break;
    }
}

void Game::play() {
    update_modes();
    move_pacman();
    if (items_left_ == 0) {
        events_.push_back(Event::LevelCleared);
        enter(Phase::LevelClear);
        return;
    }
    for (Ghost& g : ghosts_) move_ghost(g);
    collide();
}

void Game::update_modes() {
    if (fright_ticks_ > 0) {  // the scatter/chase clock stands still meanwhile
        if (--fright_ticks_ == 0)
            for (Ghost& g : ghosts_) g.frightened = false;
        return;
    }
    if (mode_ < kModeTicks.size() && ++mode_ticks_ >= kModeTicks[mode_]) {
        ++mode_;
        mode_ticks_ = 0;
        reverse_ghosts();
    }
}

void Game::reverse_ghosts() {
    for (Ghost& g : ghosts_) {
        if (g.state != GhostState::Roaming) continue;
        Actor& a = g.actor;
        a.cell = maze().step(a.cell, a.dir);
        a.dir = opposite(a.dir);
        a.progress = kCellUnits - a.progress;
    }
}

bool Game::open_to_pacman(Dir d) const { return maze().tile(maze().step(pacman_.cell, d)) == Tile::Floor; }

void Game::move_pacman() {
    Actor& a = pacman_;
    if (a.progress > 0 && wanted_ == opposite(a.dir)) {
        a.cell = maze().step(a.cell, a.dir);
        a.dir = wanted_;
        a.progress = kCellUnits - a.progress;
    }
    if (a.progress == 0) {
        if (open_to_pacman(wanted_)) a.dir = wanted_;
        pacman_moving_ = open_to_pacman(a.dir);
        if (!pacman_moving_) return;
    }

    a.progress += kPacmanSpeed;
    if (a.progress < kCellUnits) return;
    a.cell = maze().step(a.cell, a.dir);
    a.progress -= kCellUnits;
    eat_item();
    if (open_to_pacman(wanted_)) {
        a.dir = wanted_;
    } else if (!open_to_pacman(a.dir)) {
        a.progress = 0;
    }
}

void Game::eat_item() {
    Item& here = items_[static_cast<std::size_t>(maze().index(pacman_.cell))];
    const Item eaten = std::exchange(here, Item::None);
    if (eaten == Item::None) return;
    --items_left_;
    if (eaten == Item::Dot) {
        score_ += 10;
        events_.push_back(Event::DotEaten);
        return;
    }
    score_ += 50;
    events_.push_back(Event::PelletEaten);
    combo_ = 0;
    fright_ticks_ = fright_ticks(level_);
    reverse_ghosts();
    for (Ghost& g : ghosts_) g.frightened = g.state != GhostState::Eaten;
}

int Game::ghost_speed(const Ghost& g) const {
    if (g.state == GhostState::Eaten) return kEatenSpeed;
    if (g.frightened) return kFrightenedSpeed;
    if (maze().is_tunnel(g.actor.cell)) return kTunnelSpeed;
    return std::min(kGhostSpeed + kGhostSpeedPerLevel * (level_ - 1), kGhostSpeedMax);
}

void Game::move_ghost(Ghost& g) {
    if (g.state == GhostState::Waiting) {
        if (--g.release_ticks > 0) return;
        g.state = GhostState::Leaving;
        g.actor.dir = choose_dir(g);
    }

    Actor& a = g.actor;
    a.progress += ghost_speed(g);
    if (a.progress < kCellUnits) return;
    a.cell = maze().step(a.cell, a.dir);
    a.progress -= kCellUnits;

    const auto at = static_cast<std::size_t>(maze().index(a.cell));
    if (g.state == GhostState::Eaten && to_home_[at] == 0) g.state = GhostState::Leaving;
    if (g.state == GhostState::Leaving && to_exit_[at] == 0) g.state = GhostState::Roaming;
    a.dir = choose_dir(g);
}

Dir Game::downhill(Cell from, const std::vector<int>& distances) const {
    Dir best = Dir::Up;
    int best_distance = std::numeric_limits<int>::max();
    for (const Dir d : kDirs) {
        const Cell next = maze().step(from, d);
        if (maze().tile(next) == Tile::Wall) continue;
        const int distance = distances[static_cast<std::size_t>(maze().index(next))];
        if (distance >= 0 && distance < best_distance) {
            best = d;
            best_distance = distance;
        }
    }
    return best;
}

Dir Game::choose_dir(const Ghost& g) {
    const Actor& a = g.actor;
    if (g.state == GhostState::Eaten) return downhill(a.cell, to_home_);
    if (g.state != GhostState::Roaming) return downhill(a.cell, to_exit_);

    std::array<Dir, 4> options{};
    std::size_t count = 0;
    for (const Dir d : kDirs)
        if (d != opposite(a.dir) && maze().tile(maze().step(a.cell, d)) == Tile::Floor) options[count++] = d;
    if (count == 0) return opposite(a.dir);  // dead end
    if (g.frightened) return options[rng_() % count];

    const Cell target = target_of(g);
    return *std::min_element(options.begin(), options.begin() + static_cast<std::ptrdiff_t>(count),
                             [&](Dir l, Dir r) {
                                 return squared_distance(maze().step(a.cell, l), target) <
                                        squared_distance(maze().step(a.cell, r), target);
                             });
}

// The four arcade personalities.
Cell Game::target_of(const Ghost& g) const {
    const int right = maze().width() - 1;
    const int bottom = maze().height() - 1;
    const std::array<Cell, 4> corners{Cell{right, 0}, Cell{0, 0}, Cell{right, bottom}, Cell{0, bottom}};
    const Cell corner = corners[static_cast<std::size_t>(g.name)];
    if (mode_ % 2 == 0) return corner;

    switch (g.name) {
        case GhostName::Blinky: return pacman_.cell;     // right behind you
        case GhostName::Pinky: return ahead(pacman_, 4);  // cuts you off
        case GhostName::Inky: {                           // pincers with Blinky
            const Cell pivot = ahead(pacman_, 2);
            const Cell blinky = ghosts_.front().actor.cell;
            return {2 * pivot.x - blinky.x, 2 * pivot.y - blinky.y};
        }
        case GhostName::Clyde:  // loses his nerve up close
            return squared_distance(g.actor.cell, pacman_.cell) > 8 * 8 ? pacman_.cell : corner;
    }
    return corner;
}

void Game::collide() {
    const Point p = position(pacman_);
    const int around = maze().width() * kCellUnits;
    for (Ghost& g : ghosts_) {
        if (g.state == GhostState::Eaten) continue;
        const Point q = position(g.actor);
        int dx = std::abs(p.x - q.x) % around;
        dx = std::min(dx, around - dx);
        if (dx + std::abs(p.y - q.y) >= kTouchDistance) continue;

        if (!g.frightened) {
            --lives_;
            events_.push_back(Event::Died);
            enter(Phase::Dying);
            return;
        }
        g.frightened = false;
        g.state = GhostState::Eaten;
        last_ghost_score_ = 200 << std::min(combo_++, 3);
        score_ += last_ghost_score_;
        events_.push_back(Event::GhostEaten);
        enter(Phase::GhostEaten);
    }
}

}  // namespace pac
