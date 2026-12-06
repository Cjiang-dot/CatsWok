#include "core/catmesh_runtime.h"
#include "core/plugin_loader.h"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <iostream>
int main() {
    using namespace catmesh;
    std::array<V, 9> v{};
    for (int i = 0; i < 9; ++i)
        v[i] = grid(i);
    for (int i = 0; i < 9; ++i)
        assert((Cell(grid(i)).offset(v) - grid(i)).norm() < 1e-10);
    assert((Cell({-.25, .5}).offset(v) - V{-.15625, .5}).norm() < 1e-10);
    auto b = locate({{0, 0}, {1, 0}, {0, 1}}, {{0, 1, 2}}, {.2, .4});
    assert((b.apply({{0, 0}, {10, 0}, {0, 10}}) - V{2, 4}).norm() < 1e-9);
    Model m;
    m.parts.resize(6);
    m.parts[2].parent = 1;
    m.parts[4].parent = 3;
    m.parts[5].parent = 3;
    split(m, {{"preview_cat", 1}, {"accessory_front", 3}}, Split::automatic);
    assert(m.parts[0].pass == Pass::behind && m.parts[1].pass == Pass::hidden && m.parts[2].pass == Pass::hidden &&
           m.parts[4].pass == Pass::front);
    Bone bone;
    bone.active = true;
    bone.stiffness = 60;
    bone.damping = 3;
    bone.limit = 14;
    bone.drive = 1;
    Motion motion;
    for (int i = 0; i < 10000; ++i) {
        motion.step({bone}, {0, std::sin(i * .1)}, i % 20 ? .033 : 10, i * .033, {0, 1});
        auto s = motion.states[0];
        assert(std::isfinite(s.speed) && std::abs(s.angle) <= 16.1 + 1e-6);
    }
    assert(std::abs(motion.states[0].angle) > 1);
    {
        int count = 0;
        for (auto id : {"core", "orange-white-cat", "blue-cream-cat", "alien-cat", "siamese-cat"})
            for (auto &[path, text] :
                 plugins::packageFiles(plugins::builtinDirectory() / (std::string(id) + ".catplugins")))
                if (std::filesystem::path(path).extension() == ".catmesh") {
                    bool hat = std::filesystem::path(path).stem() == "hat";
                    auto model = parse(text, hat ? Split::automatic : Split::body);
                    for (int i = 0; i < 9; ++i) {
                        auto frame = evaluate(model, grid(i));
                        assert(!frame.order.empty());
                        bool front = false, behind = false;
                        for (int j : frame.order) {
                            assert(!model.parts[j].preview);
                            front |= model.parts[j].pass == Pass::front;
                            behind |= model.parts[j].pass == Pass::behind;
                        }
                        assert(front);
                        if (hat && (path.find("/fish-hood/") != std::string::npos ||
                                    path.find("/shark-hood/") != std::string::npos ||
                                    path.find("/straw-hat/") != std::string::npos ||
                                    path.find("/recovery-cone/") != std::string::npos))
                            assert(behind);
                    }
                    ++count;
                }
        assert(count == 22);
    }
    std::cout << "Mesh pose, passes and springs passed\n";
}
