#pragma once

#include <SDL.h>

#include <array>
#include <cstddef>
#include <memory>
#include <string>
#include <vector>

namespace strata {

struct TextureDeleter {
    void operator()(SDL_Texture* texture) const { SDL_DestroyTexture(texture); }
};

class Art {
public:
    enum Picture { Air, Moss, Silt, Shale, Reed, Fiber, Panel, Lantern, Amber, Boundary,
                   Overworld, PlayerLeft, PlayerRight, Health, Hunger, HealthEmpty, HealthHalf, HungerEmpty, HungerHalf, TitleScreen, WorldSelection, WorldCreate, Count };

    bool load(SDL_Renderer* renderer, const std::string& directory);
    void draw(SDL_Renderer* renderer, Picture picture, const SDL_Rect& destination,
              double brightness = 1.0) const;

private:
    std::array<std::unique_ptr<SDL_Texture, TextureDeleter>, Count> pictures;
};

class Audio {
public:
    enum Effect { Grass, Dirt, Stone, Eat, Craft };
    Audio() = default;
    ~Audio();
    Audio(const Audio&) = delete;
    Audio& operator=(const Audio&) = delete;

    bool open(const std::string& directory);
    void play(Effect effect);
    void toggleMute();

private:
    static void SDLCALL mix(void* userdata, Uint8* stream, int length);

    SDL_AudioDeviceID device = 0;
    std::array<std::vector<Uint8>, 5> effects;
    std::vector<Uint8> music;
    const std::vector<Uint8>* playing = nullptr;
    std::size_t musicOffset = 0, effectOffset = 0;
    bool muted = false;
};

}
