#include <algorithm>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <stdexcept>
#include <string>

#include "check.hpp"
#include "core/game.hpp"
#include "core/high_scores.hpp"

using namespace pac;

namespace {

constexpr int kMinute = 60 * kTicksPerSecond;

bool happened(const Game& g, Event e) { return std::ranges::count(g.events(), e) > 0; }

bool run_until(Game& g, const std::function<bool()>& done, int max_ticks = kMinute) {
    for (int i = 0; i < max_ticks; ++i) {
        if (done()) return true;
        g.tick();
    }
    return done();
}

void start(Game& g) {
    run_until(g, [&] { return g.phase() == Phase::Playing; });
}

Dir towards_nearest_item(const Game& g) {
    Dir best = g.pacman().dir;
    int best_distance = 1 << 30;
    const auto from = g.maze().distances_to(g.pacman().cell);
    Cell goal{-1, -1};
    for (int y = 0; y < g.maze().height(); ++y)
        for (int x = 0; x < g.maze().width(); ++x) {
            const int d = from[static_cast<std::size_t>(g.maze().index({x, y}))];
            if (g.item({x, y}) != Item::None && d >= 0 && d < best_distance) {
                best_distance = d;
                goal = {x, y};
            }
        }
    if (goal.x < 0) return best;
    const auto to = g.maze().distances_to(goal);
    for (const Dir d : kDirs) {
        const Cell next = g.maze().step(g.pacman().cell, d);
        if (g.maze().tile(next) == Tile::Floor &&
            to[static_cast<std::size_t>(g.maze().index(next))] == best_distance - 1)
            return d;
    }
    return best;
}

void classic_maze_is_sound() {
    const Maze& m = Maze::classic();
    CHECK(m.width() == 19 && m.height() == 19);
    CHECK(std::ranges::count(m.items(), Item::Dot) == 160);
    CHECK(std::ranges::count(m.items(), Item::Pellet) == 4);

    const auto reach = m.distances_to(m.pacman_start());
    for (int y = 0; y < m.height(); ++y)
        for (int x = 0; x < m.width(); ++x) {
            if (m.tile({x, y}) != Tile::Floor) continue;
            CHECK(reach[static_cast<std::size_t>(m.index({x, y}))] >= 0);
            int exits = 0;
            for (const Dir d : kDirs) exits += m.tile(m.step({x, y}, d)) == Tile::Floor;
            CHECK(exits >= 2);  // a dead end would trap Pac-Man and force ghosts to reverse
        }
    CHECK(m.is_tunnel({0, 9}) && m.is_tunnel({3, 9}) && !m.is_tunnel({4, 9}));
    CHECK(m.is_tunnel({18, 9}) && !m.is_tunnel({9, 15}));
}

// 2021: `while (!file.eof())` hung without map.txt and lost every dot to a trailing newline.
void maze_parsing_is_strict_but_forgives_blank_lines() {
    CHECK(Maze{"#####\n#P..#\n#####\n\n"}.items() == Maze{"#####\n#P..#\n#####"}.items());
    for (const char* bad : {"", "###\n#P.#\n###", "###\n#.#\n###", "###\n#P?\n###", "####\n#P2#\n####"}) {
        bool threw = false;
        try {
            Maze{bad};
        } catch (const std::invalid_argument&) {
            threw = true;
        }
        CHECK(threw);
    }
}

// 2021: both moved a whole tile per frame and could swap places without touching.
void pacman_and_ghost_cannot_pass_through_each_other() {
    for (int gap = 3; gap < 20; ++gap) {
        const std::string wall(static_cast<std::size_t>(gap) + 4, '#');
        Game g{Maze{wall + "\n#1" + std::string(static_cast<std::size_t>(gap), '.') + "P#\n" + wall}, 1};
        g.steer(Dir::Left);
        CHECK(run_until(g, [&] { return happened(g, Event::Died); }));
        CHECK(g.lives() == 2);
    }
}

// 2021: the wrap-around read past the end of the map and refused to turn back.
void tunnel_wraps_both_ways() {
    Game g{Maze{"#####\n  P  \n#####\n#...#\n#####"}, 1};
    start(g);
    g.steer(Dir::Left);
    CHECK(run_until(g, [&] { return g.pacman().cell.x == 4; }));
    g.steer(Dir::Right);
    CHECK(run_until(g, [&] { return g.pacman().cell.x == 0; }));
}

void steering_is_buffered_until_the_corner() {
    Game g{Maze{"#######\n#    P#\n## ####\n## . ##\n#######"}, 1};
    g.steer(Dir::Left);
    start(g);
    for (int i = 0; i < 20; ++i) g.tick();
    g.steer(Dir::Down);  // no opening here yet, and the corridor runs on past the one ahead
    bool overshot = false;
    CHECK(run_until(g, [&] {
        overshot |= g.pacman().cell.x < 2;
        return g.pacman().cell == Cell{2, 3};
    }));
    CHECK(!overshot);
}

// 2021: pressing down above the ghost house froze Pac-Man.
void the_ghost_house_door_does_not_stop_pacman() {
    Game g{Maze{"#######\n#    P#\n###-###\n#.....#\n#######"}, 1};
    g.steer(Dir::Left);
    start(g);
    for (int i = 0; i < 20; ++i) g.tick();
    g.steer(Dir::Down);
    CHECK(run_until(g, [&] { return g.pacman().cell == Cell{1, 1}; }));
    CHECK(g.phase() == Phase::Playing);
}

// 2021: eating a ghost at 174 points counted as clearing the level, four dots early;
// a revived ghost stayed edible; and ghosts kept their slow speed until the end.
void eaten_ghost_goes_home_and_comes_back_dangerous() {
    Game g{Maze{"##############\n#1   .oP    .#\n##############"}, 1};
    g.steer(Dir::Left);
    CHECK(run_until(g, [&] { return happened(g, Event::PelletEaten); }));
    CHECK(g.ghosts()[0].frightened);
    CHECK(run_until(g, [&] { return happened(g, Event::GhostEaten); }));
    CHECK(g.last_ghost_score() == 200);
    CHECK(g.items_left() > 0 && g.phase() == Phase::GhostEaten);
    CHECK(run_until(g, [&] { return g.ghosts()[0].state == GhostState::Roaming; }));
    CHECK(!g.ghosts()[0].frightened && g.fright_ticks_left() > 0);
    CHECK(run_until(g, [&] { return happened(g, Event::Died); }));
    CHECK(g.lives() == 2);
}

void ghosts_recover_their_speed_after_a_fright() {
    // Pac-Man is walled off with the pellet, so the ghost just circles its own room.
    Game g{Maze{"##########\n#    #oP #\n# ## #####\n#1   #...#\n##########"}, 1};
    const auto units_in_a_second = [&] {
        int travelled = 0;
        for (int i = 0; i < kTicksPerSecond; ++i) {
            const Point before = position(g.ghosts()[0].actor);
            g.tick();
            const Point after = position(g.ghosts()[0].actor);
            travelled += std::max(std::abs(after.x - before.x), std::abs(after.y - before.y));
        }
        return travelled;
    };
    g.steer(Dir::Right);
    start(g);
    const int normal = units_in_a_second();
    g.steer(Dir::Left);
    CHECK(run_until(g, [&] { return happened(g, Event::PelletEaten); }));
    const int frightened = units_in_a_second();
    CHECK(run_until(g, [&] { return g.fright_ticks_left() == 0; }));
    const int recovered = units_in_a_second();
    CHECK(frightened < normal * 3 / 4);
    CHECK(std::abs(recovered - normal) < normal / 10);
}

void clearing_every_item_and_nothing_less_wins() {
    std::string text;
    const Maze& classic = Maze::classic();
    for (int y = 0; y < classic.height(); ++y) {  // the classic level without its ghosts
        for (int x = 0; x < classic.width(); ++x) {
            const Item item = classic.items()[static_cast<std::size_t>(classic.index({x, y}))];
            const Tile tile = classic.tile({x, y});
            text += Cell{x, y} == classic.pacman_start() ? 'P'
                    : tile == Tile::Wall                ? '#'
                    : tile == Tile::Door                ? '-'
                    : item == Item::Dot                 ? '.'
                    : item == Item::Pellet              ? 'o'
                                                        : ' ';
        }
        text += '\n';
    }
    Game g{Maze{text}, 1};
    const bool cleared = run_until(
        g,
        [&] {
            if (g.pacman().progress == 0 || g.pacman().progress > kCellUnits - 100)
                g.steer(towards_nearest_item(g));
            return happened(g, Event::LevelCleared);
        },
        5 * kMinute);
    CHECK(cleared);
    CHECK(g.items_left() == 0);
    CHECK(g.score() == 160 * 10 + 4 * 50);
    CHECK(run_until(g, [&] { return g.level() == 2; }));
    CHECK(g.items_left() == 164 && g.lives() == 3);
}

void random_play_keeps_the_rules() {
    int ghosts_eaten = 0;
    int left_house = 0;
    for (std::uint32_t seed = 1; seed <= 60; ++seed) {
        std::mt19937 input{seed};
        Game g{Maze::classic(), seed};
        long expected = 0;
        for (int i = 0; i < 6 * kMinute && g.phase() != Phase::GameOver; ++i) {
            if (i % 15 == 0) g.steer(input() % 3 == 0 ? static_cast<Dir>(input() % 4) : towards_nearest_item(g));
            const int before = g.items_left();
            g.tick();
            for (const Event e : g.events()) {
                if (e == Event::DotEaten) expected += 10;
                if (e == Event::PelletEaten) expected += 50;
                if (e == Event::GhostEaten) ++ghosts_eaten;
                if (e == Event::LevelCleared) CHECK(before == 1 && g.items_left() == 0);
            }
            if (happened(g, Event::GhostEaten)) expected = g.score();
            CHECK(g.score() == expected);
            CHECK(g.maze().tile(g.pacman().cell) == Tile::Floor);
            CHECK(g.lives() >= 0 && g.lives() <= 3);
            for (const Ghost& ghost : g.ghosts()) {
                const Tile tile = g.maze().tile(ghost.actor.cell);
                CHECK(tile != Tile::Wall);
                if (ghost.state == GhostState::Roaming) CHECK(tile == Tile::Floor);
                if (ghost.name == GhostName::Clyde && ghost.state == GhostState::Roaming) ++left_house;
            }
        }
        CHECK(g.phase() == Phase::GameOver || g.level() > 1);
    }
    CHECK(ghosts_eaten > 0);
    CHECK(left_house > 0);
}

void same_seed_same_game() {
    Game a{Maze::classic(), 7};
    Game b{Maze::classic(), 7};
    for (int i = 0; i < kMinute; ++i) {
        const Dir d = static_cast<Dir>((i / 50) % 4);
        a.steer(d);
        b.steer(d);
        a.tick();
        b.tick();
    }
    CHECK(a.score() == b.score() && a.pacman().cell == b.pacman().cell);
    for (std::size_t i = 0; i < a.ghosts().size(); ++i)
        CHECK(a.ghosts()[i].actor.cell == b.ghosts()[i].actor.cell);
}

// 2021: Save_high_score() existed but nothing ever called it.
void high_scores_survive_a_restart() {
    const auto file = std::filesystem::temp_directory_path() / "pacman_core_test_scores.txt";
    std::filesystem::remove(file);
    {
        HighScores scores{file};
        CHECK(scores.best() == 2150);
        CHECK(!scores.submit(100));
        CHECK(scores.submit(9000));
        CHECK(scores.submit(2100));
    }
    CHECK((HighScores{file}.all() == std::array<long, 3>{9000, 2150, 2100}));
    std::ofstream{file} << "garbage";
    CHECK(HighScores{file}.best() == 2150);
    std::filesystem::remove(file);
}

}  // namespace

int main() {
    classic_maze_is_sound();
    maze_parsing_is_strict_but_forgives_blank_lines();
    pacman_and_ghost_cannot_pass_through_each_other();
    tunnel_wraps_both_ways();
    steering_is_buffered_until_the_corner();
    the_ghost_house_door_does_not_stop_pacman();
    eaten_ghost_goes_home_and_comes_back_dangerous();
    ghosts_recover_their_speed_after_a_fright();
    clearing_every_item_and_nothing_less_wins();
    random_play_keeps_the_rules();
    same_seed_same_game();
    high_scores_survive_a_restart();
    return report("core");
}
