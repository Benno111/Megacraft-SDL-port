#include "resources.hpp"

#include <algorithm>
#include <iostream>

namespace strata {
namespace {

constexpr int sampleRate = 24000;
constexpr SDL_AudioFormat sampleFormat = AUDIO_S16LSB;

bool readWav(const std::string& filename, std::vector<Uint8>& clip) {
    SDL_AudioSpec spec{};
    Uint8* samples = nullptr;
    Uint32 length = 0;
    if (!SDL_LoadWAV(filename.c_str(), &spec, &samples, &length)) {
        std::cerr << filename << " - " << SDL_GetError() << '\n';
        return false;
    }
    const auto release = std::unique_ptr<Uint8, decltype(&SDL_FreeWAV)>(samples, SDL_FreeWAV);
    if (spec.freq != sampleRate || spec.format != sampleFormat || spec.channels != 1 ||
        length == 0 || length % 2 != 0) {
        std::cerr << "Unexpected audio format in " << filename << '\n';
        return false;
    }
    clip.assign(samples, samples + length);
    return true;
}

}

bool Art::load(SDL_Renderer* renderer, const std::string& directory) {
    constexpr std::array<const char*, Count> files{nullptr, "moss", "silt", "shale", "reed",
        "fiber", "panel", "lantern", "amber", "boundary", "overworld", "player-left", "player-right",
        "health", "hunger", "health-empty", "health-half", "hunger-empty", "hunger-half", "title", "world-selection", "world-create"};
    for (std::size_t i = 1; i < files.size(); ++i) {
        const auto path = directory + files[i] + ".bmp";
        auto surface = std::unique_ptr<SDL_Surface, decltype(&SDL_FreeSurface)>(SDL_LoadBMP(path.c_str()), SDL_FreeSurface);
        if (surface) pictures[i].reset(SDL_CreateTextureFromSurface(renderer, surface.get()));
        if (!pictures[i]) {
            std::cerr << path << " - " << SDL_GetError() << '\n';
            return false;
        }
        SDL_SetTextureBlendMode(pictures[i].get(), SDL_BLENDMODE_BLEND);
    }
    return true;
}

void Art::draw(SDL_Renderer* renderer, Picture picture, const SDL_Rect& destination, double brightness) const {
    if (picture == Air) return;
    auto* texture = pictures[picture].get();
    const auto shade = static_cast<Uint8>(std::clamp(brightness, 0.0, 1.0) * 255);
    SDL_SetTextureColorMod(texture, shade, shade, shade);
    SDL_RenderCopy(renderer, texture, nullptr, &destination);
}

Audio::~Audio() {
    if (device) SDL_CloseAudioDevice(device);
}

bool Audio::open(const std::string& directory) {
    constexpr std::array<const char*, 5> filenames{"grass.wav", "dirt.wav", "stone.wav", "eat.wav", "craft.wav"};
    for (std::size_t i = 0; i < filenames.size(); ++i)
        if (!readWav(directory + filenames[i], effects[i])) return false;
    if (!readWav(directory + "overworld.wav", music)) return false;

    SDL_AudioSpec spec{};
    spec.freq = sampleRate;
    spec.format = sampleFormat;
    spec.channels = 1;
    spec.samples = 512;
    spec.callback = mix;
    spec.userdata = this;
    device = SDL_OpenAudioDevice(nullptr, 0, &spec, nullptr, 0);
    if (!device) {
        std::cerr << SDL_GetError() << '\n';
        return false;
    }
    SDL_PauseAudioDevice(device, 0);
    return true;
}

void Audio::play(Effect effect) {
    if (!device || muted) return;
    SDL_LockAudioDevice(device);
    playing = &effects[effect];
    effectOffset = 0;
    SDL_UnlockAudioDevice(device);
}

void Audio::toggleMute() {
    if (!device) return;
    muted = !muted;
    SDL_PauseAudioDevice(device, muted ? 1 : 0);
}

void SDLCALL Audio::mix(void* userdata, Uint8* stream, int length) {
    auto& audio = *static_cast<Audio*>(userdata);
    SDL_memset(stream, 0, static_cast<std::size_t>(length));
    const auto bytes = static_cast<std::size_t>(length);
    std::size_t written = 0;
    while (written < bytes) {
        const auto count = std::min(bytes - written, audio.music.size() - audio.musicOffset);
        SDL_MixAudioFormat(stream + written, audio.music.data() + audio.musicOffset,
                           sampleFormat, static_cast<Uint32>(count), SDL_MIX_MAXVOLUME / 5);
        written += count;
        audio.musicOffset = (audio.musicOffset + count) % audio.music.size();
    }
    if (audio.playing) {
        const auto count = std::min(bytes, audio.playing->size() - audio.effectOffset);
        SDL_MixAudioFormat(stream, audio.playing->data() + audio.effectOffset,
                           sampleFormat, static_cast<Uint32>(count), SDL_MIX_MAXVOLUME / 2);
        audio.effectOffset += count;
        if (audio.effectOffset == audio.playing->size()) audio.playing = nullptr;
    }
}

}
