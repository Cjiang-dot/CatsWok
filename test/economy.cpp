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
    for (auto mode : {StapleMode::ordered, StapleMode::random}) {
        fresh.stapleMode = mode;
        for (int i = 0; i < 100; ++i)
            for (int id : fresh.nextStaples().items)
                require(fresh.ownsStaple(id), "A locked staple enters the cooking pool");
    }
    // Every one of the 37 slots keeps a price and a first-discovery bonus.
    constexpr int basic[7] = {10, 12, 15, 14, 16, 22, 28}, flavor[7] = {14, 18, 20, 18, 26, 38, 48};
    require(taste::count == 37 && taste::stallSlots[0] == 15 && taste::stallSlots[1] == 8 &&
                taste::stallSlots[2] == 7 && taste::stallSlots[3] == 7,
            "The cookbook is not 15 + 8 + 7 + 7 slots");
    require(taste::stallGoal[0] == 14 && taste::stallGoal[1] == 8 && taste::stallGoal[2] == 7 &&
                taste::stallGoal[3] == 7,
            "A stall threshold changed");
    for (int id = 0; id < taste::count; ++id) {
        const bool starter = taste::starterHalf(id);
        const int k = taste::priceSlot(id);
        require(taste::base(id) == (starter ? basic[k] : flavor[k]) && taste::base(id) > 0,
                "A slot lost its base price");
        require(taste::bonus(id) == (starter ? (k < 5 ? 15 : 25) : (k < 5 ? 20 : 35)),
                "A slot lost its first-discovery bonus");
    }
    // The starter stall still pays 14 + 15 for its first garden fried rice, and repeats pay no bonus.
    {
        Game game(root / L"never-save.txt");
        game.potStaples.items = {fixture::base("rice")};
        game.dishServings.fill(1);
        game.dishServings[3] = 0;
        PortionBag greens{};
        greens[fixture::food("greens")] = 1;
        game.portions = greens;
        require(cook(game) && game.lastSlot == 3 && game.lastReward.base == 14 && game.lastReward.bonus == 15,
                "The starter stall's vegetable slot changed price or bonus");
        const auto snapshot = game.dishFirst[3];
        game.portions = greens;
        game.portions[fixture::food("egg")] += 1;
        require(cook(game) && game.lastReward.bonus == 0 && game.dishFirst[3] == snapshot,
                "Repeat cooking repeats a bonus or overwrites first snapshot");
    }
    // The extra pan-fried dumpling slot never counts toward the stir-fry stall's 14/14.
    {
        std::array<int, taste::count> records{};
        for (int s = 0; s < 7; ++s)
            records[taste::dishAt(0, s)] = records[taste::dishAt(0, 7 + s)] = 1;
        require(taste::completed(records, 0) == 14, "The stir-fry threshold counts the extra slot");
        records[taste::dishAt(0, 14)] = 1;
        require(taste::completed(records, 0) == 14, "The extra slot moved the stir-fry threshold");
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
        PortionBag bag{};
        bag[fixture::food("chilli")] = boundary.first;
        require(addOnFee(bag).volume == boundary.second, "Portion fee boundary is incorrect");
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
    std::puts("All 37 prices, first rewards, immutable snapshots, fee boundaries, pan tiers and overflow passed.");
}
