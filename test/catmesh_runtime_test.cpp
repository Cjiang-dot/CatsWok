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
    {
        // The tail chain has to leave the rest pose alone and then actually swing. Anything
        // upstream of the tail must stay put, so a shared body vertex is checked too.
        std::string text;
        for (auto &[path, body] : plugins::packageFiles(plugins::builtinDirectory() / "core.catplugins"))
            if (path.find("black-cat/character.catmesh") != std::string::npos)
                text = body;
        assert(!text.empty());
        auto model = parse(text);
        assert(model.bones.size() == 3 && model.bones[0].tail);
        auto rest = evaluate(model, {0, 0});
        Motion motion;
        double moved = 0, bodyMoved = 0;
        for (int i = 0; i < 180; ++i) {
            const double step = .0166;
            motion.tail = i * step * 1.85;
            motion.step(model.bones, {0, 0}, step, i * step);
            auto frame = evaluate(model, {0, 0}, motion);
            auto &body = frame.shapes[0].lines;
            auto &base = rest.shapes[0].lines;
            assert(body.size() == base.size());
            for (size_t l = 0; l < body.size(); ++l)
                for (size_t p = 0; p < body[l].size(); ++p) {
                    const double d = std::hypot(double(body[l][p].x) - base[l][p].x,
                                                double(body[l][p].y) - base[l][p].y);
                    moved = std::max(moved, d);
                    if (base[l][p].x < 230)
                        bodyMoved = std::max(bodyMoved, d);
                }
        }
        // Half a unit of shear at the root is the smooth hand-off into the body; the hips
        // themselves have to stay put, which is why the body-side limit is loose but finite.
        assert(moved > 4 && moved < 24);
        assert(bodyMoved < 1.5);
    }
    std::cout << "Mesh pose, passes and springs passed\n";
}
