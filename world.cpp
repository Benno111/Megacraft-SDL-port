#include "world.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <limits>
#include <locale>
#include <string>

namespace strata {
namespace {
constexpr double halfWidth = 0.32, height = 1.58;
constexpr int stockLimit = 9999;
int index(Tile tile) { return static_cast<int>(tile); }
bool inside(int x, int y) { return x > -extent && x < extent && y >= sky && y < bottom; }

double sample(std::uint32_t seed, int x, int y) {
    auto n = seed ^ (static_cast<std::uint32_t>(x) * 0x9e3779b9u)
                  ^ (static_cast<std::uint32_t>(y) * 0x85ebca6bu);
    n = (n ^ (n >> 16)) * 0x7feb352du;
    n = (n ^ (n >> 15)) * 0x846ca68bu;
    return (n ^ (n >> 16)) / 4294967295.0;
}

double noise(std::uint32_t seed, double x, double y) {
    const auto ix = static_cast<int>(std::floor(x)), iy = static_cast<int>(std::floor(y));
    const auto smooth = [](double f) { return f * f * (3 - 2 * f); };
    const double u = smooth(x - ix), v = smooth(y - iy);
    return std::lerp(std::lerp(sample(seed, ix, iy), sample(seed, ix + 1, iy), u),
                     std::lerp(sample(seed, ix, iy + 1), sample(seed, ix + 1, iy + 1), u), v);
}
}

bool solid(Tile tile) {
    return tile != Tile::Air && tile != Tile::Reed && tile != Tile::Fiber && tile != Tile::Lantern;
}

World::World(std::uint32_t initialSeed) : seed(initialSeed) {
    inventory[index(Tile::Lantern)] = 3;
    respawn();
}

int World::surface(int x) const {
    return 12 + static_cast<int>(21 * noise(seed, x / 47.0, 0) +
                                    7 * noise(seed + 17u, x / 11.0, 0));
}

Tile World::generated(int x, int y) const {
    if (y < sky) return Tile::Air;
    if (!inside(x, y)) return Tile::Boundary;
    const int depth = y - surface(x);
    if (depth < 0) {
        if (depth == -1 && sample(seed, x, 1) > 0.77) return Tile::Reed;
        if (depth == -2 && sample(seed, x, 1) > 0.95) return Tile::Fiber;
        return Tile::Air;
    }
    if (depth == 0) return Tile::Moss;
    if (depth > 5 && noise(seed + 40u, x / 10.0, y / 7.0) > 0.68) return Tile::Air;
    if (depth < 5) return Tile::Silt;
    return depth > 9 && sample(seed, x, y) > 0.965 ? Tile::Amber : Tile::Shale;
}

Tile World::tile(int x, int y) const {
    const auto found = edits.find({x, y});
    return found == edits.end() ? generated(x, y) : found->second;
}

void World::edit(int x, int y, Tile material) {
    if (material == generated(x, y)) edits.erase({x, y});
    else edits[{x, y}] = material;
}

bool World::collides(double x, double y) const {
    if (y - height < sky) return true;
    for (int row = static_cast<int>(std::floor(y - height)); row < std::ceil(y); ++row) {
        for (int col = static_cast<int>(std::floor(x - halfWidth)); col < std::ceil(x + halfWidth); ++col) {
            if (solid(tile(col, row))) return true;
        }
    }
    return false;
}

bool World::intersects(int x, int y) const {
    return player.x + halfWidth > x && player.x - halfWidth < x + 1 &&
           player.y > y && player.y - height < y + 1;
}

void World::step(Controls input, double dt) {
    if (!std::isfinite(dt) || dt <= 0 || player.health <= 0) return;
    dt = std::min(dt, 1.0 / 60.0);
    elapsed = std::fmod(elapsed + dt, 180.0);
    player.vx = std::lerp(player.vx, std::clamp(input.walk, -1, 1) * 5.4, dt * 17);
    if (input.jump && player.grounded) player.vy = -10;
    player.vy = std::min(19.0, player.vy + 26 * dt);

    const double nextX = player.x + player.vx * dt;
    if (!collides(nextX, player.y)) player.x = nextX;
    else player.vx = 0;

    const double nextY = player.y + player.vy * dt;
    player.grounded = false;
    if (!collides(player.x, nextY)) player.y = nextY;
    else {
        double free = player.y, blocked = nextY;
        for (int i = 0; i < 14; ++i) {
            const double middle = (free + blocked) / 2;
            if (collides(player.x, middle)) blocked = middle;
            else free = middle;
        }
        player.y = free;
        player.grounded = player.vy > 0;
        if (player.vy > 13) player.health = std::max(0.0, player.health - (player.vy - 13) * 3);
        player.vy = 0;
    }
    player.hunger = std::max(0.0, player.hunger - dt * (0.12 + 0.11 * static_cast<int>(input.walk != 0)));
    if (player.hunger == 0) player.health = std::max(0.0, player.health - dt * 2);
    if (player.hunger > 75) player.health = std::min(100.0, player.health + dt);
}

bool World::reachable(int x, int y) const {
    if (player.health <= 0 || !inside(x, y)) return false;
    const double dx = x + 0.5 - player.x, dy = y + 0.5 - (player.y - 1);
    if (dx * dx + dy * dy > 25) return false;
    // Sample the open segment so intervening walls block tool use.
    for (int i = 1; i < 50; ++i) {
        const double t = i / 50.0;
        const int col = static_cast<int>(std::floor(player.x + dx * t));
        const int row = static_cast<int>(std::floor(player.y - 1 + dy * t));
        if (col == x && row == y) break;
        if (solid(tile(col, row))) return false;
    }
    return true;
}

bool World::mine(int x, int y) {
    if (!reachable(x, y)) return false;
    const Tile material = tile(x, y);
    if (material == Tile::Air || material == Tile::Boundary || inventory[index(material)] >= stockLimit) return false;
    edit(x, y, Tile::Air);
    ++inventory[index(material)];
    return true;
}

bool World::place(int x, int y, Tile material) {
    if (material <= Tile::Air || material >= Tile::Boundary || inventory[index(material)] <= 0 ||
        !reachable(x, y) || tile(x, y) != Tile::Air || intersects(x, y)) return false;
    if (tile(x - 1, y) == Tile::Air && tile(x + 1, y) == Tile::Air &&
        tile(x, y - 1) == Tile::Air && tile(x, y + 1) == Tile::Air) return false;
    edit(x, y, material);
    --inventory[index(material)];
    return true;
}

bool World::craft(Tile material) {
    if (player.health <= 0) return false;
    if (material == Tile::Panel && inventory[index(Tile::Reed)] >= 2 && inventory[index(material)] <= stockLimit - 4) {
        inventory[index(Tile::Reed)] -= 2;
        inventory[index(material)] += 4;
        return true;
    }
    if (material == Tile::Lantern && inventory[index(Tile::Fiber)] >= 1 &&
        inventory[index(Tile::Amber)] >= 1 && inventory[index(material)] <= stockLimit - 2) {
        --inventory[index(Tile::Fiber)];
        --inventory[index(Tile::Amber)];
        inventory[index(material)] += 2;
        return true;
    }
    return false;
}

bool World::eat() {
    if (player.health <= 0 || inventory[index(Tile::Reed)] == 0 || player.hunger >= 100) return false;
    --inventory[index(Tile::Reed)];
    player.hunger = std::min(100.0, player.hunger + 17);
    return true;
}

void World::respawn() {
    player = Player{};
    player.x = 0.5;
    for (int y = surface(0); y >= sky + 2; --y) {
        if (!collides(player.x, y)) {
            player.y = y;
            return;
        }
    }
    // A column built up to the ceiling can be cleared for a usable spawn.
    edit(0, sky, Tile::Air);
    edit(0, sky + 1, Tile::Air);
    player.y = sky + 2;
}

bool World::save(const std::filesystem::path& path) const {
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    std::filesystem::path staging;
    std::error_code error;
    for (int attempt = 0; attempt < 32; ++attempt) {
        staging = path;
        staging += ".tmp-" + std::to_string(stamp) + "-" + std::to_string(attempt);
        if (std::filesystem::create_directory(staging, error)) break;
        if (error) return false;
        staging.clear();
    }
    if (staging.empty()) return false;
    const auto pending = staging / "world";
    std::ofstream file(pending, std::ios::trunc);
    if (!file) {
        std::filesystem::remove(staging, error);
        return false;
    }
    file.imbue(std::locale::classic());
    file << "STRATA 1\n" << std::setprecision(std::numeric_limits<double>::max_digits10)
         << seed << ' ' << elapsed << ' ' << player.x << ' ' << player.y << ' '
         << player.health << ' ' << player.hunger << '\n';
    for (int count : inventory) file << count << ' ';
    file << '\n' << edits.size() << '\n';
    for (const auto& [pos, material] : edits) file << pos.first << ' ' << pos.second << ' ' << index(material) << '\n';
    file.close();
    if (file) std::filesystem::rename(pending, path, error);
    const bool saved = file && !error;
    if (!saved) std::filesystem::remove(pending, error);
    std::filesystem::remove(staging, error);
    return saved;
}

bool World::load(const std::filesystem::path& path, World& result) {
    std::ifstream file(path);
    file.imbue(std::locale::classic());
    std::string magic;
    int version;
    std::int64_t seedValue;
    if (!(file >> magic >> version >> seedValue) || magic != "STRATA" || version != 1 ||
        seedValue < 0 || seedValue > std::numeric_limits<std::uint32_t>::max()) return false;
    World next(static_cast<std::uint32_t>(seedValue));
    auto& p = next.player;
    if (!(file >> next.elapsed >> p.x >> p.y >> p.health >> p.hunger)) return false;
    const auto within = [](double n, double min, double max) { return n >= min && n <= max; };
    if (!within(next.elapsed, 0, 180) || !within(p.x, -extent + 1, extent) ||
        !within(p.y, sky, bottom) || !within(p.health, 0, 100) || !within(p.hunger, 0, 100)) return false;
    for (int& count : next.inventory) {
        if (!(file >> count) || count < 0 || count > stockLimit) return false;
    }
    if (next.inventory.front() != 0 || next.inventory.back() != 0) return false;
    std::size_t count;
    if (!(file >> count) || count > (2 * extent - 1) * (bottom - sky)) return false;
    for (std::size_t i = 0; i < count; ++i) {
        int x, y, material;
        if (!(file >> x >> y >> material) || !inside(x, y) || material < 0 || material >= index(Tile::Boundary) ||
            !next.edits.emplace(std::make_pair(x, y), static_cast<Tile>(material)).second) return false;
    }
    file >> std::ws;
    if (!file.eof() || next.collides(p.x, p.y)) return false;
    result = std::move(next);
    return true;
}

}
