#include "core/plugin_loader.h"
#include <cassert>
#include <fstream>
#include <iostream>
using namespace plugins;
using zip_reader::Files;
static void write(const fs::path &path, const std::string &bytes) {
    fs::create_directories(path.parent_path());
    std::ofstream out(path, std::ios::binary);
    out << bytes;
    assert(out);
}
static Files sample(std::string author, std::string version = "1.0.0") {
    return {
        {"manifest.json",
         R"({"format":1,"author":{"name":")" + author +
             R"(","url":"HTTPS://EXAMPLE.ORG:443///#x"},"pack":{"id":"same","version":")" + version +
             R"(","name":"name","license":"MIT"},"ingredients":[{"id":"pepper","name":"name","description":"about","morsel":"assets/a.svg"}]})"},
        {"strings/en-US.yaml", "name: Pepper\nabout: English fallback\n"},
        {"strings/zh-CN.yaml", u8"name: 辣椒\n"},
        {"assets/a.svg",
         R"(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 2 2"><path fill="#ffffff" d="M 0 0 L 1 1 Z"/></svg>)"}};
}
template <class F> void rejects(F f) {
    try {
        f();
    } catch (const std::exception &) {
        return;
    }
    throw std::logic_error("unsafe package accepted");
}
int main(int argc, char **argv) {
    assert(argc == 2);
    auto dir = fs::path(argv[1]) / "discovery", app = dir / "app", user = dir / "user";
    auto a = sample("A  Painter", "2.0.0");
    auto b = sample("Other");
    for (auto &[path, data] : a)
        write(app / "a.catplugins" / path, data);
    auto put = [&](std::string name, Files files) {
        write(user / (name + ".catplugins"), zip_reader::store(files));
    };
    put("other", b);
    put("a", sample("a painter", "1.9.0"));
    put("latest", sample("A Painter", "1.10.0"));
    for (auto bad : {"assets/a.so", "assets/f.js", "assets/run.exe", "assets/c.py", "README", "assets/z.sh",
                     "assets/f.wasm"}) {
        auto files = a;
        files[bad] = "";
        rejects([&] { archiveFiles(zip_reader::store(files)); });
    }
    auto bad = b;
    bad["assets/evil.dll"] = "";
    put("bad", bad);
    for (auto name : {u8"中", R"(\u4e2d)"})
        put(name == std::string(u8"中") ? "raw" : "escaped", sample(name));
    auto z = zip_reader::store(b);
    auto payload = z.find("<svg ");
    assert(payload != std::string::npos);
    z[payload + 2] ^= 1;
    write(user / "crc.catplugins", z);
    auto traverse = zip_reader::store(b);
    for (size_t i = 0; (i = traverse.find("assets/a.svg", i)) != std::string::npos;)
        traverse.replace(i, 12, "../evilx.svg");
    rejects([&] { archiveFiles(traverse); });
    auto bomb = zip_reader::store(b);
    auto at = bomb.find("PK\1\2");
    assert(at != std::string::npos);
    bomb[at + 25] = char(255);
    rejects([&] { archiveFiles(bomb); });
    auto r = discover(app, user, {"zh-TW"}, false);
    for (auto &p : r->packs)
        if (!p.error.empty())
            std::cout << p.path << " " << p.error << "\n";
    assert(r->entries.size() == 2);
    auto key = Author("a painter", "https://example.org").packKey("same");
    auto h = r->find("p:" + key + ":ingredient/pepper");
    assert(h != invalid);
    assert((*r)[h].name == L"辣椒" && (*r)[h].description == L"English fallback");
    int failed = 0;
    for (auto &p : r->packs) {
        failed += !p.error.empty();
        if (p.path.filename() == "crc.catplugins")
            assert(p.error.find("CRC-32 mismatch") != std::string::npos);
        if (p.active && p.key == key)
            assert(!p.builtin && p.version.str() == "1.10.0");
    }
    assert(failed == 4);
    assert(configure(user, {{key, false}}));
    assert(discover(app, user, {}, false)->entries.size() == 1);
    auto exact = json_min::parse(
        R"({"author":{"name":"a painter","url":"https://example.org"},"pack":"same","target":"pepper"})");
    assert(overrideId(exact, "ingredient") == (*r)[h].id);
    auto overlay = [&](std::string name, std::string label) {
        auto files = sample(name);
        auto &manifest = files["manifest.json"];
        manifest.insert(manifest.find("\"morsel\""), "\"overrides\":" + exact.dump() + ",");
        files["strings/en-US.yaml"] = "name: " + label + "\nabout: Test\n";
        put(name, files);
        return Author(name, "https://example.org").packKey("same");
    };
    auto x = overlay("First", "Red"), y = overlay("Second", "Gold");
    assert(configure(user, {{key, true}, {x, true}, {y, true}}));
    r = discover(app, user, {}, false);
    auto original = r->find("p:" + key + ":ingredient/pepper");
    auto alias = r->find("p:" + x + ":ingredient/pepper");
    assert(alias != invalid && alias != original && r->slot(alias) == original);
    assert(r->of(Kind::ingredient).size() == 2 && (*r)[original].name == L"Gold");
    for (auto &[id, handle] : r->ids)
        assert((*r)[handle].id == id);
    assert(configure(user, {{key, true}, {y, true}, {x, true}}));
    r = discover(app, user, {}, false);
    assert((*r)[r->slot(r->find("p:" + y + ":ingredient/pepper"))].name == L"Red");
    // Only the bundled base may declare core IDs, even when a local replacement
    // has the official author and package ID.
    auto built = builtinDirectory();
    auto local = dir / "local";
    auto base = packageFiles(built / "core.catplugins");
    write(local / "core.catplugins", zip_reader::store(base, true));
    r = discover(built, local, {}, true);
    auto black = r->find("core:character/black-cat");
    auto copy = r->find("p:9567d56f144e/core:character/black-cat");
    assert(black != invalid && copy != invalid && black != copy && r->slot(copy) == black);
    assert(r->of(Kind::ingredient).size() == 33);
    for (auto gift : r->gifts)
        assert(gift != invalid && !(*r)[gift].free);
    std::cout << "Plugin discovery, isolation, versions and translations passed\n";
}
