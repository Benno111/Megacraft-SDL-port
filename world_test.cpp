#include "world.hpp"

#include <cmath>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string_view>

namespace {
void check(bool value, std::string_view message) {
    if (!value) throw std::runtime_error(std::string(message));
}
}

int main() {
    using namespace strata;
    const auto path = std::filesystem::current_path() / "world-test.strata";
    try {
        World world(187359), same(world.seed);
        for (int x = -90; x <= 90; ++x)
            for (int y = 10; y <= 50; ++y)
                check(world.tile(x, y) == same.tile(x, y), "generation differs for the same seed");
        const int surface = world.surface(0);
        const auto count = [&world](Tile tile) -> int& { return world.inventory[static_cast<int>(tile)]; };
        world.step({}, 1.0 / 120.0);
        check(world.player.grounded, "spawn did not land");
        world.step({0, true}, 1.0 / 120.0);
        check(world.player.y < surface, "jump did not ascend");
        for (int i = 0; i < 120; ++i) world.step({}, 1.0 / 120.0);
        check(world.player.grounded && std::abs(world.player.y - surface) < 0.001, "landing crossed the terrain");
        check(!world.mine(0, surface + 2), "mined through the surface");
        check(world.mine(0, surface) && count(Tile::Moss) == 1, "mining failed");
        check(world.place(0, surface, Tile::Moss) && count(Tile::Moss) == 0, "placement failed");
        check(!world.place(0, surface - 1, Tile::Lantern), "placed inside player");
        check(world.mine(0, surface), "mining again failed");
        count(Tile::Reed) = 3;
        check(world.craft(Tile::Panel) && count(Tile::Panel) == 4 && count(Tile::Reed) == 1, "crafting failed");
        check(!world.craft(Tile::Panel) && count(Tile::Reed) == 1, "failed craft consumed ingredients");
        world.player.hunger = 60;
        check(world.eat() && count(Tile::Reed) == 0 && world.player.hunger == 77, "eating failed");
        check(world.save(path) && world.save(path), "save or overwrite failed");

        World restored(1234);
        check(World::load(path, restored), "load failed");
        check(restored.seed == world.seed && restored.elapsed == world.elapsed &&
              restored.player.y == world.player.y && restored.player.hunger == world.player.hunger &&
              restored.inventory == world.inventory && restored.tile(0, surface) == Tile::Air, "save round trip changed state");
        std::ofstream(path, std::ios::app) << "garbage";
        check(!World::load(path, restored) && restored.seed == world.seed, "invalid save replaced current state");
        std::filesystem::remove(path);
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        std::error_code ignored;
        std::filesystem::remove(path, ignored);
        return 1;
    }
}
