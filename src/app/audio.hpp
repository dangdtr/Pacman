#pragma once

#include <array>
#include <filesystem>
#include <vector>

#include "app/sdl.hpp"

namespace pac {

enum class Sound : std::uint8_t { Chomp, Pellet, Ghost, Death };

// SDL mixes one stream per sound. Without a sound card the game is simply silent.
class Audio {
public:
    explicit Audio(const std::filesystem::path& sounds);
    ~Audio();
    Audio(const Audio&) = delete;
    Audio& operator=(const Audio&) = delete;

    void play(Sound s);
    void stop();

private:
    struct Clip {
        std::vector<Uint8> samples;
        SdlPtr<SDL_AudioStream> stream;
    };
    SDL_AudioDeviceID device_ = 0;
    std::array<Clip, 4> clips_;
};

}  // namespace pac
