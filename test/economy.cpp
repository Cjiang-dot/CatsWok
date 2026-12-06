#include "core/game.h"
#include "fixture_content.h"
#include <cstdio>
#include <cstdlib>
#include <fstream>
void require(bool pass, const char *why) {
    if (!pass) {
        std::fprintf(stderr, "%s\n", why);
        std::exit(1);
    }
}
bool cook(Game &game) {
    for (int i = 0; i < 8; ++i)
        if (game.advance(Game::Action::toss))
            return true;
    return false;
}
int main(int argc, char **argv) {
    require(argc == 2, "Missing test directory");
    const auto root = std::filesystem::path(argv[1]);
    Game fresh(root / L"fresh.txt");
    require(cook(fresh) && fresh.coins == 25 && fresh.lastSlot == 0 && fresh.lastReward.base == 10 &&
                fresh.lastReward.bonus == 15,
            "First starter dish is not 10+15");
    require(cook(fresh) && fresh.coins == 35 && fresh.lastReward.bonus == 0,
            "Repeat dish pays first-discovery bonus twice");
    require(fresh.buyStaple(fixture::base("instant-noodles")) && fresh.coins == 15 &&
                !fresh.toggleStaple(fixture::base("rice")),
            "Staple purchase or last-selection protection failed");
    require(fresh.toggleStaple(fixture::base("instant-noodles")), "Purchased staple cannot be selected");
    for (auto mode : {StapleMode::ordered, StapleMode::random, StapleMode::mixed}) {
        fresh.stapleMode = mode;
        for (int i = 0; i < 100; ++i)
            for (int id : fresh.nextStaples().items)
                require(fresh.ownsStaple(id), "A locked staple enters the cooking pool");
    }
    constexpr int base[2][7] = {{10, 12, 15, 14, 16, 22, 28}, {14, 18, 20, 18, 26, 38, 48}};
    for (int r = 0; r < 5; ++r)
        for (int s = 0; s < 7; ++s) {
            Game game(root / L"never-save.txt");
            game.focusedRegion = r;
            game.potStaples.items = {fixture::base("rice"), fixture::base("instant-noodles")};
            game.regionServings.fill(1);
            game.regionServings[r * 7 + s] = 0;
            PortionBag p{};
            p[fixture::food("scallion")] = 24;
            p[fixture::food("egg")] = 1;
            p[fixture::food("greens")] = 1;
            p[fixture::food("ham")] = 1;
            if (r) {
                p[fixture::food("scallion")] = 1;
                for (int k = 0; k < ingredientCount(); ++k)
                    if (taste::regionFor(k) == r) {
                        p[k] = 24;
                        break;
                    }
            }
            game.portions = p;
            const int first = r == 0 ? (s < 5 ? 15 : 25) : (s < 5 ? 20 : 35);
            require(cook(game) && game.lastSlot == r * 7 + s && game.lastReward.base == base[r != 0][s] &&
                        game.lastReward.bonus == first,
                    "One of the 35 slots has wrong base or first reward");
            require(game.coins == base[r != 0][s] + first + addOnFee(p).total(),
                    "Income does not equal its receipt rows");
            const auto snapshot = game.regionFirst[r * 7 + s];
            game.portions = p;
            game.portions[fixture::food("egg")] += 1;
            require(cook(game) && game.lastReward.bonus == 0 && game.regionFirst[r * 7 + s] == snapshot,
                    "Repeat cooking repeats a bonus or overwrites first snapshot");
        }
    for (const auto boundary : std::array<std::pair<int, int>, 11>{{{0, 0},
                                                                    {1, 2},
                                                                    {23, 2},
                                                                    {24, 4},
                                                                    {47, 4},
                                                                    {48, 7},
                                                                    {95, 7},
                                                                    {96, 11},
                                                                    {143, 11},
                                                                    {144, 15},
                                                                    {INT_MAX, 15}}}) {
        PortionBag p{};
        p[fixture::food("chilli")] = boundary.first;
        require(addOnFee(p).volume == boundary.second, "Portion fee boundary is incorrect");
    }
    PortionBag p{};
    p[fixture::food("scallion")] = p[fixture::food("salt")] = 1;
    require(addOnFee(p).quality == 0, "Free scallion is included in paid variety count");
    p[fixture::food("egg")] = 1;
    require(addOnFee(p).quality == 1, "Two paid basic ingredients do not add one coin");
    std::fill(p.begin(), p.end(), INT_MAX);
    require(addOnFee(p).total() == 30, "Extreme portions overflow or exceed surcharge cap");
    for (int pan = 1; pan <= 3; ++pan)
        for (int ms : {2999, 3000, 4499, 4500, 5000}) {
            Game game(root / L"never-save.txt");
            if (pan >= 2)
                fixture::grant(game, "core:wok/cream");
            if (pan == 3)
                fixture::grant(game, "core:wok/aged");
            game.portions[fixture::food("chilli")] = 24;
            game.aromaBank = 12;
            const int tier = std::min(pan, ms < 3000 ? 1 : (ms < 4500 ? 2 : 3));
            require(game.advance(Game::Action::heavyToss, ms) && game.lastReward.heavy == heavyRewardCoins[tier] &&
                        game.lastReward.aroma == 12 && game.aromaBank == 0,
                    "Heavy tier or banked aroma payout is incorrect");
            require(game.coins == game.lastReward.total(), "Heavy receipt differs from awarded balance");
        }
    Game limit(root / L"limit.txt");
    limit.coins = std::numeric_limits<std::int64_t>::max();
    require(cook(limit) && limit.coins == std::numeric_limits<std::int64_t>::max(),
            "Serving overflows maximum balance");
    require(ingredient(fixture::food("salt")).price == 10 && ingredient(fixture::food("egg")).price == 20 &&
                ingredient(fixture::food("hairy-crab")).price == 150 &&
                (*fresh.registry)[fixture::handle("core:wok/cream")].price == 150 &&
                (*fresh.registry)[fixture::handle("p:9567d56f144e/orange-white-cat:character/orange-white-cat")]
                        .price == 420,
            "Existing store prices changed");
    std::puts("All 35 prices, first rewards, immutable snapshots, fee boundaries, pan tiers and overflow passed.");
}
