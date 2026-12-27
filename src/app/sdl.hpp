#pragma once

#include <SDL3/SDL.h>

#include <memory>
#include <stdexcept>
#include <string>

namespace pac {

struct SdlDeleter {
    void operator()(SDL_Window* p) const { SDL_DestroyWindow(p); }
    void operator()(SDL_Renderer* p) const { SDL_DestroyRenderer(p); }
    void operator()(SDL_Texture* p) const { SDL_DestroyTexture(p); }
    void operator()(SDL_AudioStream* p) const { SDL_DestroyAudioStream(p); }
};
template <class T>
using SdlPtr = std::unique_ptr<T, SdlDeleter>;

[[noreturn]] inline void throw_sdl(const std::string& what) {
    throw std::runtime_error(what + ": " + SDL_GetError());
}

struct SdlSession {
    explicit SdlSession(SDL_InitFlags flags) {
        if (!SDL_Init(flags)) throw_sdl("cannot start SDL");
    }
    ~SdlSession() { SDL_Quit(); }
    SdlSession(const SdlSession&) = delete;
    SdlSession& operator=(const SdlSession&) = delete;
};

}  // namespace pac
