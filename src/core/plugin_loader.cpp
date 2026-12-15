#include "plugin_loader.h"
#include "catmesh_runtime.h"
#include "character_source.h"
#include "i18n.h"
#include "save_file.h"
#include <fstream>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#elif defined(__APPLE__)
#include <mach-o/dyld.h>
#endif
namespace plugins {
using J = json_min::Value;
using json_min::require;
using zip_reader::MiB;
using Files = zip_reader::Files;
fs::path builtinDirectory() {
#ifdef _WIN32
    std::wstring path(32768, 0);
    auto n = GetModuleFileNameW(nullptr, path.data(), DWORD(path.size()));
    require(n && n < path.size(), "executable path");
    path.resize(n);
    return fs::path(path).parent_path();
#elif defined(__APPLE__)
    uint32_t n = 0;
    _NSGetExecutablePath(nullptr, &n);
    std::vector<char> path(n);
    require(!_NSGetExecutablePath(path.data(), &n), "executable path");
    auto dir = fs::canonical(path.data()).parent_path();
    if (dir.filename() == "MacOS" && dir.parent_path().filename() == "Contents" &&
        dir.parent_path().parent_path().extension() == ".app")
        return dir.parent_path() / "Resources";
    return dir;
#else
    return fs::read_symlink("/proc/self/exe").parent_path();
#endif
}
namespace {
bool ends(std::string_view s, std::string_view suffix) {
    return s.size() >= suffix.size() && s.substr(s.size() - suffix.size()) == suffix;
}
bool tag(std::string_view s) {
    bool first = true;
    while (true) {
        auto i = s.find('-');
        auto part = s.substr(0, i);
        if (part.empty() || part.size() > 8 || (first && part.size() < 2))
            return false;
        for (char c : part)
            if (!alnum(c) || (first && c >= '0' && c <= '9'))
                return false;
        if (i == s.npos)
            return true;
        s.remove_prefix(i + 1);
        first = false;
    }
}
void audit(const std::string &name, bool dir, size_t size) {
    zip_reader::path(name, dir);
    if (dir) {
        require(name == "assets/" || name == "strings/" || name.rfind("assets/", 0) == 0,
                "unexpected directory " + name);
        return;
    }
    bool asset = name.rfind("assets/", 0) == 0;
    if (name == "manifest.json")
        require(size <= 256 * 1024, "manifest exceeds 256 KiB");
    else if (name.rfind("strings/", 0) == 0 && ends(name, ".yaml"))
        require(tag(name.substr(8, name.size() - 13)), "invalid language tag");
    else if ((asset && ends(name, ".svg")) || name == "icon.svg")
        require(size <= 512 * 1024, "SVG exceeds 512 KiB");
    else if ((asset && ends(name, ".png")) || name == "icon.png")
        require(size <= 4 * MiB, "PNG exceeds 4 MiB");
    else if (asset && ends(name, ".catmesh"))
        require(size <= 8 * MiB, "mesh exceeds 8 MiB");
    else
        throw std::runtime_error("forbidden file " + name);
}
void safe(const fs::path &f) {
    auto s = fs::symlink_status(f);
    require(fs::is_regular_file(s) || fs::is_directory(s), "link or special file " + f.u8string());
#ifdef _WIN32
    require(!(GetFileAttributesW(f.c_str()) & FILE_ATTRIBUTE_REPARSE_POINT), "reparse point");
#endif
}
std::string readFile(const fs::path &f, size_t limit) {
    safe(f);
    auto n = fs::file_size(f);
    require(n <= limit, "file too large");
    std::ifstream in(f, std::ios::binary);
    std::string bytes(size_t(n), 0);
    require(bool(in.read(bytes.data(), std::streamsize(n))) && in.peek() == EOF, "cannot read " + f.u8string());
    return bytes;
}
std::string trim(std::string s) {
    auto b = s.find_first_not_of(" \t\r");
    return b == s.npos ? "" : s.substr(b, s.find_last_not_of(" \t\r") - b + 1);
}
using Texts = std::map<std::string, std::wstring>;
Texts yaml(const std::string &data) {
    std::istringstream in(data);
    std::string line;
    Texts t;
    while (std::getline(in, line)) {
        line = trim(line);
        if (line.empty() || line[0] == '#')
            continue;
        auto pos = line.find(':');
        auto key = trim(line.substr(0, pos));
        require(pos != line.npos && !key.empty() &&
                    key.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.-") ==
                        key.npos,
                "expected flat YAML key");
        auto v = trim(line.substr(pos + 1));
        if (v.size() && v.front() == '"')
            v = json_min::parse(v).str();
        else if (v.size() >= 2 && v.front() == '\'' && v.back() == '\'') {
            v = v.substr(1, v.size() - 2);
            for (size_t i = 0; (i = v.find("''", i)) != v.npos; ++i)
                v.erase(i, 1);
        }
        require(v.find('\0') == v.npos && t.emplace(key, json_min::wide(v)).second, "invalid catalog entry " + key);
    }
    return t;
}
Texts translations(const Files &files, const std::vector<std::string> &languages) {
    require(files.count("strings/en-US.yaml"), "missing strings/en-US.yaml");
    std::vector<std::string> tags;
    std::vector<Texts> tables;
    for (auto &[path, bytes] : files)
        if (ends(path, ".yaml")) {
            tags.push_back(path.substr(8, path.size() - 13));
            try {
                tables.push_back(yaml(bytes));
            } catch (const std::exception &e) {
                throw std::runtime_error(path + " " + e.what());
            }
        }
    auto base = yaml(files.at("strings/en-US.yaml"));
    Texts result;
    for (auto i : i18n::languageOrder(tags, languages))
        for (auto &[k, v] : tables[i])
            if (!v.empty() && base.count(k))
                result.emplace(k, v);
    return result;
}
struct Budget {
    size_t layers = 0, commands = 0;
    void check(float n) { require(std::isfinite(n) && std::abs(n) <= 100000, "invalid SVG transform"); }
    void add(const svg_source::Layer &l) {
        require(++layers <= 256 && (commands += l.commands.size()) <= 8192, "SVG layer or command limit");
        check(l.width);
        for (auto x : l.ellipse)
            check(x);
        for (auto &c : l.commands)
            for (auto x : c.p)
                check(x);
    }
};
struct OwnedSvgAsset {
    std::string name;
    svg_source::Image data;
    std::vector<svg_asset::Layer> layers;
    svg_asset::Asset view{};
    OwnedSvgAsset(std::string id, svg_source::Image image, Budget &budget)
        : name(std::move(id)), data(std::move(image)) {
        for (auto &l : data.layers) {
            budget.add(l);
            layers.push_back({l.commands.data(), l.commands.size(), l.fill, l.stroke, l.width, l.fillOpacity,
                              l.strokeOpacity, l.fixedAlpha, l.ellipse, l.alternateFill, l.alternateStroke,
                              l.miterJoin});
        }
        require(!layers.empty(), "empty SVG");
        view = {name, layers.data(), layers.size()};
    }
};
struct OwnedCharacterRig {
    character_source::Model model;
    std::vector<std::unique_ptr<OwnedSvgAsset>> paints;
    character::Skin view;
    OwnedCharacterRig(const std::string &data, const std::string &name)
        : model(character_source::parse(data, name)) {
        auto &m = model;
        Budget budget;
        view.name = m.name;
        for (int i = 0; i < character::partCount; ++i)
            if (!m.paint[i].layers.empty()) {
                paints.push_back(std::make_unique<OwnedSvgAsset>(std::string(character::parts[i]),
                                                                 std::move(m.paint[i]), budget));
                view.paints[i] = &paints.back()->view;
            }
        std::copy(m.points.begin(), m.points.end(), view.points);
        view.faceRadius = m.radius;
        view.window = m.window;
        view.spine = m.spine.data();
        view.spineSize = m.spine.size();
        view.zone = m.zone.data();
        view.zoneSize = m.zone.size();
        view.pins = m.pins.data();
        view.pinCount = m.pins.size();
        for (int i = 0; i < 2; ++i)
            view.earHighlights[i] = m.highlights[i].positions;
        for (auto p : view.points) {
            budget.check(p.x);
            budget.check(p.y);
        }
        for (float v : {m.window.left, m.window.right, m.window.top, m.window.bottom})
            budget.check(v);
    }
};
uint32_t be(std::string_view b, size_t off) {
    require(off + 4 <= b.size(), "truncated PNG");
    uint32_t v = 0;
    for (int i = 0; i < 4; i++)
        v = (v << 8) | uint8_t(b[off + i]);
    return v;
}
Image png(const std::string &data) {
    require(data.substr(0, 8) == "\x89PNG\r\n\x1a\n", "bad PNG signature");
    unsigned w = 0, h = 0, bits = 0, interlace = 0;
    bool done = false, indexed = false, palette = false;
    std::string compressed;
    for (size_t p = 8; p < data.size();) {
        size_t n = be(data, p);
        require(!done && n <= data.size() - p - 4 && p + 12 + n <= data.size(), "truncated PNG chunk");
        auto bytes = std::string_view(data).substr(p + 4, n + 4);
        require(zip_reader::crc32(bytes) == be(data, p + 8 + n), "PNG CRC mismatch");
        auto type = bytes.substr(0, 4), b = bytes.substr(4);
        if (p == 8) {
            require(type == "IHDR" && n == 13, "missing IHDR");
            w = be(b, 0);
            h = be(b, 4);
            unsigned depth = uint8_t(b[8]), color = uint8_t(b[9]);
            interlace = uint8_t(b[12]);
            require(w && h && w <= 2048 && h <= 2048 && !b[10] && !b[11] && interlace <= 1,
                    "invalid PNG dimensions or encoding");
            require(color == 0 || color == 2 || color == 3 || color == 4 || color == 6, "PNG color type");
            indexed = color == 3;
            require(depth == 8 || (depth == 16 && !indexed) ||
                        ((indexed || !color) && (depth == 1 || depth == 2 || depth == 4)),
                    "PNG bit depth");
            bits = depth * (color == 6 ? 4 : color == 2 ? 3 : color == 4 ? 2 : 1);
        } else if (type == "PLTE") {
            require(!palette && n && n <= 768 && n % 3 == 0 && compressed.empty(), "PNG palette");
            palette = true;
        } else if (type == "IDAT")
            compressed += b;
        else if (type == "IEND") {
            require(!n, "bad IEND");
            done = true;
        } else
            require((type[0] & 32) && type != "acTL" && type != "iCCP" && type != "zTXt" && type != "iTXt",
                    "unsupported PNG chunk");
        p += 12 + n;
    }
    require(done && (!indexed || palette) && compressed.size() >= 6, "incomplete PNG");
    unsigned header = uint8_t(compressed[0]) * 256u + uint8_t(compressed[1]);
    require(header % 31 == 0 && (header & 0xf20) == 0x800 && header < 0x8000, "bad PNG zlib header");
    std::vector<unsigned> rows;
    size_t expected = 0;
    auto pass = [&](unsigned x, unsigned y, unsigned dx, unsigned dy) {
        if (w <= x)
            return;
        unsigned bytes = 1 + (((w - x + dx - 1) / dx) * bits + 7) / 8;
        for (; y < h; y += dy) {
            expected += bytes;
            rows.push_back(bytes);
        }
    };
    if (interlace) {
        pass(0, 0, 8, 8);
        pass(4, 0, 8, 8);
        pass(0, 4, 4, 8);
        pass(2, 0, 4, 4);
        pass(0, 2, 2, 4);
        pass(1, 0, 2, 2);
        pass(0, 1, 1, 2);
    } else
        pass(0, 0, 1, 1);
    auto raw = zip_reader::inflate(std::string_view(compressed).substr(2, compressed.size() - 6), expected);
    size_t offset = 0;
    for (auto row : rows) {
        require(uint8_t(raw[offset]) <= 4, "bad PNG filter");
        offset += row;
    }
    uint32_t a = 1, b = 0;
    for (unsigned char c : raw) {
        a = (a + c) % 65521;
        b = (b + a) % 65521;
    }
    require(((b << 16) | a) == be(compressed, compressed.size() - 4), "PNG Adler checksum");
    return {nullptr, std::make_shared<const std::string>(data), {0, 0, float(w), float(h)}};
}
template <class T> T choice(const std::string &key, std::initializer_list<std::pair<const char *, T>> options) {
    for (auto &[name, v] : options)
        if (key == name)
            return v;
    throw std::runtime_error("unsupported value " + key);
}
NoodleProfile::Rail noodleRail(const svg_asset::Command *vertices, size_t count) {
    NoodleProfile::Rail rail{};
    require(count == rail.size() || count == 2, "expected a line or a full set of noodle samples");
    // Preserve deliberately authored offsets in a rail with explicit animation samples.
    if (count == rail.size()) {
        for (size_t i = 0; i < rail.size(); ++i)
            rail[i] = {vertices[i].p[0], vertices[i].p[1]};
        return rail;
    }
    require(vertices[1].op == svg_asset::Op::line, "a two-point noodle rail must be a line");
    auto &first = vertices[0].p;
    auto &last = vertices[1].p;
    for (size_t i = 0; i < rail.size(); ++i) {
        double t = double(i) / NoodleProfile::segments;
        rail[i] = {float(first[0] * (1 - t) + last[0] * t), float(first[1] * (1 - t) + last[1] * t)};
    }
    return rail;
}
NoodleProfile noodleProfile(const svg_asset::Asset &svg, bool ribbon) {
    require(svg.count == (ribbon ? 2u : 6u), "invalid noodle layer count");
    NoodleProfile profile;
    if (ribbon) {
        const auto &band = svg.layers[0], &highlight = svg.layers[1];
        constexpr size_t detailedBand = 2 * (NoodleProfile::segments + 1) + 1;
        require(band.count == 5 || band.count == detailedBand, "expected two equally sampled ribbon edges");
        const auto edgeCount = (band.count - 1) / 2;
        if (edgeCount == 2)
            require(band.commands[2].op == svg_asset::Op::line && band.commands[4].op == svg_asset::Op::close,
                    "expected a closed ribbon with straight ends");
        profile.rails[0] = noodleRail(band.commands, edgeCount);
        profile.rails[1] = noodleRail(band.commands + edgeCount, edgeCount);
        profile.rails[2] = noodleRail(highlight.commands, highlight.count);
    } else {
        for (size_t i = 0; i < profile.rails.size(); ++i)
            profile.rails[i] = noodleRail(svg.layers[i].commands, svg.layers[i].count);
    }
    const auto &center = profile.rails[ribbon ? 0 : 2];
    profile.length = center.back().x - center.front().x;
    return profile;
}
unsigned rgbValue(const J &j) {
    if (!j.string())
        return unsigned(j.integer(0, 0xffffff));
    auto s = j.str();
    require(s.size() == 7 && s[0] == '#' && s.find_first_not_of("0123456789abcdefABCDEF", 1) == s.npos,
            "expected #RRGGBB");
    return unsigned(std::stoul(s.substr(1), nullptr, 16));
}
struct Assets {
    std::map<std::string, Image> images;
    std::map<std::string, std::shared_ptr<const character::Skin>> rigs;
    std::map<std::string, std::shared_ptr<const catmesh::Model>> meshes;
    void read(const std::string &path, const std::string &bytes) {
        if (ends(path, ".png"))
            images[path] = png(bytes);
        else if (ends(path, ".catmesh"))
            meshes[path] = std::make_shared<catmesh::Model>(catmesh::parse(bytes, catmesh::Split::automatic));
        else if (ends(path, ".svg")) {
            auto id = fs::path(path).stem().string();
            if (bytes.find("data-catswok-rig") != bytes.npos) {
                auto text = lower(bytes);
                for (auto token :
                     {"<script", "javascript:", "<foreignobject", "<!entity", "<!doctype", " onload=", " onclick="})
                    require(text.find(token) == text.npos, "active SVG content");
                for (size_t i = 0; (i = text.find("href=", i)) != text.npos; i += 5)
                    require(i + 6 < text.size() && text[i + 6] == '#', "external SVG reference");
                auto owned = std::make_shared<OwnedCharacterRig>(bytes, id);
                rigs[path] = {owned, &owned->view};
            } else {
                Budget b;
                auto owned = std::make_shared<OwnedSvgAsset>(id, svg_source::parse(bytes), b);
                images[path] = {{owned, &owned->view}, nullptr, owned->data.viewBox};
            }
        }
    }
    template <class T> static const T &get(const std::map<std::string, T> &table, const std::string &key) {
        auto i = table.find(key);
        require(key.rfind("assets/", 0) == 0 && i != table.end(), "missing or wrong asset " + key);
        return i->second;
    }
    void attach(Entry &e, const J &j, bool official) const {
        auto img = [&](const char *key) { return get(images, j.at(key).str()); };
        e.lightTint=j.boolean("lightTint");e.subtle=j.boolean("subtle");e.grain=j.boolean("grain");e.fixedSpots=j.boolean("fixedSpots");
        if(j.has("mound"))e.mound=rgbValue(j.at("mound"));
        auto path = j.text("asset");
        auto mode = j.text("mode", ends(path, ".catmesh") ? "catmesh" : "");
        if (mode == "catmesh") {
            e.mesh = get(meshes, path);
            if (e.kind == Kind::hat) {
                auto split = j.text("layerSplit", "auto-preview");
                require(split == "auto-preview" || split == "front-only" || split == "back-only" ||
                            split == "groups",
                        "invalid layerSplit");
                auto m = std::make_shared<catmesh::Model>(*e.mesh);
                if (split != "auto-preview") {
                    for (auto &p : m->parts)
                        if (!p.preview)
                            p.pass = (split == "back-only" || (split == "groups" && p.groupBack))
                                         ? catmesh::Pass::behind
                                         : catmesh::Pass::front;
                }
                // A hat carries the artist's own nine views the same way a body does, and its
                // brim and weave are not symmetrical. Reflecting the left turn would swing the
                // hat to the wrong side of the head instead of turning it.
                m->authoredViews = true;
                e.mesh = m;
            } else
                require(e.kind == Kind::character || e.kind == Kind::wok || e.kind == Kind::spatula,
                        "unsupported mesh slot");
        }
        if (e.kind == Kind::character) {
            if (!e.mesh) {
                require(mode == "svg-rig", "expected svg-rig");
                e.rig = get(rigs, path);
            }
            e.alternate = j.boolean("alternate");
            if (j.has("expressionInk"))
                e.expressionInk = rgbValue(j.at("expressionInk"));
            auto namedParts = [&](const J &parts) {
                require(bool(e.mesh), "named parts need a catmesh character");
                std::vector<int> indices;
                for (const auto &part : parts.list()) {
                    const auto name = part.str();
                    const auto found = std::find(e.mesh->names.begin(), e.mesh->names.end(), name);
                    require(found != e.mesh->names.end(), "unknown character part " + name);
                    indices.push_back(int(found - e.mesh->names.begin()));
                }
                return indices;
            };
            if (j.has("whiskerParts"))
                e.whiskerParts = namedParts(j.at("whiskerParts"));
            // Which shapes own an ear: the head fill and its outline. Named here rather than
            // guessed from the part list, because every cat numbers them differently.
            if (j.has("earSway")) {
                e.earSwayParts = namedParts(j.at("earSway"));
                require(!e.earSwayParts.empty(), "earSway needs a head outline");
            }
            if (j.has("antennaSway")) {
                e.antennaSwayParts = namedParts(j.at("antennaSway"));
                require(!e.antennaSwayParts.empty(), "antennaSway needs antenna parts");
            }
            const bool editorBlend = j.boolean("editorViewBlend");
            require(!editorBlend || bool(e.mesh), "editorViewBlend needs a catmesh character");
            if (e.mesh) {
                auto m = std::make_shared<catmesh::Model>(*e.mesh);
                m->editorViewBlend = editorBlend;
                m->authoredViews = true;
                m->bounds = {};
                catmesh::measure(*m);
                e.mesh = m;
            }
            if (j.has("earRig")) {
                const auto &ear = j.at("earRig");
                e.rig = get(rigs, ear.at("source").str());
                e.earOutlineParts = namedParts(ear.at("outlineParts"));
                require(!e.earOutlineParts.empty(), "earRig needs a head outline");
                auto m = std::make_shared<catmesh::Model>(*e.mesh);
                for (int i : namedParts(ear.at("replacedHighlights")))
                    m->parts[i].pass = catmesh::Pass::hidden;
                e.mesh = m;
            }
            const auto armMode = choice<std::string>(j.text("armMode", "builtin-ik"),
                                                     {{"builtin-ik", "builtin-ik"},
                                                      {"mesh-arms", "mesh-arms"},
                                                      {"ball-paws", "ball-paws"}});
            e.meshArms = armMode == "mesh-arms";
            e.ballPaws = armMode == "ball-paws";
            if (j.has("armPalette")) {
                auto &v = j.at("armPalette");
                int i = 0;
                for (auto k : {"fill", "stroke", "paw"}) {
                    e.palette[i] = rgbValue(v.at(k));
                    ++i;
                }
            }
            // Shapes this body keeps in front of whatever hat it wears, such as antennae that
            // grow out of the skull. A hood would paint over them, so the scene lays them
            // back on top once the hat's near layer is down.
            if (j.has("overHat")) {
                require(bool(e.mesh), "overHat needs a catmesh character");
                for (const auto &name : j.at("overHat").list()) {
                    int found = -1;
                    for (size_t i = 0; i < e.mesh->names.size() && found < 0; ++i)
                        if (e.mesh->names[i] == name.str())
                            found = int(i);
                    require(found >= 0, "unknown overHat " + name.str());
                    e.overHat.push_back(found);
                }
            }
        } else if (e.kind == Kind::hat) {
            require(j.text("slot", "hat") == "hat", "unknown hat slot");
            // A hood that covers the ears names the shape of its own face opening; the
            // wearer's head stops at that shape's top edge, so nothing pokes out above it.
            if (j.has("earMask")) {
                auto name = j.at("earMask").str();
                require(bool(e.mesh), "earMask needs a catmesh hat");
                e.earMask = -1;
                for (size_t i = 0; i < e.mesh->names.size() && e.earMask < 0; ++i)
                    if (e.mesh->names[i] == name)
                        e.earMask = int(i);
                require(e.earMask >= 0, "unknown earMask " + name);
            }
            // Hats that paint a face name the shapes making up its gaze, and the lining the
            // front pass has to repeat behind its own opening. Both are resolved by shape id
            // so the mesh stays free to renumber, and both are optional.
            auto shape = [&](const std::string &name, const char *what) {
                require(bool(e.mesh), std::string(what) + " needs a catmesh hat");
                for (size_t i = 0; i < e.mesh->names.size(); ++i)
                    if (e.mesh->names[i] == name)
                        return int(i);
                throw std::runtime_error("unknown " + std::string(what) + " " + name);
            };
            if (j.has("gaze")) {
                for (const auto &name : j.at("gaze").list())
                    e.gazeParts.push_back(shape(name.str(), "gaze"));
                // A face painted on a hat has to stay on the hat through every turn. A mesh
                // may store a view where the far eye is switched off, which leaves the hood
                // blank as soon as the head turns past halfway; the eyes slide with the head
                // rather than foreshortening, so keeping both at every view reads correctly.
                // Each eye also keeps the layer its front view uses, so it stays under the
                // beak instead of dropping to the bottom of the stack where the mesh parked
                // it for the views it was hidden in.
                if (!e.gazeParts.empty()) {
                    auto m = std::make_shared<catmesh::Model>(*e.mesh);
                    for (int part : e.gazeParts) {
                        auto &p = m->parts[part];
                        int layer = -1;
                        for (auto &k : p.keys)
                            if (k.hasOrder)
                                layer = std::max(layer, k.order);
                        if (layer < 0)
                            layer = p.order;
                        for (auto &k : p.keys) {
                            if (k.hasVisible)
                                k.visible = true;
                            if (k.hasOrder)
                                k.order = layer;
                        }
                    }
                    e.mesh = m;
                }
            }
            if (j.has("frontBacking"))
                e.frontBacking = shape(j.at("frontBacking").str(), "frontBacking");
            if (!e.mesh) {
                require(mode == "svg-pair", "expected svg-pair");
                if (j.has("front"))
                    e.art = img("front");
                if (j.has("back"))
                    e.back = img("back");
                if (j.has("detail"))
                    e.detail = img("detail");
                require(e.art || e.back, "empty hat");
                if (j.has("style")) {
                    require(official, "specialized hat geometry belongs to core");
                    e.style = choice<Style>(j.text("style"), {{"pumpkin", Style::pumpkin},
                                                              {"fish", Style::fish},
                                                              {"cone", Style::cone},
                                                              {"scallion", Style::scallion},
                                                              {"chili", Style::chili},
                                                              {"crab", Style::crab},
                                                              {"santa", Style::santa}});
                }
            }
        } else if (e.kind == Kind::ingredient) {
            e.art = img("morsel");
            if (j.has("spoon"))
                e.spoon = img("spoon");
            if (j.has("tray"))
                e.tray = img("tray");
            e.seasoning = choice<bool>(j.text("shelf", "ingredient"), {{"seasoning", true}, {"ingredient", false}});
            e.physical = choice<Physical>(
                j.text("physicalKind", "solid"),
                {{"solid", Physical::solid}, {"wet", Physical::wet}, {"powder", Physical::powder}});
            e.wet = choice<Wet>(
                j.text("wetStyle", "liquid"),
                {{"liquid", Wet::liquid}, {"paste", Wet::paste}, {"oil", Wet::oil}, {"lard", Wet::lard}});
            if (j.has("color"))
                e.color = rgbValue(j.at("color"));
            if (j.has("tintEffect")) {
                auto &t = j.at("tintEffect");
                e.tint = rgbValue(t.at("color"));
                e.strength = float(catmesh::bounded(t.at("strength"), 0, 1));
            }
            if (j.has("tags"))
                for (auto &t : j.at("tags").list(0, 64)) {
                    require(slug(t.str()), "bad tag");
                    e.tags.insert(t.str());
                }
            require(!j.has("tasteRegion"), "tasteRegion was replaced by tasteStall");
            e.seasonGroup = choice<int>(
                j.text("tasteStall", "custom"),
                {{"custom", -1}, {"stirfry-rice", 0}, {"stirfry-noodle", 1}, {"griddle", 2}, {"grill", 3}, {"soup", 4}});
            if(j.has("trayScale"))e.trayScale=float(catmesh::bounded(j.at("trayScale"),.5,1.4));
            if(j.has("displayScale"))e.displayScale=float(catmesh::bounded(j.at("displayScale"),.5,2));
            if(j.has("trayOrder"))e.trayOrder=int(j.at("trayOrder").integer(0,100000));
            if(j.has("mark"))e.mark=rgbValue(j.at("mark"));
            e.sparse=j.boolean("sparse");
            e.fine = e.tags.count("garlic") || e.tags.count("fine");
            e.egg = e.tags.count("egg");
            e.vegetable = e.tags.count("vegetable");
            e.seafood = e.tags.count("seafood");
            e.meat = e.tags.count("meat") || e.seafood;
            e.scallion = e.tags.count("scallion");
            e.group = e.egg || e.vegetable ? 0 : e.meat ? 1 : 2;
        } else if (e.kind == Kind::staple) {
            e.base = choice<Base>(j.text("renderMode", "rigid"),
                                  {{"rigid", Base::rigid}, {"strand", Base::strand}, {"ribbon", Base::ribbon}});
            e.icon = img("icon");
            e.art = img(e.base == Base::rigid ? "morsel" : "strandStyle");
            if (j.has("cookedArt")) {
                require(e.base == Base::rigid, "only a rigid main can use cooked art");
                e.cookedArt = img("cookedArt");
            }
            // A main that leaves the kitchen on a stick names the stick and the cooked piece.
            // Both are optional; without them the served portion keeps the wok's own pieces.
            if (j.boolean("skewered")) {
                require(e.base == Base::rigid, "only a rigid main can be skewered");
                e.skewered = true;
                e.skewerArt = img("skewerArt");
                e.servedArt = img("servedArt");
            }
            e.nonRice = j.boolean("countsAsNonRiceBase", true);
            if (j.has("stride"))
                e.stride = int(j.at("stride").integer(1, 100));
            e.stapleKind = choice<int>(j.text("stapleKind", "staple"),
                                       {{"staple", 0}, {"wrapper", 1}, {"side", 2}});
            if (e.stapleKind == 1)
                e.wrapperType = choice<int>(j.text("wrapperType"),
                                            {{"wonton", 1}, {"dumpling", 2}});
            else
                require(!j.has("wrapperType"), "wrapperType needs stapleKind wrapper");
            if (e.stapleKind == 2)
                e.stapleStall = choice<int>(j.text("tasteStall"), {{"griddle", 2}, {"grill", 3}});
            else
                require(!j.has("tasteStall"), "tasteStall on a staple needs stapleKind side");
            // Only rice and noodles own the 208-grain bed; skins and side mains keep their own shape.
            require(e.stapleKind == 0 || !e.grain, "grain flag is reserved for rice and noodle staples");
            if (e.base != Base::rigid) {
                require(bool(e.art.svg), "flexible noodles require an SVG profile");
                e.noodles = std::make_shared<NoodleProfile>(noodleProfile(*e.art.svg, e.base == Base::ribbon));
            }
        } else {
            if (!e.mesh)
                e.art = img("asset");
            if (e.kind == Kind::wok || e.kind == Kind::spatula) {
                if (j.has("tier"))
                    e.tier = int(j.at("tier").integer(0, 2));
                e.cosmeticSkinFor = j.text("cosmeticSkinFor");
                if (!e.cosmeticSkinFor.empty())
                    require(validId(e.cosmeticSkinFor) &&
                                e.cosmeticSkinFor.find(e.kind == Kind::wok ? ":wok/" : ":spatula/") !=
                                    std::string::npos,
                            "bad cosmeticSkinFor");
                if(e.kind==Kind::wok&&e.mesh)e.frontStart=j.has("frontStart")?int(j.at("frontStart").integer(0,e.mesh->parts.size())):int(e.mesh->parts.size());
                if (e.kind == Kind::wok && !e.mesh)
                    require((mode.empty() || mode == "svg-wok") && e.art.svg && e.art.svg->count >= 5,
                            "wok needs five projected SVG layers");
                if (j.has("gripAnchor")) {
                    auto v = catmesh::point(j.at("gripAnchor"));
                    e.grip = {float(v.x), float(v.y)};
                }
                if (j.has("scaleX"))
                    e.scaleX = float(catmesh::bounded(j.at("scaleX"), .01, 100));
            }
        }
    }
};

void checkLayout(const Entry &e, std::string_view id) {
    // Desktop hosts allocate a backing bitmap for the entire animated window.
    // Bound the projected extent as well as individual input coordinates.
    auto frame = [](character::Bounds b) {
        require(b.right-b.left <= 4096 && b.bottom-b.top <= 4096, "projected window exceeds 4096 units");
    };
    if (e.rig)
        frame(e.rig->window);
    if (e.mesh)
        frame(e.mesh->bounds);
    if (e.kind == Kind::hat && e.style == Style::plain)
        for (auto image : {&e.art, &e.back})
            if (*image)
                require(image->hatRadius() <= 2000, "headwear exceeds window budget");
    auto svg = [&](const Image &img, size_t n) {
        require(img.svg && img.svg->count >= n, "invalid layer layout for " + std::string(id));
        return img.svg->layers;
    };
    if (id == "core:prop/foam-box")
        svg(e.art, 7);
    if (id == "core:prop/wok-handle")
        svg(e.art, 7);
    if (id == "core:prop/ingredient-tray") {
        auto l = svg(e.art, 16);
        require(l[0].count == 7 && l[1].count >= 4, "invalid tray geometry");
    }
    if (e.style == Style::pumpkin) {
        auto l = svg(e.art, 3);
        require(l[0].count == 6 && l[0].commands[5].op == svg_asset::Op::close, "invalid pumpkin");
    }
    if (e.style == Style::fish) {
        auto l = svg(e.back, 3);
        require(l[0].count == 6 && l[1].count == 2 && l[2].count == 7, "invalid fish");
        auto nose = svg(e.art, 5)[0].ellipse;
        require(nose[2] > 0 && nose[3] > 0, "invalid snout");
        svg(e.detail, 4);
    }
    if (e.style == Style::cone)
        svg(e.art, 7);
    if (e.style != Style::plain)
        svg(e.art, 1);
}
std::vector<Preference> preferences(const fs::path &dir) {
    if (dir.empty() || !fs::exists(dir / "plugins.json"))
        return {};
    auto root = json_min::parse(readFile(dir / "plugins.json", MiB), true);
    std::vector<Preference> out;
    std::set<std::string> seen;
    for (auto &j : root.at("plugins").list(0, 4096)) {
        auto key = j.at("packKey").str();
        require(seen.insert(key).second, "duplicate plugin preference");
        out.push_back({key, j.boolean("enabled", true)});
    }
    return out;
}
} // namespace
Files archiveFiles(std::string_view bytes) {
    return zip_reader::read(bytes, audit);
}
Files packageFiles(const fs::path &path) {
    safe(path);
    if (!fs::is_directory(path))
        return archiveFiles(readFile(path, zip_reader::archiveLimit));
    Files files;
    size_t total = 0, count = 0;
    std::set<std::string> names;
    for (auto &item : fs::recursive_directory_iterator(path)) {
        require(++count <= zip_reader::fileLimit, "too many package entries");
        safe(item.path());
        auto name = item.path().lexically_relative(path).generic_u8string();
        require(names.insert(lower(name)).second, "duplicate package path");
        if (item.is_directory()) {
            audit(name + "/", true, 0);
            continue;
        }
        auto size = item.file_size();
        audit(name, false, size);
        require(size <= zip_reader::totalLimit - total, "package exceeds 64 MiB");
        total += size;
        files.emplace(name, readFile(item.path(), size));
    }
    return files;
}
Pack validate(const Files &files, PackInfo &info, const std::vector<std::string> &languages) {
    require(files.count("manifest.json"), "missing manifest.json");
    audit("manifest.json", false, files.at("manifest.json").size());
    auto root = json_min::parse(files.at("manifest.json"), true);
    require(root.at("format").integer() == 1, "unsupported plugin format");
    auto &pack = root.at("pack");
    info.author = Author(root.at("author"));
    auto id = pack.at("id").str();
    info.key = info.author.packKey(id);
    info.core = info.builtin && info.author.key == officialAuthor && id == "core";
    info.version = Version(pack.at("version").str());
    info.license = pack.at("license").str();
    require(!info.license.empty(), "missing license");
    Assets assets;
    size_t total = 0;
    std::set<std::string> names;
    require(files.size() <= zip_reader::fileLimit, "too many files");
    for (auto &[path, bytes] : files)
        try {
            audit(path, false, bytes.size());
            require(names.insert(lower(path)).second, "duplicate path");
            require(bytes.size() <= zip_reader::totalLimit - total, "package size");
            total += bytes.size();
            assets.read(path, bytes);
        } catch (const std::exception &e) {
            throw std::runtime_error(path + " " + e.what());
        }
    auto texts = translations(files, languages);
    auto label = [&](const J &j, const char *key, bool optional = false) -> std::wstring {
        if (optional && !j.has(key))
            return {};
        auto k = j.at(key).str();
        require(texts.count(k), "missing en-US text " + k);
        return texts.at(k);
    };
    info.name = label(pack, "name");
    info.description = label(pack, "description", true);
    Pack out;
    std::set<std::string> ids;
    for (size_t i = 0; i < kinds.size(); ++i) {
        std::string kind(kinds[i]), plural = kind + "s";
        if (!root.has(plural))
            continue;
        for (auto &j : root.at(plural).list(0, 4096)) {
            Entry e;
            e.kind = Kind(i);
            auto s = j.at("id").str();
            require(slug(s), "invalid slug " + s);
            e.id = (info.core ? "core:" : "p:" + info.key + ":") + kind + "/" + s;
            require(ids.insert(e.id).second, "duplicate content " + e.id);
            if (j.has("overrides"))
                e.target = overrideId(j.at("overrides"), kind);
            e.name = label(j, "name");
            e.description = label(j, "description", true);
            if (j.has("price"))
                e.price = int(j.at("price").integer(0, 1000000));
            if (j.has("giftRegion")) {
                require(info.author.key == officialAuthor && id == "core", "reserved regional reward");
                e.giftRegion = int(j.at("giftRegion").integer(0, 3));
            }
            e.free = !e.price && e.giftRegion < 0;
            try {
                assets.attach(e, j, info.author.key == officialAuthor && id == "core");
                checkLayout(e, e.target.empty() ? e.id : e.target);
            } catch (const std::exception &x) {
                throw std::runtime_error(e.id + " " + x.what());
            }
            out.entries.push_back(std::move(e));
        }
    }
    require(!out.entries.empty(), "empty plugin");
    out.info = info;
    return out;
}
bool configure(const fs::path &path, const std::vector<Preference> &prefs) {
    J::Array items;
    for (auto &p : prefs)
        items.emplace_back(J::Object{{"packKey", p.key}, {"enabled", p.enabled}});
    J root;
    root["plugins"] = std::move(items);
    return player_files::writeAtomic(path / "plugins.json", root.dump(true) + "\n");
}
std::shared_ptr<const ContentRegistry> discover(const fs::path &builtin, const fs::path &user,
                                                const std::vector<std::string> &languages, bool game) {
    auto r = std::make_shared<ContentRegistry>();
    r->directory = user;
    auto diagnostic = [&](fs::path path, std::string reason) {
        PackInfo info;
        info.path = std::move(path);
        info.error = std::move(reason);
        r->packs.push_back(std::move(info));
    };
    try {
        r->preferences = preferences(user);
    } catch (const std::exception &e) {
        diagnostic(user / "plugins.json", e.what());
    }
    std::vector<Pack> candidates;
    auto scan = [&](const fs::path &root, bool internal) {
        if (root.empty())
            return;
        try {
            if (!fs::exists(root))
                return;
            std::vector<fs::path> files;
            for (auto &f : fs::directory_iterator(root))
                if (f.path().extension() == ".catplugins")
                    files.push_back(f.path());
            std::sort(files.begin(), files.end());
            for (auto &f : files) {
                PackInfo info;
                info.path = f;
                info.builtin = internal;
                try {
                    candidates.push_back(validate(packageFiles(f), info, languages));
                } catch (const std::exception &e) {
                    info.error = e.what();
                    r->packs.push_back(std::move(info));
                }
            }
        } catch (const std::exception &e) {
            diagnostic(root, e.what());
        }
    };
    scan(builtin, true);
    if (user != builtin)
        scan(user, false);
    auto preference = [&](const PackInfo &p) {
        return std::find_if(r->preferences.begin(), r->preferences.end(), [&](auto &x) { return x.key == p.key; });
    };
    // A user replacement gets its default position with the other user packs.
    // Explicit positions from plugins.json remain stable across replacements.
    std::set<std::string> userKeys;
    for (auto &p : candidates)
        if (!p.info.builtin)
            userKeys.insert(p.info.key);
    for (auto &p : candidates)
        if ((!p.info.builtin || !userKeys.count(p.info.key)) && preference(p.info) == r->preferences.end())
            r->preferences.push_back({p.info.key, true});
    // A user copy always wins across roots. Within one root compare numeric versions.
    std::stable_sort(candidates.begin(), candidates.end(), [&](auto &a, auto &b) {
        auto &x = a.info;
        auto &y = b.info;
        if (x.core != y.core)
            return x.core;
        if (x.key != y.key)
            return preference(x) < preference(y);
        if (x.builtin != y.builtin)
            return !x.builtin;
        return y.version < x.version;
    });
    std::set<std::string> loaded;
    for (auto &p : candidates) {
        auto &info = p.info;
        info.enabled = info.core || preference(info)->enabled;
        info.shadowed = loaded.count(info.key) && !info.core;
        if (info.enabled && !info.shadowed)
            try {
                // The core namespace remains anchored to the bundled defaults.
                // A user core copy can replace matching slots but only declares p: identities.
                if (!info.builtin && info.author.key == officialAuthor && info.key == info.author.packKey("core")) {
                    for (auto &e : p.entries) {
                        auto target = "core" + e.id.substr(e.id.rfind(':'));
                        if (e.target.empty() && r->find(target) != invalid)
                            e.target = target;
                    }
                }
                for (auto &e : p.entries)
                    if (auto h = r->resolve(e.target); h != invalid)
                        checkLayout(e, (*r)[h].id);
                r->add(p.entries);
                info.active = true;
                if (!info.core)
                    loaded.insert(info.key);
            } catch (const std::exception &e) {
                info.error = e.what();
            }
        r->packs.push_back(std::move(info));
    }
    try {
        r->finish(game);
    } catch (const std::exception &e) {
        std::string why = e.what();
        for (auto &p : r->packs)
            if (!p.error.empty())
                why += "\n" + p.path.u8string() + " " + p.error;
        throw std::runtime_error(why);
    }
    return r;
}
} // namespace plugins
