#pragma once
#include "character_art.h"
#include "serving_overlay.h"
#include <cstring>
#include <optional>
#if defined(CATSWOK_DIAG) && CATSWOK_DIAG
#include <cstdlib>
#include <map>
#endif

namespace art {
// The tray shelf is around nine hundred small pieces drawn with a few thousand GDI+ calls
// every frame, which measured as more than half of a frame at 140% scale. A tray only changes
// when it is scooped from, poked or dragged, so every tray keeps its own little raster and the
// shelf keeps one raster built from those: an unchanged frame costs a single blit, and a frame
// where one tray animates repaints that one tray instead of the whole shelf.
struct TraySprite {
#if defined(_WIN32)
    std::unique_ptr<drawing::Bitmap> image;
#endif
    unsigned long long stamp = 0;
    int x = 0, y = 0, w = 0, h = 0; // device pixels of the surface this was built for
};

struct TrayLayer {
#if defined(_WIN32)
    std::unique_ptr<drawing::Bitmap> sheet;
    std::vector<TraySprite> sprites;
    bool broken = false; // an allocation failed: stop caching and paint live from now on
#endif
    unsigned long long stamp = 0; // the shelf raster's stamp
    int width = 0, height = 0;    // raster pixels of the surface it was built for
};

#if defined(CATSWOK_DIAG) && CATSWOK_DIAG
// Temporary: lets a diagnostic build drop one layer at a time so the frame cost can be
// attributed by process CPU time alone, without in-process timers (whose clock proved
// unreliable on this machine).
inline bool skipped(const char *layer) {
    static std::map<const char *, bool> seen;
    const auto found = seen.find(layer);
    if (found != seen.end()) return found->second;
    const bool value = std::getenv(layer) != nullptr;
    seen[layer] = value;
    return value;
}
#endif

// A butterfly lands on the cat's crown once it is deeply asleep, turns side-on as it settles,
// then fans its wings slowly. Shapes, colours and timing are the v0.1.17 artwork, kept as-is so
// what came back is the same insect and not a redraw.
inline float butterflyPerchHeight(const plugins::Entry *hat) {
    if (!hat)
        return 70;
    // Where each hat's crown line sits in scene coordinates, measured with
    // .artifacts/probe/hats_top_probe.cpp, plus fourteen units for the butterfly's own half
    // height, so it rests on the hat instead of hovering above it. A bare head perches highest.
    struct Perch {
        const char *slug;
        float y;
    };
    static constexpr Perch perches[] = {
        {"hat/pumpkin-cap", 30},       {"hat/pumpkin-cap-mesh", 30},  {"hat/apple-hood", 24},
        {"hat/duck-hood", 23},         {"hat/chili-crown", 30},       {"hat/chili-crown-mesh", 75},
        {"hat/scallion-hood", 32},     {"hat/scallion-hood-mesh", 32},
        {"hat/crab-crown", 45},        {"hat/crab-crown-mesh", 45},   {"hat/recovery-cone", 51},
        {"hat/recovery-cone-mesh", 51}, {"hat/straw-hat", 46},        {"hat/fried-egg", 55},
        {"hat/santa-hat", 10},
    };
    for (const auto &perch : perches) {
        const std::string &id = hat->id;
        const size_t length = std::strlen(perch.slug);
        if (id.size() >= length && id.compare(id.size() - length, length, perch.slug) == 0)
            return perch.y;
    }
    return 70;
}

inline void sleepingButterfly(Graphics &g, const HeadSurface &head, const Motion &m,
                              const plugins::Entry *hat) {
    const float t = m.cat.butterfly;
    if (t <= 0)
        return;
    const PointF perch = head.rim(faceX, butterflyPerchHeight(hat));
    // Fly in from the upper right along an arc, then swing from facing the viewer to side-on
    // as the wings come to rest.
    const float travel = 1 - t, ease = travel * travel * (3 - 2 * travel);
    const float x = perch.X + 96 * ease, y = perch.Y - 6 - 35 * std::sin(travel * 3.14159265f) + 7 * ease;
    const float flap = .28f + .72f * std::abs(std::sin(float(m.now) * 15));
    float sideView = std::clamp((t - .60f) / .40f, 0.f, 1.f);
    sideView = sideView * sideView * (3 - 2 * sideView);
    const auto blend = [&](float ax, float ay, float bx, float by) {
        return PointF{ax + (bx - ax) * sideView, ay + (by - ay) * sideView};
    };
    ScopedGraphicsState state(g);
    g.TranslateTransform(x, y);
    g.RotateTransform(-12 * travel + 90 * sideView);
    g.ScaleTransform(1.25f, 1.25f);
    // Both wing silhouettes share the thorax anchor throughout the turn.
    const PointF root{0, 0};
    for (int side : {-1, 1}) {
        const float wingOffset = side < 0 ? 2.5f : 0.f;
        const float flutter = t >= .999f ? .45f * std::sin(float(m.now) * 2.3f) : 0.f;
        GraphicsPath wings;
        const auto top = blend(side * 12 * flap, -12, -11 + wingOffset + flutter, -12);
        const auto waist = blend(side * 11 * flap, 1, -10, 1);
        const auto bottom = blend(side * 8 * flap, 11, -8 + wingOffset, 11);
        wings.AddBezier(root, blend(side * 3 * flap, -8, -3, -8), blend(side * 8 * flap, -15, -7 + wingOffset + flutter, -15), top);
        wings.AddBezier(top, blend(side * 22 * flap, -14, -21 + wingOffset + flutter, -14), blend(side * 18 * flap, -2, -18 + wingOffset, -2), waist);
        wings.AddBezier(waist, blend(side * 17 * flap, 3, -17 + wingOffset, 3), blend(side * 16 * flap, 13, -16 + wingOffset, 13), bottom);
        wings.AddBezier(bottom, blend(side * 3 * flap, 14, -3, 14), blend(side * flap, 4, -1, 4), root);
        shape(g, wings, side < 0 ? 0xE9A044 : 0xFFBF54, 0x805432, 1.3f);
        const auto veinB = blend(side * 10 * flap, -7, -10 + wingOffset, -7);
        line(g, 0xCF8737, 1, root.X, root.Y, veinB.X, veinB.Y);
        const auto hindVein = blend(side * 7 * flap, 7, -7 + wingOffset, 7);
        line(g, 0xCF8737, .8f, root.X, root.Y, hindVein.X, hindVein.Y);
    }
    const PointF tip{0, -6};
    GraphicsPath abdomen;
    abdomen.AddBezier(-1.6f, 1.f, -2.f, 5.f, -1.2f, 11.f, 0.f, 12.f);
    abdomen.AddBezier(0.f, 12.f, 1.2f, 11.f, 2.f, 5.f, 1.6f, 1.f);
    abdomen.CloseFigure();
    shape(g, abdomen, 0x534251, 0x534251, .5f);
    line(g, 0x534251, 3.8f, 0, 2, 0, -3.5f);
    line(g, 0x534251, 2.6f, 0, -3.5f, tip.X, tip.Y);
    SolidBrush butterflyHead(rgb(0x534251));
    g.FillEllipse(&butterflyHead, tip.X - 1.6f, tip.Y - 1.6f, 3.2f, 3.2f);
    const PointF a{-4, -11}, b{4, -11};
    line(g, 0x534251, .9f, tip.X, tip.Y, a.X, a.Y);
    line(g, 0x534251, .9f, tip.X, tip.Y, b.X, b.Y);
    // The original passed 0..1 where the helper expects 0..255, so these two abdomen lines
    // never showed. Drawn at a readable weight they only appear in the side-on view.
    if (sideView > 0) {
        const BYTE alpha = static_cast<BYTE>(120 * sideView);
        line(g, 0x534251, 1, 1, 0, 4, 2, alpha);
        line(g, 0x534251, 1, -2, -2, 4, -3, alpha);
    }
}

class SceneFrame {
    using IdleAction = kitchen::CatPose::IdleAction;

public:
    SceneFrame(Graphics& graphics, const Game& game, const Motion& motion, NoodleVisuals* noodles,
               const character::Skin& skin, TrayLayer* trayLayer = nullptr, int rasterW = 0, int rasterH = 0)
        : graphics(graphics), game(game), motion(motion), noodles(noodles), skin(skin), layout(game),
          trayLayer(trayLayer), rasterW(rasterW), rasterH(rasterH),
          idle(game.paused ? IdleAction::none : motion.cat.idleAction),
          idleWeight(game.paused ? 0 : motion.cat.idleWeight), idleTray(pokedTray()),
          spoonAge(float(motion.now - motion.scoopStart)), scooping(spoonAge >= 0 && spoonAge < .30f),
          brace(motion.bracePulse()) {}

    void draw() const {
        if (noodles && !game.paused)
            noodles->update(motion, game.potStaples);
        graphics.SetSmoothingMode(SmoothingModeAntiAlias);
        graphics.SetPixelOffsetMode(PixelOffsetModeHighQuality);
        graphics.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
        GraphicsPath face;
        // The shelf goes down first so the cat covers any tray the player parks on top of it.
        // It still paints under the kitchen transform, so its sprites stay in device pixels.
#if defined(CATSWOK_DIAG) && CATSWOK_DIAG
        if (!skipped("CATSWOK_SKIP_TRAYS"))
#endif
        drawShelf();
#if defined(CATSWOK_DIAG) && CATSWOK_DIAG
        if (!skipped("CATSWOK_SKIP_CAT"))
#endif
        drawCharacter(face);
        drawKitchen(face);
#if defined(CATSWOK_DIAG) && CATSWOK_DIAG
        if (!skipped("CATSWOK_SKIP_PAN"))
#endif
        drawSaucepan();
#if defined(CATSWOK_DIAG) && CATSWOK_DIAG
        if (!skipped("CATSWOK_SKIP_ARMS"))
#endif
        drawArmsOverPot();
        // The butterfly is the topmost thing in the scene. Headwear paints a near layer over the
        // cat, the forelegs and the pot go on afterwards, and any of them could reach the crown,
        // so it is drawn last instead of with the cat.
        if (!game.paused) {
            const HeadSurface head(motion, skin);
            const auto hat = game.inventory.slot(plugins::Kind::hat);
            sleepingButterfly(graphics, head, motion, hat == plugins::invalid ? nullptr : &(*game.registry)[hat]);
        }
#if defined(CATSWOK_DIAG) && CATSWOK_DIAG
        if (skipped("CATSWOK_SKIP_OVERLAY")) return;
#endif
        // The pot now sits where the progress panels are, so the panels paint over it.
        ScopedGraphicsState prompts(graphics);
        Matrix kitchenToScene;
        kitchenTransform(kitchenToScene);
        graphics.MultiplyTransform(&kitchenToScene);
        ServingOverlay(graphics, game, motion).draw();
    }

private:
    Graphics& graphics;
    const Game& game;
    const Motion& motion;
    NoodleVisuals* noodles;
    const character::Skin& skin;
    // The mesh hood, kept from drawCharacter so the forelegs can stay out of it. Hood and
    // arms form a loop in the painter's order (hands in front of the wok, wok in front of
    // the hem, hem in front of the shoulders), so the arms are drawn last and are simply
    // not painted where the hood is.
    mutable std::unique_ptr<MeshDrawing> hood;
    mutable Matrix hoodPose;
    // The wearer's own mesh drawing, and the shapes it keeps in front of the hat. They are
    // laid back over the hood's near layer, so antennae and the like are never swallowed.
    mutable std::unique_ptr<MeshDrawing> bodyDrawing;
    mutable std::vector<int> overHat;
    // Where the forelegs were painted this frame, so the part of an arm the soup pot covers
    // can be painted back over the pot afterwards.
    mutable PointF pawGrip[2], pawRoot[2];
    mutable bool pawsPainted = false;
    // The lining the hood's near layer repeats behind its own face opening, so the opening
    // shows the inside of the hat and not the wearer. Negative means the hat needs none.
    mutable int hoodBacking = -1;
    const plugins::Entry& equipped(plugins::Kind kind)const{return (*game.registry)[game.inventory.slot(kind)];}
    const plugins::Entry& body()const{return equipped(plugins::Kind::character);}
    TrayLayout layout;
    TrayLayer* trayLayer;
    int rasterW, rasterH;
    IdleAction idle;
    float idleWeight;
    int idleTray;
    float spoonAge;
    bool scooping;
    float brace;

    int pokedTray() const {
        int nearestTray = -1;
        float nearest = 10000;
        if (idle == IdleAction::pokeLeft || idle == IdleAction::pokeRight) {
            const bool left = idle == IdleAction::pokeLeft;
            const kitchen::Vec root{left ? 134.f : 246.f, 186};
            for (int id : layout.order)
                if (game.displayed(id) && isSeasoning(id) == left) {
                    const float distance = (layout.trays[id].center - root).length();
                    if (distance < nearest) {
                        nearestTray = id;
                        nearest = distance;
                    }
                }
        }
        return nearestTray;
    }
    bool spoonInside(int id) const { return !scooping || id != motion.scoopKind; }
    float trayNudge(int id) const { return id == idleTray ? motion.cat.idleTap : 0.f; }
    void paintTray(Graphics& target, int id) const {
        brickTray(target, layout.positions[id], id, game.biasedIngredient(id), game.biasChance,
                  spoonInside(id), trayNudge(id), false, false, motion.trayArrangements[id]);
    }
    void paintShelf(Graphics& target) const {
        for (int id : layout.order)
            if (game.displayed(id)) paintTray(target, id);
    }
    // Everything one tray's sprite depends on, packed into one value.
    unsigned long long trayStamp(int id) const {
        unsigned long long h = 1469598103934665603ull;
        auto mix=[&](unsigned long long v){h^=v;h*=1099511628211ull;};
        mix(unsigned(rasterW)); mix(unsigned(rasterH)); mix(unsigned(id));
        mix(reinterpret_cast<std::uintptr_t>(game.registry.get()));
        mix(game.biasedIngredient(id)?1u:0u); mix(unsigned(game.biasChance));
        mix(motion.trayArrangements[id]);
        const auto& p=layout.positions[id];
        mix(unsigned(p.gx)+64u); mix(unsigned(p.gy)+64u); mix(unsigned(p.layer)); mix(unsigned(p.flipped));
        mix(spoonInside(id)?1u:0u);
        const float nudge=trayNudge(id);
        std::uint32_t bits=0;
        std::memcpy(&bits,&nudge,sizeof bits);
        mix(bits);
        return h;
    }
    // Everything the shelf raster depends on: the trays themselves plus which ones show, in
    // which order, and at what surface size.
    unsigned long long shelfStamp() const {
        unsigned long long h = 1469598103934665603ull;
        auto mix=[&](unsigned long long v){h^=v;h*=1099511628211ull;};
        mix(unsigned(rasterW)); mix(unsigned(rasterH)); mix(unsigned(layout.page));
        for (int id : layout.order) {
            if (!game.displayed(id)) continue;
            mix(unsigned(id)); mix(trayStamp(id));
        }
        return h;
    }
    // The device-pixel rectangle one tray paints into, padded so the pile, the spoon and the
    // bias dot above the back rim are never clipped by the sprite's own edge.
    bool trayBox(int id, const Matrix& toDevice, Rect& box) const {
        float x0=1e9f,y0=1e9f,x1=-1e9f,y1=-1e9f;
        for (const auto& face : trayFaces(layout.positions[id]))
            for (const auto& point : face) {
                x0=std::min(x0,point.x); x1=std::max(x1,point.x);
                y0=std::min(y0,point.y); y1=std::max(y1,point.y);
            }
        x0-=56.f; x1+=56.f; y0-=84.f; y1+=56.f;
        // Map the padded box through the live transform by hand: the MinGW GDI+ header only
        // offers the single-space TransformPoints overload.
        REAL elements[6];
        if (toDevice.GetElements(elements)!=Ok) return false;
        const PointF corners[4]={
            {elements[0]*x0+elements[2]*y0+elements[4],elements[1]*x0+elements[3]*y0+elements[5]},
            {elements[0]*x1+elements[2]*y0+elements[4],elements[1]*x1+elements[3]*y0+elements[5]},
            {elements[0]*x0+elements[2]*y1+elements[4],elements[1]*x0+elements[3]*y1+elements[5]},
            {elements[0]*x1+elements[2]*y1+elements[4],elements[1]*x1+elements[3]*y1+elements[5]}};
        float left=1e9f,top=1e9f,right=-1e9f,bottom=-1e9f;
        for (const auto& corner : corners) {
            left=std::min(left,corner.X); right=std::max(right,corner.X);
            top=std::min(top,corner.Y); bottom=std::max(bottom,corner.Y);
        }
        const int l=int(std::floor(left))-1, t=int(std::floor(top))-1;
        const int r=int(std::ceil(right))+1, b=int(std::ceil(bottom))+1;
        if (r<=l || b<=t || r-l>8192 || b-t>8192) return false;
        box=Rect(l,t,r-l,b-t);
        return true;
    }
    bool buildSprite(TraySprite& sprite, int id, const Matrix& toDevice) const {
        Rect box;
        if (!trayBox(id,toDevice,box)) return false;
        auto image=std::make_unique<drawing::Bitmap>(box.Width,box.Height,PixelFormat32bppPARGB);
        if (image->GetLastStatus()!=Ok) return false;
        {
            Graphics spriteGraphics(image.get());
            spriteGraphics.SetSmoothingMode(SmoothingModeAntiAlias);
            spriteGraphics.SetPixelOffsetMode(PixelOffsetModeHighQuality);
            // Same device transform as the live path, shifted by a whole number of pixels, so
            // the sprite is the exact pixels the tray would have painted in place.
            REAL elements[6];
            if (toDevice.GetElements(elements)!=Ok) return false;
            Matrix pose(elements[0],elements[1],elements[2],elements[3],elements[4],elements[5]);
            pose.Translate(float(-box.X),float(-box.Y),MatrixOrderAppend);
            spriteGraphics.SetTransform(&pose);
            paintTray(spriteGraphics,id);
            spriteGraphics.Flush(FlushIntentionSync);
        }
        sprite.image=std::move(image);
        sprite.stamp=trayStamp(id);
        sprite.x=box.X; sprite.y=box.Y; sprite.w=box.Width; sprite.h=box.Height;
        return true;
    }
    bool composeShelf() const {
        if (!trayLayer) return false;
        if (!trayLayer->sheet || trayLayer->width!=rasterW || trayLayer->height!=rasterH) {
            auto sheet=std::make_unique<drawing::Bitmap>(rasterW,rasterH,PixelFormat32bppPARGB);
            if (sheet->GetLastStatus()!=Ok) return false;
            trayLayer->sheet=std::move(sheet);
            trayLayer->width=rasterW; trayLayer->height=rasterH;
        }
        Graphics sheet(trayLayer->sheet.get());
        sheet.Clear(Color(0,0,0,0));
        for (int id : layout.order) {
            if (!game.displayed(id)) continue;
            const auto& sprite=trayLayer->sprites[id];
            if (!sprite.image) continue;
            sheet.DrawImage(sprite.image.get(),RectF(float(sprite.x),float(sprite.y),float(sprite.w),float(sprite.h)),
                            0,0,float(sprite.w),float(sprite.h),UnitPixel);
        }
        return true;
    }
    void blitShelf() const {
        ScopedGraphicsState state(graphics);
        graphics.ResetTransform();
        graphics.DrawImage(trayLayer->sheet.get(), RectF(0,0,float(rasterW),float(rasterH)),
                           0,0,float(rasterW),float(rasterH),UnitPixel);
    }
    void blitSprites() const {
        ScopedGraphicsState state(graphics);
        graphics.ResetTransform();
        for (int id : layout.order) {
            if (!game.displayed(id)) continue;
            const auto& sprite=trayLayer->sprites[id];
            if (!sprite.image) continue;
            graphics.DrawImage(sprite.image.get(),RectF(float(sprite.x),float(sprite.y),float(sprite.w),float(sprite.h)),
                               0,0,float(sprite.w),float(sprite.h),UnitPixel);
        }
    }
    void drawTrays() const {
#if defined(_WIN32)
        // A tray that animates (scoop, idle poke, drag) repaints only its own sprite, and the
        // shelf raster is rebuilt from the sprites once the animation is over.
        if (trayLayer && !trayLayer->broken && rasterW > 0 && rasterH > 0) {
            Matrix toDevice;
            graphics.GetTransform(&toDevice);
            auto& sprites=trayLayer->sprites;
            if (int(sprites.size())<ingredientCount()) sprites.resize(ingredientCount());
            bool rebuilt=false;
            for (int id : layout.order) {
                if (!game.displayed(id)) continue;
                auto& sprite=sprites[id];
                Rect box;
                const bool usable=trayBox(id,toDevice,box);
                if (usable && (!sprite.image || sprite.stamp!=trayStamp(id) || sprite.x!=box.X ||
                               sprite.y!=box.Y || sprite.w!=box.Width || sprite.h!=box.Height)) {
                    if (!buildSprite(sprite,id,toDevice)) { trayLayer->broken=true; break; }
                    rebuilt=true;
                }
            }
            if (!trayLayer->broken) {
                if (rebuilt) {
                    // Mid-animation frames skip the shelf raster: blitting the sprites straight
                    // to the surface is cheaper than clearing and refilling the whole sheet.
                    blitSprites();
                    trayLayer->stamp=0;
                } else {
                    const unsigned long long stamp=shelfStamp();
                    if (trayLayer->stamp!=stamp || !trayLayer->sheet) {
                        if (!composeShelf()) { trayLayer->broken=true; paintShelf(graphics); return; }
                        trayLayer->stamp=stamp;
                    }
                    blitShelf();
                }
                return;
            }
        }
#endif
        paintShelf(graphics);
    }
    // Trays under their own kitchen transform, drawn before the cat so the cat stays on top.
    void drawShelf() const {
        ScopedGraphicsState state(graphics);
        Matrix kitchenToScene;
        kitchenTransform(kitchenToScene);
        graphics.MultiplyTransform(&kitchenToScene);
        drawTrays();
    }
    void drawCharacter(GraphicsPath& face) const {
        const HeadSurface head(motion, skin);
        head.outline(face);
        hoodPose.Reset();
        hoodPose.Translate(skin.points[character::seat].x, skin.points[character::seat].y);
        hoodPose.Scale(1.f + .022f * brace, 1.f - .033f * brace);
        hoodPose.Translate(-skin.points[character::seat].x, -skin.points[character::seat].y);
        const auto hat = game.inventory.slot(plugins::Kind::hat);
        const plugins::Entry *worn = hat == plugins::invalid ? nullptr : &(*game.registry)[hat];
        {
            ScopedGraphicsState bracing(graphics);
            graphics.MultiplyTransform(&hoodPose);
            hoodBacking = worn ? worn->frontBacking : -1;
            overHat = body().overHat;
            bodyDrawing.reset();
            hood=dressedCat(graphics,body(),worn,game.paused,head,face,motion.springs[0],motion.springs[1],true,&bodyDrawing);
        }
        face.Transform(&hoodPose);
        drawEffort(head);
    }
    void drawEffort(const HeadSurface& head) const {
        const float sweatAge = float(motion.now - motion.lastEffort);
        if (sweatAge >= 0 && sweatAge < .40f && !game.paused) {
            for (int side : {-1, 1})
                for (int n = 0; n < 2; ++n) {
                    float t = (sweatAge - n * .065f) / .33f;
                    if (t < 0 || t >= 1)
                        continue;
                    auto at = head.rim(faceX + side * 76, 82 + n * 13);
                    float x = at.X + side * (8 + 25 * t), y = at.Y - 17 * t + 11 * t * t;
                    ScopedGraphicsState droplet(graphics);
                    graphics.TranslateTransform(x, y);
                    graphics.RotateTransform(side * (55.f + n * 14));
                    graphics.ScaleTransform(1.f - .6f * t, 1.f - .6f * t);
                    image(graphics,game.registry->prop(plugins::Prop::sweat),255,10);
                }
        }
    }
    // The kitchen pass runs at 92% around the pot so the counter sits behind the cat.
    // Written once because the forelegs have to name the same mapping again.
    static void kitchenTransform(Matrix& m) {
        m.Translate(faceX, 240);
        m.Scale(kitchenSceneScale, kitchenSceneScale);
        m.Translate(-faceX, -218);
    }
    void drawKitchen(GraphicsPath& face) const {
        ScopedGraphicsState kitchenState(graphics);
        Matrix kitchenToScene;
        kitchenTransform(kitchenToScene);
        graphics.MultiplyTransform(&kitchenToScene);
        kitchenToScene.Invert();
        face.Transform(&kitchenToScene);
        const auto& wokAppearance=equipped(plugins::Kind::wok);
        const Bowl bowl(motion, wokAppearance);
        const auto pose = motion.wokPose();
        Matrix panPose;
        panPose.Translate(pose.center.x, pose.center.y);
        panPose.Rotate(pose.angle * 57.2957795f);
        panPose.Translate(-190, -218);

#if defined(CATSWOK_DIAG) && CATSWOK_DIAG
        if (!skipped("CATSWOK_SKIP_WOK"))
#endif
        drawWok(bowl, wokAppearance, panPose);
        const float x = pose.center.x;
        const float y = pose.center.y + 28;
        // The arms go down whole, then the hood's near layer is painted over them, so the hem
        // keeps its own antialiased edge instead of the stair steps a clipped arm leaves.
#if defined(CATSWOK_DIAG) && CATSWOK_DIAG
        if (!skipped("CATSWOK_SKIP_FORELEGS"))
#endif
        drawForelegs(bowl, pose, panPose, face, x, y);
        if (hood) {
            ScopedGraphicsState over(graphics);
            graphics.MultiplyTransform(&kitchenToScene); // kitchen -> scene
            graphics.MultiplyTransform(&hoodPose);       // -> hood art
            hood->drawFront(graphics, hoodBacking);
            // Whatever the wearer keeps in front of its hat goes back on top of that layer.
            if (bodyDrawing)
                for (int part : overHat)
                    bodyDrawing->drawPart(graphics, part);
        }
        // Food that stays in the wok is clipped to its mouth; only the flight is free.
        GraphicsPath mouth;
        bowl.mouth(mouth);
        mouth.Transform(&panPose);
#if defined(CATSWOK_DIAG) && CATSWOK_DIAG
        if (!skipped("CATSWOK_SKIP_FOOD")) {
#endif
        rice(graphics, motion, game, FoodLayer::exposed, noodles, &mouth);
        wrappedDumplings(graphics, motion, game, &mouth);
        drawSprinkles(x, y);
        rice(graphics, motion, game, FoodLayer::inAir, noodles);
#if defined(CATSWOK_DIAG) && CATSWOK_DIAG
        }
#endif
#if defined(CATSWOK_DIAG) && CATSWOK_DIAG
        if (!skipped("CATSWOK_SKIP_CUES"))
#endif
        drawWokCues(bowl, panPose, x, y);
    }
    // The soup pot sits beside the wok. A boiled dish is only judged when it leaves the wok;
    // it is paid for and shown in the serving box once the pot has finished.
    void drawSaucepan() const {
        const auto& pot = sceneProp("core:prop/saucepan");
        if (!game.ownsSaucepan() || !pot.svg)
            return;
        const float cx = saucepanSpot.x, cy = saucepanSpot.y;
        const float scale = saucepanWidth / std::max(1.f, pot.box[2]);
        {
            ScopedGraphicsState state(graphics);
            graphics.TranslateTransform(cx, cy);
            graphics.ScaleTransform(scale, scale);
            graphics.TranslateTransform(-pot.box[0] - pot.box[2] / 2, -pot.box[1] - pot.box[3] / 2);
            svg_asset::render(graphics, *pot.svg);
        }
        if (game.soupRemaining <= 0)
            return;
        if (game.soupWaiting())
            boilInPot();
        const auto& steam = sceneProp("core:prop/saucepan-steam");
        for (int n = 0; n < 3; ++n) {
            const float t = float(std::fmod(motion.now * .9 + n * .33, 1.0));
            if (!steam.svg)
                break;
            ScopedGraphicsState state(graphics);
            graphics.TranslateTransform(cx - 18 + n * 18, cy - 26 - 22 * t);
            graphics.ScaleTransform(.5f, .5f);
            svg_asset::render(graphics, *steam.svg, BYTE(200 * (1 - t)));
        }
        const std::wstring label = msg::saucepanBoiling.format(int(std::ceil(game.soupRemaining)));
        ui_font::TextFont font(label, 12, true);
        SolidBrush inkBrush(rgb(0x715B39));
        graphics.DrawString(label.c_str(), -1, &font.font, PointF(cx - 30, cy + 30), &inkBrush);
        if(game.queuedSoups()){
            const auto queued=msg::saucepanQueued.format(game.queuedSoups());
            ui_font::TextFont queueFont(queued,11,true);
            graphics.DrawString(queued.c_str(),-1,&queueFont.font,PointF(cx-30,cy+47),&inkBrush);
        }
    }
    // The pot's mouth in its own art units, and the same mouth in scene units. The pot boils
    // the dish that just left the wok, so its pieces have to be drawn inside this opening.
    static constexpr float potMouthX = 287.f, potMouthY = 100.5f, potMouthRX = 124.f, potMouthRY = 54.5f;
    void potMouth(GraphicsPath& path) const {
        const auto& pot = sceneProp("core:prop/saucepan");
        const float scale = saucepanWidth / std::max(1.f, pot.box[2]);
        Matrix toScene;
        toScene.Translate(saucepanSpot.x, saucepanSpot.y);
        toScene.Scale(scale, scale);
        toScene.Translate(-pot.box[0] - pot.box[2] / 2, -pot.box[1] - pot.box[3] / 2);
        path.AddEllipse(potMouthX - potMouthRX, potMouthY - potMouthRY, potMouthRX * 2, potMouthRY * 2);
        path.Transform(&toScene);
        RectF bounds;
        path.GetBounds(&bounds);
        // Food may ride up over the back rim, but it never shows past the pot's sides or
        // below its front lip.
        path.SetFillMode(FillModeWinding);
        path.AddRectangle(RectF(bounds.X, bounds.Y - 200.f, bounds.Width, 200.f + bounds.Height * .5f));
    }
    // The pot's front wall in scene units: everything below the front lip of its opening. The
    // heap is painted first and this wall goes back over it, so the bottom row of pieces only
    // shows its tops, the way food sits behind the rim of a pot.
    void potFrontWall(GraphicsPath& path) const {
        const auto& pot = sceneProp("core:prop/saucepan");
        const float scale = saucepanWidth / std::max(1.f, pot.box[2]);
        const float mx = saucepanSpot.x + (potMouthX - pot.box[0] - pot.box[2] / 2) * scale;
        const float my = saucepanSpot.y + (potMouthY - pot.box[1] - pot.box[3] / 2) * scale;
        const float rx = potMouthRX * scale, ry = potMouthRY * scale;
        const float left = saucepanSpot.x - saucepanWidth / 2 - 2, right = saucepanSpot.x + saucepanWidth / 2 + 2;
        const float bottom = saucepanSpot.y + saucepanHeight / 2 + 4;
        // Below the front lip inside the opening, and below the rim's own height beside it, so
        // a bottom piece that hangs over the side sits behind the pot's wall instead of on it.
        path.AddArc(RectF(mx - rx, my - ry, rx * 2, ry * 2), 0, 180);
        path.AddLine(mx - rx, my, left, my);
        path.AddLine(left, my, left, bottom);
        path.AddLine(left, bottom, right, bottom);
        path.AddLine(right, bottom, right, my);
        path.AddLine(right, my, mx + rx, my);
        path.CloseFigure();
    }
    // The dish that just left the wok boils here, piled exactly the way the takeaway box piles
    // it: the same heap at the same size, so nothing is scaled down and nothing is cut off.
    // The pot's own front wall is painted back over the foot of that heap, which leaves the
    // bottom pieces showing only their tops and lets everything above them ride over the rim.
    void boilInPot() const {
        const auto& pot = sceneProp("core:prop/saucepan");
        const float scale = saucepanWidth / std::max(1.f, pot.box[2]);
        const float mx = saucepanSpot.x + (potMouthX - pot.box[0] - pot.box[2] / 2) * scale;
        const float my = saucepanSpot.y + (potMouthY - pot.box[1] - pot.box[3] / 2) * scale;
        const float rx = potMouthRX * scale, ry = potMouthRY * scale;
        const float t = float(motion.now);
        // The broth the pieces are cooking in, lighter than the pot's own dark interior.
        {
            ScopedGraphicsState state(graphics);
            GraphicsPath mouth;
            potMouth(mouth);
            graphics.SetClip(&mouth, CombineModeIntersect);
            SolidBrush broth(rgb(0xD9A868));
            graphics.FillEllipse(&broth, mx - rx * .92f, my - ry * .75f, rx * 1.84f, ry * 1.5f);
            SolidBrush sheen(rgb(0xF2CB8E, BYTE(120)));
            graphics.FillEllipse(&sheen, mx - rx * .62f, my - ry * .65f, rx * .83f, ry * .35f);
        }
        // The served heap itself, sitting in the pot and riding the simmer. The pot is not as
        // wide as the box, so the heap is squeezed to its opening and stands taller instead of
        // spreading out. Its foot goes below the front lip, so the wall painted back afterwards
        // leaves it peeking out.
        {
            ScopedGraphicsState food(graphics);
            // The heap drops into the pot at the moment the dish is judged, and springs as it
            // lands. The serving box shows the same heap only once the boil has finished.
            const auto pop = servingPop(float(motion.now - motion.potLandedAt));
            graphics.TranslateTransform(mx, my + ry * .55f + std::sin(t * 2.6f) * .8f);
            graphics.ScaleTransform(pop.x, pop.y);
            const auto sizes = Game::platedWrapSizes(game.soupWrapped, game.soupWrapSize);
            boxedFood(graphics, game.soupPortions, &motion.soupToppings, game.soupStaples, 11, true,
                      rx * .95f / 56.f, float(game.soupBlend), rx * .96f, nullptr, sizes, 1.f,
                      {-1.f,t,wrapperServingPhase(motion.potLandedAt)});
        }
        // Bubbles break the surface around the pieces, so the boil reads as movement.
        {
            ScopedGraphicsState state(graphics);
            GraphicsPath mouth;
            potMouth(mouth);
            graphics.SetClip(&mouth, CombineModeIntersect);
            for (int i = 0; i < 10; ++i) {
                const float life = float(std::fmod(t * (1.3f + (i % 4) * .21f) + i * .37f, 1.0));
                const float a = i * 2.399963f, r = std::sqrt((i + .5f) / 10.f) * .94f;
                const float radius = (1.3f + (i % 3) * .8f) * (1.f - life * .45f);
                Pen bubble(rgb(0xFFFBEA, BYTE(235 * (1.f - life * .8f))), 1.1f);
                graphics.DrawEllipse(&bubble, mx + rx * .74f * r * std::cos(a) - radius,
                                     my + ry * .56f * r * std::sin(a) - radius * .8f, radius * 2, radius * 1.6f);
            }
        }
        // The pot's own front wall goes back over the heap, so the bottom row only shows its
        // tops instead of hanging over the front of the pot.
        {
            ScopedGraphicsState state(graphics);
            GraphicsPath wall;
            potFrontWall(wall);
            graphics.SetClip(&wall, CombineModeIntersect);
            graphics.TranslateTransform(saucepanSpot.x, saucepanSpot.y);
            graphics.ScaleTransform(scale, scale);
            graphics.TranslateTransform(-pot.box[0] - pot.box[2] / 2, -pot.box[1] - pot.box[3] / 2);
            svg_asset::render(graphics, *pot.svg);
        }
    }
    void drawWok(const Bowl& bowl, const plugins::Entry& wokAppearance, Matrix& panPose) const {
        // A mesh pot is one mesh cut into an inside and a front slice with the food between
        // them, so one build per frame serves both slices instead of one build per slice.
        const bool meshPot = wokAppearance.mesh && wokAppearance.mesh->clips.empty();
        std::optional<MeshDrawing> pot;
        if (meshPot)
            pot.emplace(wokMeshDrawing(wokAppearance, bowl.rimHeight, motion.springs[2]));
        {
            ScopedGraphicsState state(graphics);
            graphics.MultiplyTransform(&panPose);
            if (meshPot)
                pot->draw(graphics, catmesh::Pass::front, 0, wokAppearance.frontStart);
            else
                wokInterior(graphics, bowl, wokAppearance,motion.springs[2]);
        }
        GraphicsPath mouth;
        bowl.mouth(mouth);
        mouth.Transform(&panPose);
        rice(graphics, motion, game, FoodLayer::inWok, noodles, &mouth);
        ScopedGraphicsState front(graphics);
        graphics.MultiplyTransform(&panPose);
        if (meshPot)
            pot->draw(graphics, catmesh::Pass::front, wokAppearance.frontStart, INT_MAX);
        else
            wokFront(graphics, bowl, wokAppearance,motion.springs[2]);
    }
    void drawForelegs(const Bowl& bowl, const kitchen::WokPose& pose, Matrix& panPose, GraphicsPath& face,
                      float x, float y) const {
        PointF handle = bowl.handlePoint(1.45f);
        panPose.TransformPoints(&handle, 1);
        const float shoulderShift = motion.cat.lean.value * .25f;
        auto shoulder = [&](character::Anchor a) {
            const auto at = skin.points[a];
            return PointF{faceX + (at.x - faceX) / .92f + shoulderShift, 218.f + (at.y - 240.f) / .92f};
        };
        PointF leftRoot = shoulder(character::shoulderL), rightRoot = shoulder(character::shoulderR);
        leftRoot.Y += 4.4f * brace;
        rightRoot.Y += 4.4f * brace;
        const float left = motion.cat.leftReach.value, right = motion.cat.rightReach.value;
        PointF rightGrip{246, 182};
        panPose.TransformPoints(&rightGrip, 1);
        float inspectTilt = 0;
        if (idle == IdleAction::inspectSpatula) {
            const float age = float(motion.now - motion.cat.idleStart);
            rightGrip.Y -= idleWeight * (15 + 2 * std::sin(age * 2.8f));
            inspectTilt = idleWeight * (-16 + 6 * std::sin(age * 2.3f));
        }
        {
            ScopedGraphicsState utensil(graphics);
            graphics.TranslateTransform(rightGrip.X, rightGrip.Y);
            graphics.RotateTransform(pose.angle * 57.2957795f + inspectTilt);
            spatula(graphics, equipped(plugins::Kind::spatula), motion.springs[3]);
        }
        auto leftTray = layout.trays[motion.handTray[0]].center,
             rightTray = layout.trays[motion.handTray[1]].center;
        if (scooping) {
            leftTray = layout.trays[motion.scoopKind].center;
            float t = std::clamp((spoonAge - .07f) / .18f, 0.f, 1.f);
            leftTray = leftTray + (kitchen::Vec{x - 13, y - 29} - leftTray) * t;
            leftTray.y -= 14 * std::sin(3.14159f * t);
            const float spoonScale = layout.trays[motion.scoopKind].scale;
            spoon(graphics, leftTray.x, leftTray.y, 24 * t, t < .7f, spoonScale,
                  ingredient(motion.scoopKind).color,motion.scoopKind);
            leftTray.x += 9 * spoonScale;
            leftTray.y -= 12 * spoonScale;
        }
        const float spoonReach = scooping ? std::max(left, std::min(1.f, spoonAge / .045f) *
                                                               std::clamp((.30f - spoonAge) / .05f, 0.f, 1.f))
                                          : left;
        handle.X += (leftTray.x - handle.X) * spoonReach;
        handle.Y += (leftTray.y - handle.Y) * spoonReach;
        rightGrip.X += (rightTray.x - rightGrip.X) * right;
        rightGrip.Y += (rightTray.y - rightGrip.Y) * right;
        if (idleTray >= 0) {
            const auto& box = layout.trays[idleTray];
            PointF touch{box.center.x + (box.mirrored ? -4.f : 4.f) * box.scale,
                         box.center.y - 3 + motion.cat.idleTap * 2};
            auto& grip = idle == IdleAction::pokeLeft ? handle : rightGrip;
            grip.X += (touch.X - grip.X) * idleWeight;
            grip.Y += (touch.Y - grip.Y) * idleWeight;
        }
        {
            ScopedGraphicsState arms(graphics);
            graphics.SetClip(&face, CombineModeExclude);
            pawGrip[0] = handle;
            pawGrip[1] = rightGrip;
            pawRoot[0] = leftRoot;
            pawRoot[1] = rightRoot;
            pawsPainted = true;
            paw(graphics, handle, leftRoot, -1, body(), skin);
            paw(graphics, rightGrip, rightRoot, 1, body(), skin);
        }
    }
    // The pot is painted after the arms, so an arm reaching for a tray beneath it would
    // disappear behind the pot. Only the stretch that overlaps the pot is painted again on top
    // of it, which keeps the arm's own straight bend and simply puts it in front of the pot.
    void drawArmsOverPot() const {
        if (!pawsPainted || !game.ownsSaucepan())
            return;
        pawsPainted = false;
        ScopedGraphicsState arms(graphics);
        Matrix kitchenToScene;
        kitchenTransform(kitchenToScene);
        graphics.MultiplyTransform(&kitchenToScene);
        // The pot's box in kitchen units, which is where the arms live.
        const auto toKitchenX = [](float x) { return faceX + (x - faceX) / .92f; };
        const auto toKitchenY = [](float y) { return 218.f + (y - 240.f) / .92f; };
        const float left = toKitchenX(saucepanSpot.x - saucepanWidth / 2 - 2);
        const float right = toKitchenX(saucepanSpot.x + saucepanWidth / 2 + 2);
        const float top = toKitchenY(saucepanSpot.y - saucepanHeight / 2 - 2);
        const float bottom = toKitchenY(saucepanSpot.y + saucepanHeight / 2 + 2);
        GraphicsPath pot;
        pot.AddRectangle(RectF(left, top, right - left, bottom - top));
        graphics.SetClip(&pot, CombineModeIntersect);
        paw(graphics, pawGrip[0], pawRoot[0], -1, body(), skin);
        paw(graphics, pawGrip[1], pawRoot[1], 1, body(), skin);
    }
    void drawSprinkles(float x, float y) const {
        // Short individual bursts overlap, so a fast typist gets a continuous rain.
        constexpr kitchen::Vec servingSpot = kitchen::servingCenter;
        for (const auto& burst : motion.rain) {
            float age = float(motion.now - burst.start);
            if (age < 0 || age > .30f || (burst.landed && !burst.forBox))
                continue;
            int id = burst.variety;
            auto origin = layout.trays[id].center;
            if (needsSpoon(id))
                origin = {x - 20, y - 34};
            int count = sprinklePieces(id);
            for (int i = 0; i < count; ++i) {
                auto piece = burst.firstPiece + i;
                auto dest =
                    wokToppingPoint(motion, piece, bottomRow(std::max(motion.landedPieces, piece + 1), 36));
                if (needsSpoon(id))
                    dest = grainPoint(motion, motion.grains[5 + i * 3]);
                if (burst.forBox)
                    dest = {servingSpot.x, servingSpot.y};
                float delay = (needsSpoon(id) ? .18f : 0.f) + i * .013f;
                float t = (age - delay) / (.30f - delay);
                if (t < 0 || t > 1)
                    continue;
                float u = 1 - t;
                morsel(graphics, id, u * origin.x + t * dest.X,
                       u * origin.y + t * dest.Y - 4 * t * u * (needsSpoon(id) ? 5 : 30),
                       kitchenPieceScale(id), (needsSpoon(id) ? 0.f : t * 100 + i * 40));
            }
        }
    }
    void drawWokCues(const Bowl& bowl, Matrix& panPose, float x, float y) const {
        const float aromaAge = float(motion.now - motion.lastAroma);
        if (aromaAge >= 0 && aromaAge < .75f) {
            for (int n = 0; n < 5; ++n) {
                float t = aromaAge / .75f;
                float xx = x - 30 + n * 15, yy = y - 50 - 24 * t - 4 * std::sin(n * 2.f);
                line(graphics, 0xF2B65D, 3 * (1 - t), xx, yy + 5, xx + 2, yy - 4, BYTE(255 * (1 - t)));
            }
            const auto aroma = msg::aromaFlash.format(motion.aromaFlash);
            ui_font::TextFont font(aroma, 15, true);
            SolidBrush gold(rgb(0xD8943E, BYTE(255 * (1 - aromaAge / .75f))));
            graphics.DrawString(aroma.c_str(), -1, &font.font, PointF(x - 25, y - 70 - aromaAge * 22), &gold);
        }
        const float fullAge = float(motion.now - motion.lastFull);
        if (fullAge >= 0 && fullAge < .65f) {
            {
                ScopedGraphicsState cue(graphics);
                graphics.MultiplyTransform(&panPose);
                graphics.TranslateTransform(std::sin(fullAge * 55) * 1.2f, 0);
                GraphicsPath rim;
                bowl.rim(rim);
                Pen flash(rgb(0xE5BD67, BYTE(200 * (1 - fullAge / .65f))), 2);
                graphics.DrawPath(&flash, &rim);
            }
            ui_font::TextFont font(msg::wokFullHint.wide(), 12, true);
            SolidBrush inkBrush(rgb(0x715B39));
            graphics.DrawString(msg::wokFullHint.wide(), -1, &font.font, PointF(x - 64, y + 48), &inkBrush);
        }
    }
};

inline void draw(Graphics& graphics, const Game& game, const Motion& motion, NoodleVisuals* noodles,
                 const character::Skin& skin, TrayLayer* trayLayer = nullptr, int rasterW = 0, int rasterH = 0) {
    SceneFrame(graphics, game, motion, noodles, skin, trayLayer, rasterW, rasterH).draw();
}
inline void draw(Graphics& g,const Game& game,const Motion& motion,NoodleVisuals* noodles=nullptr){
    draw(g,game,motion,noodles,character::selected(game));
}
}
