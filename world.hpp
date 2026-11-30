#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <map>
#include <utility>

namespace strata {

enum class Tile { Air, Moss, Silt, Shale, Reed, Fiber, Panel, Lantern, Amber, Boundary };
inline constexpr std::array<const char*, 10> names{
    "Air", "Moss", "Silt", "Shale", "Reed", "Fiber", "Panel", "Lantern", "Amber", "Boundary"
};
inline constexpr std::array<Tile, 9> hotbar{
    Tile::Moss, Tile::Silt, Tile::Shale, Tile::Reed, Tile::Fiber, Tile::Panel, Tile::Lantern, Tile::Amber, Tile::Air
};
inline constexpr int extent = 4096;
inline constexpr int sky = -32;
inline constexpr int bottom = 144;

struct Controls { int walk = 0; bool jump = false; };
struct Player {
    double x = 0, y = 0, vx = 0, vy = 0;
    double hunger = 100, health = 100;
    bool grounded = false;
};

class World {
public:
    explicit World(std::uint32_t seed);
    int surface(int x) const;
    Tile tile(int x, int y) const;
    void step(Controls input, double dt);
    bool reachable(int x, int y) const;
    bool mine(int x, int y);
    bool place(int x, int y, Tile material);
    bool craft(Tile material);
    bool eat();
    void respawn();
    bool save(const std::filesystem::path& path) const;
    static bool load(const std::filesystem::path& path, World& result);

    std::uint32_t seed;
    Player player;
    double elapsed = 0;
    std::array<int, names.size()> inventory{};

private:
    Tile generated(int x, int y) const;
    void edit(int x, int y, Tile material);
    bool collides(double x, double y) const;
    bool intersects(int x, int y) const;
    std::map<std::pair<int, int>, Tile> edits;
};

bool solid(Tile tile);

}
