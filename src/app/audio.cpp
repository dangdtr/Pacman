#include "app/audio.hpp"

namespace pac {

Audio::Audio(const std::filesystem::path& sounds) {
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        SDL_Log("no sound: %s", SDL_GetError());
        return;
    }
    device_ = SDL_OpenAudioDevice(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, nullptr);
    if (device_ == 0) SDL_Log("no sound: %s", SDL_GetError());

    constexpr std::array files{"pacman_chomp.wav", "pacman_eatfruit.wav", "pacman_eatghost.wav",
                               "pacman_death.wav"};
    for (std::size_t i = 0; i < files.size(); ++i) {
        const std::string path = (sounds / files[i]).string();
        SDL_AudioSpec spec{};
        Uint8* data = nullptr;
        Uint32 size = 0;
        if (!SDL_LoadWAV(path.c_str(), &spec, &data, &size)) throw_sdl("cannot load " + path);
        clips_[i].samples.assign(data, data + size);
        SDL_free(data);
        if (device_ == 0) continue;
        clips_[i].stream.reset(SDL_CreateAudioStream(&spec, nullptr));
        if (!clips_[i].stream || !SDL_BindAudioStream(device_, clips_[i].stream.get()))
            throw_sdl("cannot play " + path);
    }
}

Audio::~Audio() {
    for (Clip& clip : clips_) clip.stream.reset();
    if (device_ != 0) SDL_CloseAudioDevice(device_);
}

void Audio::play(Sound s) {
    Clip& clip = clips_[static_cast<std::size_t>(s)];
    if (!clip.stream) return;
    // Dots come faster than the chomp lasts: let it finish instead of stuttering.
    if (s == Sound::Chomp && SDL_GetAudioStreamAvailable(clip.stream.get()) > 0) return;
    SDL_ClearAudioStream(clip.stream.get());
    SDL_PutAudioStreamData(clip.stream.get(), clip.samples.data(), static_cast<int>(clip.samples.size()));
    SDL_FlushAudioStream(clip.stream.get());
}

void Audio::stop() {
    for (Clip& clip : clips_)
        if (clip.stream) SDL_ClearAudioStream(clip.stream.get());
}

}  // namespace pac
