#pragma once
#include "character.h"
#include "content_id.h"
#include <filesystem>
#include <memory>
#include <set>
#include <vector>
namespace catmesh {
struct Model;
}
namespace plugins {
enum class Kind { character, hat, wok, spatula, ingredient, staple, prop };
enum class Prop { box, tray, locked, sweat, sparkle, handle, spoon, count };
inline constexpr const char *propIds[] = {"foam-box",        "ingredient-tray", "locked-dish", "sweat-drop",
                                          "receipt-sparkle", "wok-handle",      "spoon-plain"};
enum class Style { plain, pumpkin, fish, cone, scallion, chili, crab, santa };
enum class Physical { solid, wet, powder };
enum class Wet { liquid, paste, oil, lard };
enum class Base { rigid, strand, ribbon };
struct NoodleProfile {
    static constexpr int segments = 12;
    using Rail = std::array<character::Point, segments + 1>;
    std::array<Rail, 6> rails{};
    float length = 0;
};
struct Version {
    std::array<unsigned, 3> parts{};
    explicit Version(std::string_view);
    Version() = default;
    std::string str() const;
    bool operator<(const Version &b) const { return parts < b.parts; }
};
struct Image {
    std::shared_ptr<const svg_asset::Asset> svg;
    std::shared_ptr<const std::string> png;
    std::array<float, 4> box{};
    explicit operator bool() const { return bool(svg) || bool(png); }
    float hatRadius() const {
        if (png)
            return 100 * std::hypot(1.f, box[3] / box[2]);
        return std::hypot(std::max(std::abs(box[0]), std::abs(box[0] + box[2])),
                          std::max(std::abs(box[1]), std::abs(box[1] + box[3])));
    }
};
struct Entry {
    ContentId id, target, cosmeticSkinFor;
    Kind kind = Kind::prop;
    std::wstring name, description;
    int price = 0, tier = 0, giftRegion = -1;
    bool free = true, alternate = false, meshArms = false, ballPaws = false;
    unsigned expressionInk = 0x2A2320;
    std::vector<int> whiskerParts;
    // The head fill and outline that follow the original rig around the ears.
    std::vector<int> earOutlineParts;
    // The same head fill and outline, this time for the ear sway alone: they hinge at the
    // ear root and leave the cheek alone. Kept apart from earOutlineParts because the rig
    // follow and the sway are separate features with separate switch-off points.
    std::vector<int> earSwayParts;
    // Alien cat's antenna stalks and tip balls hinge at their own roots. Named in the
    // manifest like the ears, because every character numbers its parts differently.
    std::vector<int> antennaSwayParts;
    std::shared_ptr<const character::Skin> rig;
    std::shared_ptr<const catmesh::Model> mesh;
    std::shared_ptr<const NoodleProfile> noodles;
    std::array<unsigned, 3> palette{0x262423, 0x100f0e, 0xffffff};
    Style style = Style::plain;
    Image art, back, detail, icon, tray, spoon;
    // Staples only: a main that is served threaded on a stick. The wok still draws the raw
    // `art` piece by piece; a served portion lays `servedArt` pieces along `skewerArt`
    // instead, so the cooked meat leaves the kitchen on bamboo skewers.
    Image skewerArt, servedArt, cookedArt;
    bool skewered = false;
    character::Point grip{};
    float scaleX = 1;
    // Hats only: the mesh shape that marks the hat's face opening. The wearer's head is not
    // painted above that shape's top edge, so ears never poke out past a covering hood.
    // Negative leaves the head whole.
    int earMask = -1;
    // Hats only: the mesh shapes that make up the hat's own gaze. They slide with the
    // wearer's aim, so a face painted onto a hood looks around instead of staring past the
    // player. Empty leaves every shape where the mesh stores it.
    std::vector<int> gazeParts;
    // Hats only: a shape from the back pass that the front pass owes as well. A hood's face
    // opening can cut its outer layer away without cutting the lining that sits behind that
    // layer; drawn only in the back pass, the lining ends up under the wearer, so the
    // opening shows skin instead of the inside of the hat. Negative asks for nothing.
    int frontBacking = -1;
    // Characters only: the mesh shapes this body keeps in front of whatever hat it wears,
    // such as antennae growing out of the skull. They are painted again once the hat's near
    // layer is down, so a hood never swallows them. Empty leaves the usual order.
    std::vector<int> overHat;
    Physical physical = Physical::solid;
    Wet wet = Wet::liquid;
    bool seasoning = false, nonRice = true;
    unsigned color = 0xaaaaaa, tint = 0;
    float strength = 0;
    std::set<std::string> tags;
    int frontStart=0; bool grain=false,lightTint=false,subtle=false,fixedSpots=false; unsigned mound=0xF4DBA2; float trayScale=1.4f; int trayOrder=100; bool sparse=false; unsigned mark=0; int group = 2, stride = 1;
    float displayScale=1.f;
    bool fine = false, egg = false, vegetable = false, meat = false, scallion = false, seafood = false;
    Base base = Base::rigid;
    // Seasonings count toward one stall's flavour group; -1 is a plain topping that belongs to none.
    int seasonGroup = -1;
    // Staples: 0 rice/noodle, 1 wrapper skin, 2 non-staple main (tofu, skewer).
    int stapleKind = 0;
    // Wrapper skins only: 0 none, 1 wonton skin, 2 dumpling skin.
    int wrapperType = 0;
    // Non-staple mains only: the single stall that admits them (griddle or grill).
    int stapleStall = -1;
};
struct PackInfo {
    std::filesystem::path path;
    std::string key, error, license;
    Author author;
    Version version;
    std::wstring name, description;
    bool builtin = false, core = false, enabled = true, active = false, shadowed = false;
};
struct Pack {
    PackInfo info;
    std::vector<Entry> entries;
};
struct Preference {
    std::string key;
    bool enabled = true;
};
struct ContentRegistry {
    std::shared_ptr<const character::Skin> baseRig;
    Image baseWok;
    std::vector<PackInfo> packs;
    std::vector<Preference> preferences;
    std::filesystem::path directory;
    std::vector<Entry> entries;
    std::map<ContentId, Handle, std::less<>> ids;
    // Every declaration has an ID. Overrides share one shelf and save slot with their target.
    std::vector<Handle> slots;
    std::array<std::vector<Handle>, 7> groups;
    std::array<Handle, size_t(Prop::count)> props{};
    std::array<Handle, 4> defaults{};
    std::array<Handle, 4> gifts{};
    std::vector<int> local;
    Handle find(std::string_view id) const {
        auto it = ids.find(id);
        return it == ids.end() ? invalid : it->second;
    }
    Handle slot(Handle h) const { return h == invalid ? invalid : slots.at(h); }
    Handle resolve(std::string_view id) const { return slot(find(id)); }
    const Entry &operator[](Handle h) const { return entries.at(h); }
    const std::vector<Handle> &of(Kind kind) const { return groups[size_t(kind)]; }
    const Entry &at(Kind k, int i) const { return entries.at(of(k).at(i)); }
    const Image &prop(Prop p) const { return entries.at(props[size_t(p)]).art; }
    void add(const std::vector<Entry> &entries);
    void finish(bool game);
};
// Desktop hosts share one immutable snapshot. Reload happens between input events.
const ContentRegistry &content();
bool hasDirectory(const std::filesystem::path&);
void install(std::shared_ptr<const ContentRegistry>);
std::shared_ptr<const ContentRegistry> snapshot();
} // namespace plugins
