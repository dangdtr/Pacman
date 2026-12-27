# Pac-Man

A Pac-Man clone in C++20 and SDL3. I first wrote it in 2021 as my first-year project for
Advanced Programming (INT2215), and remade it in 2026: one engineer, one AI pair, six years later.

![Gameplay](docs/play.png)

The original is still in the history: [`bddb574`](https://github.com/dangdtr/Pacman/tree/bddb574)
([video](https://youtu.be/uUaygTeQNYE)).

## Build and run

Needs CMake 3.24+ and a C++20 compiler. SDL 3.4 is used if installed (`brew install sdl3`),
otherwise CMake downloads and builds it.

```sh
cmake -S . -B build
cmake --build build --parallel
./build/pacman
```

| Key | Action |
|---|---|
| Arrows / WASD | Pick a map in the menu. In a game, move: press early and the turn happens at the next opening |
| Esc | Pause, resume |
| Space | Play, resume |
| H / M / Q | Help / menu / quit |

## Tests

```sh
ctest --test-dir build --output-on-failure -j3
```

Add `-DPACMAN_SANITIZE=ON` when configuring to run them under ASan and UBSan.

## Layout

- `src/core`: the rules. No SDL, fixed 120 Hz ticks, integer positions, so a seed and the inputs
  fully determine a game.
- `src/app`: window, drawing, sound and input.
- `tests/core_test.cpp`: rules, regressions for the 2021 gameplay bugs, and random full games.
- `tests/app_test.cpp`: runs the real app without a display.

There are four mazes, from the original 19x19 up to 31x31, and each cleared level leads to the next.
Each is one ASCII drawing in `src/core/maze.cpp`, so adding one is adding a drawing. Walls, dots, collisions and the picture all come from it.

## 2021 and 2026

| 2021 | 2026 |
|---|---|
| Pac-Man and a ghost could swap tiles and pass through each other | Continuous positions and a distance check |
| Quitting from the menu or pause left the process running | One loop, one `quit` flag, RAII for SDL objects |
| Eating a ghost at 174 points won the level four dots early | A level ends when no items are left |
| Releasing a key also steered | Only key presses steer, and turns are buffered |
| A trailing newline in `map.txt` erased every dot, a missing file hung the game | The maze is compiled in and validated |
| High scores were never saved | Saved after every game |
| Ghosts stayed slow for good after the first power pellet | Speed follows each ghost's own state |
| All four ghosts moved at random | Blinky, Pinky, Inky and Clyde with scatter and chase |
| 8 frames per second | As fast as the display |
| 22 DLLs and an `.exe` in git | One dependency, fetched by CMake |
