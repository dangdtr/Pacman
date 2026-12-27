#pragma once

#include <random>
#include <utility>
#include <vector>

#include "core/maze.hpp"

namespace pac {

// The simulation advances in fixed ticks and integer units, so a run is fully
// determined by its seed and inputs. One tile per second is 10 units per tick.
inline constexpr int kTicksPerSecond = 120;
inline constexpr int kCellUnits = 1200;

// Something on the grid: `progress` units along the way from `cell` towards `dir`.
struct Actor {
    Cell cell;
    Dir dir = Dir::Left;
    int progress = 0;
};

struct Point {  // in units; {0, 0} is the centre of the top-left cell
    int x = 0;
    int y = 0;
};
Point position(const Actor& a);

enum class GhostState : std::uint8_t { Waiting, Leaving, Roaming, Eaten };

struct Ghost {
    GhostName name = GhostName::Blinky;
    GhostState state = GhostState::Waiting;
    bool frightened = false;
    int release_ticks = 0;
    Actor actor;
};

enum class Phase : std::uint8_t { Ready, Playing, GhostEaten, Dying, LevelClear, GameOver };
enum class Event : std::uint8_t { DotEaten, PelletEaten, GhostEaten, Died, LevelCleared, GameOver };

class Game {
public:
    // Plays `mazes` in order, over and over, beginning with number `first`.
    Game(std::vector<Maze> mazes, std::uint32_t seed, std::size_t first = 0);
    Game(Maze maze, std::uint32_t seed) : Game(std::vector<Maze>{std::move(maze)}, seed) {}

    // Remembered until it becomes possible, so turning early at a corner works.
    void steer(Dir d) { wanted_ = d; }
    void tick();

    // What happened during the last tick().
    const std::vector<Event>& events() const { return events_; }

    const Maze& maze() const { return mazes_[current_]; }
    Item item(Cell c) const { return items_[static_cast<std::size_t>(maze().index(c))]; }
    int items_left() const { return items_left_; }
    const Actor& pacman() const { return pacman_; }
    bool pacman_moving() const { return pacman_moving_; }
    const std::vector<Ghost>& ghosts() const { return ghosts_; }
    Phase phase() const { return phase_; }
    int phase_ticks() const { return phase_ticks_; }  // since the phase began
    int fright_ticks_left() const { return fright_ticks_; }
    int last_ghost_score() const { return last_ghost_score_; }
    long score() const { return score_; }
    int lives() const { return lives_; }
    int level() const { return level_; }

private:
    void enter(Phase p);
    void start_level();
    void reset_actors();
    void play();
    void update_modes();
    void reverse_ghosts();
    void move_pacman();
    void eat_item();
    void move_ghost(Ghost& g);
    void collide();

    bool open_to_pacman(Dir d) const;
    int ghost_speed(const Ghost& g) const;
    Cell target_of(const Ghost& g) const;
    Dir choose_dir(const Ghost& g);
    Dir downhill(Cell from, const std::vector<int>& distances) const;

    std::vector<Maze> mazes_;
    std::size_t current_;
    std::mt19937 rng_;
    std::vector<int> to_exit_;
    std::vector<int> to_home_;

    std::vector<Item> items_;
    int items_left_ = 0;
    Actor pacman_;
    Dir wanted_ = Dir::Left;
    bool pacman_moving_ = false;
    std::vector<Ghost> ghosts_;

    Phase phase_ = Phase::Ready;
    int phase_ticks_ = 0;
    std::size_t mode_ = 0;  // even: scatter, odd: chase
    int mode_ticks_ = 0;
    int fright_ticks_ = 0;
    int combo_ = 0;
    int last_ghost_score_ = 0;
    long score_ = 0;
    int lives_ = 3;
    int level_ = 1;
    std::vector<Event> events_;
};

}  // namespace pac
