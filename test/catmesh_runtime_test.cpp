#include "core/catmesh_runtime.h"
#include "core/santa_rig.h"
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
        // The tip ceiling is the whole point of the last three rounds: 7.96 read as a wag,
        // then 5.56 still did; the target was halved again so the tip stays under three units.
        assert(moved > 2 && moved < 3);
        assert(bodyMoved < 1.5);
    }
    {
        // Head outlines mirror exactly while the hips and tail keep their coordinates.
        int checked = 0;
        double worst = 0;
        for (auto id : {"core", "orange-white-cat", "blue-cream-cat", "alien-cat", "siamese-cat"})
            for (auto &[path, text] :
                 plugins::packageFiles(plugins::builtinDirectory() / (std::string(id) + ".catplugins")))
                if (std::filesystem::path(path).extension() == ".catmesh" &&
                    std::filesystem::path(path).stem() == "character") {
                    const auto model = parse(text, Split::body);
                    const auto left = evaluate(model, {-1, 0}), right = evaluate(model, {1, 0});
                    assert(left.shapes.size() == right.shapes.size());
                    for (size_t i = 0; i < left.shapes.size(); ++i) {
                        const auto &a = left.shapes[i].lines, &b = right.shapes[i].lines;
                        assert(a.size() == b.size());
                        for (size_t j = 0; j < a.size(); ++j) {
                            assert(a[j].size() == b[j].size());
                            for (size_t k = 0; k < a[j].size(); ++k) {
                                const auto point = b[j][k];
                                const auto expected = fixedTorso(model.parts[i]) ? point : V{382.-point.x,point.y};
                                worst = std::max(worst, (a[j][k] - expected).norm());
                                ++checked;
                            }
                        }
                    }
                }
        // Every outline point of the cast, and the two turns line up to the last decimal.
        assert(checked > 4000);
        assert(worst < 1e-9);
        for (int fps : {30,60,120}) {
            Motion motion;
            for(int i=0;i<fps;++i) motion.turnTail(i%2?.08:-.08,1./fps);
            assert(motion.tailSide==1);
            for(int i=0;i<fps*3;++i) {
                const double before=motion.tailSide;
                motion.turnTail(i<fps || (i>fps+6 && i<fps+10) ? .8 : -.8,1./fps);
                assert(std::abs(motion.tailSide-before)<7./fps);
                if(i==fps-1)assert(motion.tailSide<-.99);
            }
            assert(motion.tailSide>.99);
        }
    }
    {
        // Crossing the face line must not trade a detail for its mirror in one frame. The
        // stored right views carry the artist's own folds and eye markings; they stay in
        // place until the head has turned far enough to blend into the exact mirror above.
        // A hair either side of centre therefore has to land on the same vertex, not just
        // the same outline as an unordered point cloud.
        constexpr double eps = 1e-4;
        assert(mirrorBlend(-eps) == 0 && mirrorBlend(eps) == 0);
        assert(mirrorBlend(.04) == 0 && mirrorBlend(.16) == 1);
        int checked = 0;
        double worst = 0;
        for (auto id : {"core", "orange-white-cat", "blue-cream-cat", "alien-cat", "siamese-cat"})
            for (auto &[path, text] :
                 plugins::packageFiles(plugins::builtinDirectory() / (std::string(id) + ".catplugins")))
                if (std::filesystem::path(path).extension() == ".catmesh" &&
                    std::filesystem::path(path).stem() == "character") {
                    const auto model = parse(text, Split::body);
                    const auto left = evaluate(model, {-eps, 0}), right = evaluate(model, {eps, 0});
                    assert(left.shapes.size() == right.shapes.size());
                    for (size_t i = 0; i < left.shapes.size(); ++i) {
                        const auto &a = left.shapes[i].lines, &b = right.shapes[i].lines;
                        assert(a.size() == b.size());
                        for (size_t j = 0; j < a.size(); ++j) {
                            assert(a[j].size() == b[j].size());
                            for (size_t k = 0; k < a[j].size(); ++k) {
                                worst = std::max(worst, (a[j][k] - b[j][k]).norm());
                                ++checked;
                            }
                        }
                    }
                }
        assert(checked > 4000);
        assert(worst < .5);
    }
    {
        // The santa hat is drawn, not meshed, so its chain and skinning are the whole physics
        // contract: three swinging joints that leave the hat tip alone and carry the pompom
        // on the last one, and a still chain that has to be a no-op.
        const auto &chain = santa::chain();
        assert(chain.size() == 3);
        for (auto &bone : chain)
            assert(bone.active && bone.hat && !bone.tail && bone.stiffness > 0 && bone.limit > 0);
        Motion idleHat;
        idleHat.step(chain, {}, .016, 12.);
        for (auto &state : idleHat.states)
            assert(std::abs(state.angle) < 1e-9);
        double w[3];
        santa::weights({44.5, 3}, w);
        assert(w[0] > .9);
        santa::weights({61.5, 72}, w);
        assert(w[2] > .9);
        santa::weights({52, 20}, w);
        double sum = 0;
        for (double v : w)
            sum += v;
        assert(std::abs(sum - 1) < 1e-9);
        Motion still;
        still.states.assign(3, {});
        const V at{60, 40};
        assert((santa::apply(at, still) - at).norm() < 1e-9);
        for (auto &state : still.states)
            state.angle = 20;
        assert((santa::apply(at, still) - at).norm() > 1);
    }
    {
        // Ears are not their own shapes: each cat's ears live inside the one head outline that
        // also draws the cheeks, so the sway only exists because the manifest names that
        // outline. A cat that forgets the line keeps frozen ears with no error anywhere, which
        // is the silent fallback this test is here to catch. The named shapes also have to be
        // the head fill and its ink, not a cheek patch or an eye.
        int cats = 0;
        for (auto id : {"core", "orange-white-cat", "blue-cream-cat", "alien-cat", "siamese-cat"}) {
            std::string manifest, mesh;
            for (auto &[path, text] :
                 plugins::packageFiles(plugins::builtinDirectory() / (std::string(id) + ".catplugins"))) {
                const std::filesystem::path file(path);
                if (file.filename() == "manifest.json")
                    manifest = text;
                else if (file.extension() == ".catmesh" && file.stem() == "character")
                    mesh = text;
            }
            assert(!manifest.empty() && !mesh.empty());
            auto model = parse(mesh, Split::body);
            const auto line = manifest.find("\"earSway\"");
            assert(line != std::string::npos);
            const auto open = manifest.find('[', line), close = manifest.find(']', open);
            assert(open != std::string::npos && close != std::string::npos);
            int named = 0;
            for (auto at = open; (at = manifest.find('"', at + 1)) < close;) {
                const auto end = manifest.find('"', at + 1);
                assert(end != std::string::npos && end < close);
                const auto name = manifest.substr(at + 1, end - at - 1);
                const auto found = std::find(model.names.begin(), model.names.end(), name);
                assert(found != model.names.end());
                const auto role = model.parts[size_t(found - model.names.begin())].role;
                assert(role == 3 || role == 4);
                ++named;
                at = end;
            }
            assert(named >= 2);
            // The first two names are the head fill and outline. The colour layers drawn
            // inside the ears are separate shapes: leave them out and the ear outline tips
            // while its highlight stays put. Blue-cream has no separate inner-ear shape.
            auto hasEarLayer = [&](const char *name) {
                const std::string quoted = std::string("\"") + name + "\"";
                const auto at = manifest.find(quoted, open);
                return at != std::string::npos && at < close;
            };
            if (std::string(id) == "core") {
                assert(hasEarLayer("shape_5") && hasEarLayer("ear-highlight-left"));
            } else if (std::string(id) == "alien-cat") {
                assert(hasEarLayer("shape_5") && hasEarLayer("shape_6"));
            } else if (std::string(id) == "orange-white-cat") {
                assert(hasEarLayer("shape_11") && hasEarLayer("shape_16"));
            } else if (std::string(id) == "siamese-cat") {
                assert(hasEarLayer("shape_5") && hasEarLayer("shape_6") &&
                       hasEarLayer("shape_7") && hasEarLayer("shape_8"));
            }
            if (std::string(id) == "alien-cat") {
                // The antennae are ten standalone shapes, unlike the ears. Check every manifest
                // name resolves to a drawable fill/ink part before the warp groups them by root.
                const auto antenna = manifest.find("\"antennaSway\"");
                assert(antenna != std::string::npos);
                const auto aopen = manifest.find('[', antenna), aclose = manifest.find(']', aopen);
                assert(aopen != std::string::npos && aclose != std::string::npos);
                int antennaNamed = 0;
                for (auto at = aopen; (at = manifest.find('"', at + 1)) < aclose;) {
                    const auto end = manifest.find('"', at + 1);
                    assert(end != std::string::npos && end < aclose);
                    const auto name = manifest.substr(at + 1, end - at - 1);
                    const auto found = std::find(model.names.begin(), model.names.end(), name);
                    assert(found != model.names.end());
                    const auto role = model.parts[size_t(found - model.names.begin())].role;
                    assert(role == 3 || role == 4);
                    ++antennaNamed;
                    at = end;
                }
                assert(antennaNamed == 10);
            }
            ++cats;
        }
        assert(cats == 5);
    }
    std::cout << "Mesh pose, passes and springs passed\n";
}
