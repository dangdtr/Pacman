#include "app/app.hpp"

#include <algorithm>
#include <random>

namespace pac {

namespace {

constexpr Uint64 kTickNs = SDL_NS_PER_SECOND / kTicksPerSecond;
constexpr Uint64 kLongestFrameNs = SDL_NS_PER_SECOND / 10;  // after a hitch, slow down instead of jumping

}  // namespace

App::App(const std::filesystem::path& assets, const std::filesystem::path& score_file)
    : audio_(assets / "sound"), scores_(score_file) {
    // As tall as the biggest maze, if the display has room for it.
    int height = Maze::all().back().height() * kTilePixels + kHudHeight;
    SDL_Rect usable;
    if (SDL_GetDisplayUsableBounds(SDL_GetPrimaryDisplay(), &usable)) height = std::min(height, usable.h * 9 / 10);
    window_.reset(SDL_CreateWindow("Pac-Man", height * kMenuWidth / kMenuHeight, height,
                                   SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY));
    if (!window_) throw_sdl("cannot open a window");
    sdl_renderer_.reset(SDL_CreateRenderer(window_.get(), nullptr));
    if (!sdl_renderer_) throw_sdl("cannot create a renderer");
    SDL_SetRenderVSync(sdl_renderer_.get(), 1);
    renderer_.emplace(sdl_renderer_.get(), assets / "image");
}

void App::run() {
    Uint64 last = SDL_GetTicksNS();
    while (!quit_) {
        SDL_Event event;
        while (!quit_ && SDL_PollEvent(&event)) handle(event);

        const Uint64 now = SDL_GetTicksNS();
        advance(std::min(now - last, kLongestFrameNs));
        last = now;

        draw();
        SDL_RenderPresent(sdl_renderer_.get());
        // A hidden window or a driver without vsync would otherwise spin.
        if (SDL_GetTicksNS() - now < 2 * SDL_NS_PER_MS) SDL_Delay(4);
    }
    leave_game(Screen::Menu);
}

void App::handle(const SDL_Event& event) {
    switch (event.type) {
        case SDL_EVENT_QUIT: quit_ = true; break;
        case SDL_EVENT_WINDOW_FOCUS_LOST:
            if (screen_ == Screen::Playing) screen_ = Screen::Paused;
            break;
        case SDL_EVENT_KEY_DOWN:
            if (!event.key.repeat) press(event.key.key);
            break;
        default: break;
    }
}

void App::press(SDL_Keycode key) {
    if (screen_ == Screen::Playing) {
        switch (key) {
            case SDLK_UP: case SDLK_W: game_->steer(Dir::Up); break;
            case SDLK_LEFT: case SDLK_A: game_->steer(Dir::Left); break;
            case SDLK_DOWN: case SDLK_S: game_->steer(Dir::Down); break;
            case SDLK_RIGHT: case SDLK_D: game_->steer(Dir::Right); break;
            case SDLK_ESCAPE: screen_ = Screen::Paused; break;
            default: break;
        }
        return;
    }
    const std::size_t mazes = Maze::all().size();
    switch (key) {
        case SDLK_LEFT: case SDLK_A:
            if (screen_ == Screen::Menu) first_maze_ = (first_maze_ + mazes - 1) % mazes;
            break;
        case SDLK_RIGHT: case SDLK_D:
            if (screen_ == Screen::Menu) first_maze_ = (first_maze_ + 1) % mazes;
            break;
        case SDLK_SPACE:
            if (screen_ == Screen::Paused) {
                screen_ = Screen::Playing;
            } else {
                start_game();
            }
            break;
        case SDLK_ESCAPE:
            if (screen_ == Screen::Paused) screen_ = Screen::Playing;
            break;
        case SDLK_H:
            if (screen_ == Screen::Menu) screen_ = Screen::Help;
            break;
        case SDLK_M: leave_game(Screen::Menu); break;
        case SDLK_Q: quit_ = true; break;
        default: break;
    }
}

void App::start_game() {
    game_.emplace(Maze::all(), std::random_device{}(), first_maze_);
    unspent_ns_ = 0;
    screen_ = Screen::Playing;
}

void App::leave_game(Screen next) {
    if (game_ && screen_ != Screen::GameOver) scores_.submit(game_->score());  // only once per game
    if (next != Screen::GameOver) game_.reset();
    audio_.stop();
    screen_ = next;
}

void App::advance(Uint64 elapsed_ns) {
    if (screen_ != Screen::Playing) return;
    unspent_ns_ += elapsed_ns;
    for (; unspent_ns_ >= kTickNs; unspent_ns_ -= kTickNs) {
        game_->tick();
        for (const Event e : game_->events()) {
            switch (e) {
                case Event::DotEaten: audio_.play(Sound::Chomp); break;
                case Event::PelletEaten: audio_.play(Sound::Pellet); break;
                case Event::GhostEaten: audio_.play(Sound::Ghost); break;
                case Event::Died: audio_.play(Sound::Death); break;
                case Event::LevelCleared: break;
                case Event::GameOver: leave_game(Screen::GameOver); return;
            }
        }
    }
}

void App::draw() {
    switch (screen_) {
        case Screen::Menu: renderer_->menu(scores_, first_maze_); break;
        case Screen::Help: renderer_->help(); break;
        case Screen::Playing: renderer_->game(*game_, scores_.best()); break;
        case Screen::Paused:
            renderer_->game(*game_, scores_.best());
            renderer_->overlay("PAUSED", "SPACE: RESUME   M: MENU   Q: QUIT");
            break;
        case Screen::GameOver:
            renderer_->game(*game_, scores_.best());
            renderer_->overlay("GAME OVER", "SPACE: PLAY AGAIN   M: MENU   Q: QUIT");
            break;
    }
}

}  // namespace pac
