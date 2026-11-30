#define SDL_MAIN_HANDLED
#include <SDL.h>
#include "world.hpp"
#include "resources.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <iostream>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <string_view>
#include <vector>

namespace {
using namespace strata;
constexpr int width = 960, height = 600, pixels = 26;
constexpr int slotWidth = 44, slotCount = static_cast<int>(hotbar.size());
constexpr int hotbarLeft = (width - slotCount * slotWidth) / 2;
struct Color { int r, g, b; };
struct Torch { int x, y; };
enum class Screen { Title, Worlds, Create, Game };

void rect(SDL_Renderer* renderer, int x, int y, int w, int h, Color color) {
    SDL_SetRenderDrawColor(renderer, color.r, color.g, color.b, 255);
    const SDL_Rect box{x, y, w, h};
    SDL_RenderFillRect(renderer, &box);
}

Color light(Color base, double amount) {
    return {static_cast<int>(base.r * amount), static_cast<int>(base.g * amount),
            static_cast<int>(base.b * amount)};
}

void drawTile(SDL_Renderer* r, const Art& art, Tile tile, int x, int y, int size, double brightness) {
    static_assert(static_cast<int>(Tile::Boundary) == Art::Boundary);
    art.draw(r, static_cast<Art::Picture>(tile), {x, y, size, size}, brightness);
}

Audio::Effect tileSound(Tile tile) {
    switch (tile) {
        case Tile::Moss:
        case Tile::Reed: return Audio::Grass;
        case Tile::Silt:
        case Tile::Fiber:
        case Tile::Panel: return Audio::Dirt;
        default: return Audio::Stone;
    }
}

void drawMeter(SDL_Renderer* r, const Art& art, int x, double percent,
               Art::Picture empty, Art::Picture half, Art::Picture full) {
    const int units = static_cast<int>(std::ceil(percent / 5));
    for (int i = 0; i < 10; ++i) {
        const int fill = units - i * 2;
        art.draw(r, fill >= 2 ? full : fill == 1 ? half : empty,
                 {x + i * 27, height - 117, 18, 21});
    }
}

void digit(SDL_Renderer* r, int x, int y, int value, int scale = 2) {
    constexpr std::array<unsigned, 10> masks{0x7b6f, 0x2492, 0x73e7, 0x73cf, 0x5bc9,
                                             0x79cf, 0x79ef, 0x7249, 0x7bef, 0x7bcf};
    for (int row = 0; row < 5; ++row)
        for (int col = 0; col < 3; ++col)
            if ((masks[value] >> (14 - row * 3 - col)) & 1u)
                rect(r, x + col * scale, y + row * scale, scale, scale, {239, 230, 201});
}

int screenX(double camera, double x) { return static_cast<int>(std::round((x - camera) * pixels)); }
int screenY(double camera, double y) { return static_cast<int>(std::round((y - camera) * pixels)); }

void draw(SDL_Renderer* r, const Art& art, const World& world, double cx, double cy, int mouseX, int mouseY, int selected) {
    const double sun = 0.5 + 0.5 * std::cos(world.elapsed * 6.28318530718 / 180 - 0.7);
    art.draw(r, Art::Overworld, {0, 0, width, height}, 0.35 + 0.65 * sun);

    const int left = static_cast<int>(std::floor(cx)), top = static_cast<int>(std::floor(cy));
    const int right = left + width / pixels + 2, lower = top + height / pixels + 2;
    for (int col = 0; col < width; col += 3) {
        const int tileX = static_cast<int>(std::floor(cx * 0.42 + col / 19.0 + 90));
        const int ridge = screenY(cy, 12 + world.surface(tileX) * 0.55);
        if (ridge < height) rect(r, col, std::max(0, ridge), 3, height - std::max(0, ridge),
                                 light({110, 122, 141}, 0.5 + sun * 0.4));
    }

    std::vector<Torch> torches;
    for (int y = top - 6; y < lower + 6; ++y)
        for (int x = left - 6; x < right + 6; ++x)
            if (world.tile(x, y) == Tile::Lantern) torches.push_back({x, y});

    for (int x = left; x < right; ++x) {
        const int surface = world.surface(x);
        for (int y = top; y < lower; ++y) {
            const auto tile = world.tile(x, y);
            const int sx = screenX(cx, x), sy = screenY(cy, y);
            double amount = std::clamp(0.45 + sun * 0.55 - std::max(0, y - surface) * 0.073, 0.15, 1.0);
            for (const auto& torch : torches) {
                if (std::abs(x - torch.x) < 7 && std::abs(y - torch.y) < 7)
                    amount = std::max(amount, 1.0 - std::hypot(x - torch.x, y - torch.y) * 0.15);
            }
            if (y >= surface)
                rect(r, sx, sy, pixels, pixels, light({68, 61, 79}, 0.37 + amount * 0.45));
            drawTile(r, art, tile, sx, sy, pixels, amount);
        }
    }

    const int px = screenX(cx, world.player.x), py = screenY(cy, world.player.y);
    const auto player = mouseX < px ? Art::PlayerLeft : Art::PlayerRight;
    art.draw(r, player, {px - 13, py - 42, 26, 42});

    const int tx = static_cast<int>(std::floor(cx + mouseX / static_cast<double>(pixels)));
    const int ty = static_cast<int>(std::floor(cy + mouseY / static_cast<double>(pixels)));
    if (world.reachable(tx, ty)) {
        const SDL_Rect box{screenX(cx, tx), screenY(cy, ty), pixels, pixels};
        SDL_SetRenderDrawColor(r, 255, 233, 182, 255);
        SDL_RenderDrawRect(r, &box);
    }

    drawMeter(r, art, 33, world.player.health, Art::HealthEmpty, Art::HealthHalf, Art::Health);
    drawMeter(r, art, width / 2 + 8, world.player.hunger, Art::HungerEmpty, Art::HungerHalf, Art::Hunger);
    for (int i = 0; i < slotCount; ++i) {
        const int x = hotbarLeft + i * slotWidth, y = height - 56;
        rect(r, x, y, 42, 42, i == selected ? Color{224, 180, 103} : Color{74, 72, 89});
        rect(r, x + 2, y + 2, 38, 38, {38, 41, 54});
        drawTile(r, art, hotbar[i], x + 9, y + 4, 21, 1.0);
        digit(r, x + 4, y + 28, i + 1);
        if (hotbar[i] == Tile::Air) continue;
        const auto count = std::to_string(world.inventory[static_cast<int>(hotbar[i])]);
        for (std::size_t j = 0; j < count.size(); ++j)
            digit(r, x + 39 - 7 * static_cast<int>(count.size() - j), y + 28, count[j] - '0');
    }
    SDL_RenderPresent(r);
}

std::optional<std::filesystem::path> savePath() {
    char* dir = SDL_GetPrefPath("StrataSandbox", "Strata");
    if (!dir) return std::nullopt;
    const auto path = std::filesystem::path(reinterpret_cast<const char8_t*>(dir)) / "world.strata";
    SDL_free(dir);
    return path;
}

void showControls(SDL_Window* window) {
    SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION, "Megacraft C++ controls",
        "A/D or arrows: move\nW or Space: jump\nLeft click: mine\nRight click: place\n"
        "1-9 or wheel: select tile\nC: craft panels (2 reeds)\nV: craft lanterns (fiber + amber)\n"
        "F: eat a reed\nM: mute audio\nP or Esc: pause\nF5: save\nF9: load\nR: respawn after death", window);
}

int run(std::optional<std::uint32_t> seed, bool smoke) {
    auto window = std::unique_ptr<SDL_Window, decltype(&SDL_DestroyWindow)>(
        SDL_CreateWindow("Strata", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, width, height,
                         SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI), SDL_DestroyWindow);
    if (!window) { std::cerr << SDL_GetError() << '\n'; return 1; }
    auto renderer = std::unique_ptr<SDL_Renderer, decltype(&SDL_DestroyRenderer)>(
        SDL_CreateRenderer(window.get(), -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC), SDL_DestroyRenderer);
    if (!renderer) renderer.reset(SDL_CreateRenderer(window.get(), -1, SDL_RENDERER_SOFTWARE));
    if (!renderer) { std::cerr << SDL_GetError() << '\n'; return 1; }
    if (SDL_RenderSetLogicalSize(renderer.get(), width, height) != 0) {
        std::cerr << SDL_GetError() << '\n';
        return 1;
    }

    const auto base = std::unique_ptr<char, decltype(&SDL_free)>(SDL_GetBasePath(), SDL_free);
    const auto directory = std::string(base ? base.get() : "") + "assets/";
    Art art;
    if (!art.load(renderer.get(), directory)) return 1;
    Audio audio;
    const bool soundAvailable = SDL_InitSubSystem(SDL_INIT_AUDIO) == 0 && audio.open(directory);
    if (!soundAvailable) {
        if (smoke) return 1;
        std::cerr << "Audio unavailable: " << SDL_GetError() << '\n';
    }

    World world(seed.value_or(187359u));
    const auto path = smoke ? std::nullopt : savePath();
    std::string status;
    bool savedWorld = false;
    if (!seed && path) {
        std::error_code error;
        if (std::filesystem::exists(*path, error)) {
            savedWorld = World::load(*path, world);
            if (!savedWorld) status = "Could not load save";
        }
    }

    int selected = 0, frames = 0;
    auto screen = smoke || seed ? Screen::Game : Screen::Title;
    bool running = true, paused = false, jump = false;
    std::string seedEntry;
    bool editingSeed = false;
    const auto parseWorldSeed = [&]() -> std::optional<std::uint32_t> {
        std::uint32_t value = 0;
        const auto result = std::from_chars(seedEntry.data(), seedEntry.data() + seedEntry.size(), value);
        if (result.ec != std::errc{} || result.ptr != seedEntry.data() + seedEntry.size()) return std::nullopt;
        return value;
    };
    const auto stopEditingSeed = [&]() {
        editingSeed = false;
        SDL_StopTextInput();
    };
    const auto showCreate = [&]() {
        seedEntry = std::to_string(static_cast<std::uint32_t>(std::random_device{}()));
        status.clear();
        screen = Screen::Create;
    };
    const auto openWorld = [&](bool existing) {
        if (existing) {
            if (!path || !World::load(*path, world)) {
                status = "Could not load save";
                return;
            }
        } else {
            const auto value = parseWorldSeed();
            if (!value) {
                status = "Seed must be between 0 and 4294967295";
                return;
            }
            stopEditingSeed();
            world = World(*value);
        }
        status.clear();
        screen = Screen::Game;
    };
    auto last = SDL_GetPerformanceCounter();
    double accumulator = 0;
    constexpr double tick = 1.0 / 120.0;
    while (running) {
        const auto frameStart = SDL_GetTicks64();
        double cx = world.player.x - width / (2.0 * pixels);
        double cy = world.player.y - height / (2.0 * pixels);
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT) running = false;
            if (event.type == SDL_TEXTINPUT && editingSeed) {
                for (const char digit : std::string_view(event.text.text))
                    if (seedEntry.size() < 10 && digit >= '0' && digit <= '9') seedEntry += digit;
                continue;
            }
            if (event.type == SDL_KEYDOWN && !event.key.repeat) {
                const auto key = event.key.keysym.sym;
                if (screen != Screen::Game) {
                    if (key == SDLK_BACKSPACE && editingSeed && !seedEntry.empty()) seedEntry.pop_back();
                    if (key == SDLK_RETURN || key == SDLK_KP_ENTER) {
                        if (screen == Screen::Title) screen = Screen::Worlds;
                        else if (screen == Screen::Create) {
                            if (editingSeed) stopEditingSeed();
                            else openWorld(false);
                        } else if (savedWorld) openWorld(true);
                        else showCreate();
                    }
                    if (key == SDLK_F1) showControls(window.get());
                    if (key == SDLK_m) audio.toggleMute();
                    if (key == SDLK_ESCAPE) {
                        if (screen == Screen::Create) {
                            stopEditingSeed();
                            status.clear();
                            screen = Screen::Worlds;
                        } else if (screen == Screen::Worlds) screen = Screen::Title;
                        else running = false;
                    }
                    continue;
                }
                if (key >= SDLK_1 && key <= SDLK_9) selected = key - SDLK_1;
                if (key == SDLK_ESCAPE || key == SDLK_p) paused = !paused;
                if ((key == SDLK_SPACE || key == SDLK_w) && !paused) jump = true;
                if (key == SDLK_m) audio.toggleMute();
                if ((key == SDLK_c || key == SDLK_v) && !paused) {
                    const bool panel = key == SDLK_c;
                    if (world.craft(panel ? Tile::Panel : Tile::Lantern)) {
                        status = panel ? "Made 4 panels" : "Made 2 lanterns";
                        audio.play(Audio::Craft);
                    } else {
                        status = panel ? "Panels need 2 reeds" : "Lanterns need fiber and amber";
                    }
                }
                if (key == SDLK_f && !paused) {
                    if (world.eat()) {
                        status = "Ate a reed";
                        audio.play(Audio::Eat);
                    } else {
                        status = "Eating needs a reed and room on the hunger meter";
                    }
                }
                if (key == SDLK_r && world.player.health <= 0) world.respawn();
                if (key == SDLK_F5) status = path && world.save(*path) ? "Saved" : "Save failed";
                if (key == SDLK_F9) {
                    status = path && World::load(*path, world) ? "Loaded" : "Load failed";
                    cx = world.player.x - width / (2.0 * pixels);
                    cy = world.player.y - height / (2.0 * pixels);
                }
                if (key == SDLK_F1) showControls(window.get());
            }
            if (screen != Screen::Game) {
                if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT) {
                    const SDL_Point pointer{event.button.x, event.button.y};
                    if (screen == Screen::Title) {
                        constexpr SDL_Rect play{366, 228, 215, 61};
                        constexpr SDL_Rect settings{373, 305, 214, 59};
                        constexpr SDL_Rect quit{23, 522, 160, 43};
                        if (SDL_PointInRect(&pointer, &play)) screen = Screen::Worlds;
                        else if (SDL_PointInRect(&pointer, &settings)) showControls(window.get());
                        else if (SDL_PointInRect(&pointer, &quit)) running = false;
                    } else if (screen == Screen::Worlds) {
                        constexpr SDL_Rect create{138, 512, 214, 58};
                        constexpr SDL_Rect load{405, 512, 215, 58};
                        constexpr SDL_Rect back{671, 512, 150, 58};
                        if (SDL_PointInRect(&pointer, &create)) showCreate();
                        else if (savedWorld && SDL_PointInRect(&pointer, &load)) openWorld(true);
                        else if (SDL_PointInRect(&pointer, &back)) screen = Screen::Title;
                    } else {
                        constexpr SDL_Rect seedField{366, 351, 228, 65};
                        constexpr SDL_Rect go{373, 461, 214, 60};
                        if (SDL_PointInRect(&pointer, &seedField)) {
                            if (!editingSeed) seedEntry.clear();
                            editingSeed = true;
                            SDL_StartTextInput();
                        } else if (SDL_PointInRect(&pointer, &go)) openWorld(false);
                        else stopEditingSeed();
                    }
                }
                continue;
            }
            if (event.type == SDL_MOUSEWHEEL) {
                const int dy = event.wheel.direction == SDL_MOUSEWHEEL_FLIPPED ? -event.wheel.y : event.wheel.y;
                selected = (selected + slotCount - dy % slotCount) % slotCount;
            }
            if (event.type == SDL_MOUSEBUTTONDOWN && !paused) {
                const int mx = event.button.x, my = event.button.y;
                if (mx < 0 || mx >= width || my < 0 || my >= height) continue;
                if (my >= height - 56 && my < height - 14 && mx >= hotbarLeft && mx < hotbarLeft + slotWidth * slotCount) {
                    if (event.button.button == SDL_BUTTON_LEFT) selected = (mx - hotbarLeft) / slotWidth;
                    continue;
                }
                const int x = static_cast<int>(std::floor(cx + event.button.x / static_cast<double>(pixels)));
                const int y = static_cast<int>(std::floor(cy + event.button.y / static_cast<double>(pixels)));
                if (event.button.button == SDL_BUTTON_LEFT) {
                    const Tile material = world.tile(x, y);
                    if (world.mine(x, y)) audio.play(tileSound(material));
                }
                if (event.button.button == SDL_BUTTON_RIGHT && world.place(x, y, hotbar[selected]))
                    audio.play(tileSound(hotbar[selected]));
            }
        }
        const auto now = SDL_GetPerformanceCounter();
        accumulator += std::min(0.1, (now - last) / static_cast<double>(SDL_GetPerformanceFrequency()));
        last = now;
        const auto* keys = SDL_GetKeyboardState(nullptr);
        const int walk = (keys[SDL_SCANCODE_D] || keys[SDL_SCANCODE_RIGHT])
                       - (keys[SDL_SCANCODE_A] || keys[SDL_SCANCODE_LEFT]);
        while (accumulator >= tick) {
            if (!paused && screen == Screen::Game) world.step({walk, jump}, tick);
            jump = false;
            accumulator -= tick;
        }
        int rawX, rawY;
        SDL_GetMouseState(&rawX, &rawY);
        float mx, my;
        SDL_RenderWindowToLogical(renderer.get(), rawX, rawY, &mx, &my);
        cx = world.player.x - width / (2.0 * pixels);
        cy = world.player.y - height / (2.0 * pixels);
        if (screen != Screen::Game) {
            const auto picture = screen == Screen::Title ? Art::TitleScreen :
                screen == Screen::Worlds ? Art::WorldSelection : Art::WorldCreate;
            art.draw(renderer.get(), picture, {0, 0, width, height});
            if (screen == Screen::Create) {
                int x = 384;
                for (const char number : seedEntry) {
                    digit(renderer.get(), x, 371, number - '0', 5);
                    x += 20;
                }
                if (editingSeed) rect(renderer.get(), x, 369, 2, 30, {230, 220, 186});
            }
            if (screen == Screen::Worlds && savedWorld) {
                const SDL_Rect load{405, 512, 215, 58};
                SDL_SetRenderDrawColor(renderer.get(), 231, 214, 174, 255);
                SDL_RenderDrawRect(renderer.get(), &load);
            }
            SDL_RenderPresent(renderer.get());
        } else {
            draw(renderer.get(), art, world, cx, cy, static_cast<int>(mx), static_cast<int>(my), selected);
        }
        const auto material = static_cast<int>(hotbar[selected]);
        const auto title = std::string("Strata  |  ") + names[material] + " x" + std::to_string(world.inventory[material])
            + "  |  " + (world.player.health <= 0 ? "R to respawn" : paused ? "Paused" : "F1 controls")
            + (status.empty() ? "" : "  |  " + status);
        const auto menuTitle = std::string("Megacraft C++") + (status.empty() ? "" : "  |  " + status);
        SDL_SetWindowTitle(window.get(), screen == Screen::Game ? title.c_str() : menuTitle.c_str());
        if (smoke && ++frames >= 3) running = false;
        const auto frameTime = SDL_GetTicks64() - frameStart;
        if (!smoke && frameTime < 16) SDL_Delay(static_cast<Uint32>(16 - frameTime));
    }
    return 0;
}
}

int main(int argc, char** argv) {
    std::optional<std::uint32_t> seed;
    bool smoke = false;
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg(argv[i]);
        if (arg == "--smoke-test") smoke = true;
        else if (arg == "--seed" && i + 1 < argc) {
            const std::string_view number(argv[++i]);
            std::uint32_t value;
            const auto result = std::from_chars(number.data(), number.data() + number.size(), value);
            if (result.ec != std::errc{} || result.ptr != number.data() + number.size()) {
                std::cerr << "Seed must be an unsigned 32-bit integer.\n";
                return 2;
            }
            seed = value;
        } else if (arg == "--help") {
            std::cout << "Usage: strata [--seed NUMBER] [--smoke-test]\n";
            return 0;
        } else {
            std::cerr << "Usage: strata [--seed NUMBER] [--smoke-test]\n";
            return 2;
        }
    }
    SDL_SetMainReady();
    if (SDL_Init(SDL_INIT_VIDEO) != 0) { std::cerr << SDL_GetError() << '\n'; return 1; }
    const int result = run(seed, smoke);
    SDL_Quit();
    return result;
}
