#include "../allocations.hpp"
#include <rift/scene.hpp>
#include <rift/shader_fx.hpp>

#include <cstdio>
#include <cstdlib>
#include <limits>
#include <memory>

#define CHECK(...)                                                                                     \
    do {                                                                                               \
        if (!(__VA_ARGS__)) {                                                                          \
            std::fprintf(stderr, "shaders:%d: %s\n", __LINE__, #__VA_ARGS__);                          \
            std::abort();                                                                              \
        }                                                                                              \
    } while (0)

namespace {
using namespace rift;
constexpr Rect screen{0, 0, 400, 240}, box{2, 2, 40, 40};
constexpr Image sprite{1};
constexpr std::array palette{Material{1}, Material{1}, Material{2}};

// A project can register its own effect beside Rift's built-ins.
struct Grayscale {
    static constexpr FragmentShader program{R"(
        vec4 ink = readPage(uv);
        return vec4(vec3(dot(ink.rgb, vec3(0.299,0.587,0.114))),ink.a)*tint;
    )"};
    Material material(uint16_t id) const { return Material{id}; }
};

void effects(Ui& ui) {
    namespace fx = shader_fx;
    using Kit = fx::Library<fx::Water, fx::Aura, fx::Lighting, fx::Dissolve, fx::Shine, fx::Outline,
                            fx::Flash, fx::Duotone>;
    static_assert(Kit::programs.size() == 8);
    // Select only what a project needs, in its own order. Material slots
    // follow the arguments to bind(), independently of the program order.
    using Small = fx::Library<fx::Flash, fx::Aura>;
    static_assert(Small::programs.size() == 2);
    static_assert(Small::programs[0].body == Kit::programs[6].body);
    CHECK(Small::material(fx::Flash{}).shader == 1 && Kit::material(fx::Flash{}).shader == 7);
    using Extended = fx::Library<fx::Outline, Grayscale>;
    static_assert(Extended::index<Grayscale>() == 2);
    static_assert(Extended::programs[1].body == Grayscale::program.body);
    CHECK(Extended::material(Grayscale{}).shader == 2);
    constexpr auto period = 12000u;
    for (uint32_t t : {0u, 2309u, 8675u, UINT32_MAX - period}) {
        CHECK(Kit::material(fx::Aura{.time_ms = t}).params ==
              Kit::material(fx::Aura{.time_ms = t + period}).params);
        CHECK(Kit::material(fx::Water{.time_ms = t}).params ==
              Kit::material(fx::Water{.time_ms = t + period}).params);
    }
    fx::Water splash{.ripple = {.center = {50, 25}, .radius = 200, .age_ms = 900}};
    const auto moving = Kit::material(splash);
    CHECK(moving.params[3] == std::array{50.f, 25.f, 100.f, .5f});
    splash.ripple.age_ms = UINT32_MAX;
    CHECK(Kit::material(splash).params == Kit::material(fx::Water{}).params);
    CHECK(ui.begin(screen, 1) == Error::ok);
    fx::Flash hit{.color = rgb(0xff4422), .amount = .7f};
    Small::bind(ui, fx::Aura{}, hit, fx::Flash{.amount = .25f});
    ui.use_material(2);
    ui.image(box, sprite);
    ui.image(box.shifted(45, 0), sprite);
    ui.control("hero", "Select the hero", box);
    CHECK(ui.finish() == Error::ok);
    const auto saved = ui.view();
    CHECK(saved.materials.size() == 3 && saved.materials[0].shader == 2);
    CHECK(saved.materials[1].shader == 1 && saved.materials[2].shader == 1);
    CHECK(saved.batches.size() == 1 && saved.batches.front().count == 2);
    CHECK(saved.materials[1].params != saved.materials[2].params);
    const auto original = Small::material(hit);
    hit.amount = .1f;
    CHECK(!ui.dispatch({EventKind::down, box.center(), 1}) && ui.captured());
    const auto reject = [&](const auto& bad) {
        CHECK(ui.begin(screen, 1) == Error::ok);
        ui.control("new", "Unpublished control", box);
        ui.image(box, sprite);
        Kit::bind(ui, fx::Flash{}, bad);
        CHECK(ui.finish() == Error::material);
        CHECK(ui.view().revision == saved.revision && !ui.pointer_active());
        CHECK(ui.view().materials[1].params == original.params);
        CHECK(ui.view().find("hero") && !ui.view().find("new"));
    };
    constexpr auto nan = std::numeric_limits<float>::quiet_NaN();
    constexpr auto inf = std::numeric_limits<float>::infinity();
    reject(fx::Lighting{.lights = {{{{0, nan}, 42}}}});
    reject(fx::Lighting{.lights = {{{{}, -1}}}});
    reject(fx::Water{.ripple = {.center = {inf, 1}}});
    reject(fx::Water{.ripple = {.radius = 0}});
    reject(fx::Water{.strength = 1.1f});
    reject(fx::Water{.cover = {1, 0, -1, 2}});
    reject(fx::Aura{.strength = nan});
    reject(fx::Flash{.amount = inf});
    reject(fx::Duotone{.amount = -.1f});
    reject(fx::Shine{.width = 0});
    reject(fx::Shine{.progress = nan});
    reject(fx::Dissolve{.cells = 0});
    reject(fx::Dissolve{.progress = 2});
    reject(fx::Outline{.width = 17});
    for (const Rect tile : {Rect{}, Rect{.75f, 0, .5f, 1}, Rect{0, -.01f, 1, 1}, Rect{0, nan, 1, 1},
                            Rect{0, 0, inf, 1}}) {
        reject(fx::Outline{.tile = tile});
        reject(fx::Shine{.tile = tile});
        reject(fx::Dissolve{.tile = tile});
        reject(fx::Water{.tile = tile});
        reject(fx::Aura{.tile = tile});
    }
    Kit::Table<2> table;
    CHECK(table.add(fx::Shine{}) == 1);
    CHECK(table.add(fx::Shine{.progress = .8f}) == 2);
    CHECK(table.add(fx::Flash{}) == 0);
    CHECK(ui.begin(screen, 1) == Error::ok);
    ui.control("overflow", "Should not be published", box);
    table.bind(ui);
    CHECK(ui.finish() == Error::material && ui.view().revision == saved.revision);
    CHECK(!ui.view().find("overflow"));
    Kit::Table<2> invalid;
    CHECK(invalid.add(fx::Outline{.width = nan}) == 1);
    CHECK(ui.begin(screen, 1) == Error::ok);
    invalid.bind(ui);
    CHECK(ui.finish() == Error::material && ui.view().revision == saved.revision);
    Kit::Table<2> optional;
    CHECK(ui.begin(screen, 1) == Error::ok);
    optional.bind(ui);
    CHECK(ui.finish() == Error::ok && ui.view().materials.empty());
    const auto slot = optional.add(fx::Shine{});
    CHECK(ui.begin(screen, 1) == Error::ok);
    optional.bind(ui);
    ui.use_material(slot);
    ui.image(box, sprite);
    CHECK(ui.finish() == Error::ok && ui.view().materials.size() == 1);
    CHECK(ui.view().materials[0].shader == Kit::index<fx::Shine>());
    CHECK(ui.begin(screen, 1) == Error::ok);
    Kit::bind(ui, fx::Water{.time_ms = UINT32_MAX}, fx::Aura{.time_ms = UINT32_MAX}, fx::Lighting{},
              fx::Dissolve{}, fx::Shine{}, fx::Outline{}, fx::Flash{}, fx::Duotone{});
    CHECK(ui.finish() == Error::ok);
    for (size_t i = 0; i < Kit::programs.size(); ++i) {
        CHECK(!Kit::programs[i].body.empty() && ui.view().materials[i].shader == i + 1);
    }
}

void rejection(Ui& ui) {
    CHECK(ui.begin(screen, 1) == Error::ok);
    auto table = palette;
    table[0].params[2][1] = .75f;
    ui.materials(2, table);
    ui.use_material(1);
    ui.image(box, sprite);
    ui.control("old", "Keep the old image", box);
    CHECK(ui.finish() == Error::ok);
    const auto saved = ui.view();
    table[0].params[2][1] = .5f;
    CHECK(saved.materials[0].params[2][1] == .75f);
    CHECK(!ui.dispatch({EventKind::down, box.center(), 1}) && ui.captured());
    const auto unchanged = [&]() {
        CHECK(ui.finish() == Error::material);
        const auto v = ui.view();
        CHECK(v.revision == saved.revision && v.materials.data() == saved.materials.data());
        CHECK(v.materials[0].params[2][1] == .75f && v.batches.size() == 1 &&
              v.batches[0].material == 1);
        CHECK(v.find("old") && !v.find("candidate") && !ui.pointer_active());
    };
    CHECK(ui.begin(screen, 1) == Error::ok);
    ui.image(box, sprite);
    ui.control("candidate", "Never publish", box);
    ui.use_material(1); // No implicit carry-over from the previous view.
    unchanged();
    for (const auto value :
         {std::numeric_limits<float>::infinity(), -std::numeric_limits<float>::infinity(),
          std::numeric_limits<float>::quiet_NaN()}) {
        auto bad = palette;
        bad.back().params.back().back() = value;
        CHECK(ui.begin(screen, 1) == Error::ok);
        ui.materials(2, bad);
        unchanged();
    }
    for (size_t count : {size_t(0), size_t(1), shader_limit + 1}) {
        CHECK(ui.begin(screen, 1) == Error::ok);
        ui.materials(count, palette);
        unchanged();
    }
    table[2].shader = 0;
    CHECK(ui.begin(screen, 1) == Error::ok);
    ui.materials(2, table);
    unchanged();
    CHECK(ui.begin(screen, 1) == Error::ok);
    ui.materials(2, palette);
    ui.use_material(4);
    ui.image({-50, -50, 4, 4}, sprite);
    unchanged();
    CHECK(ui.begin(screen, 1) == Error::ok);
    ui.materials(2, palette);
    ui.use_material(3);
    ui.fill(box, {}); // No page to sample.
    unchanged();
    CHECK(ui.begin(screen, 1) == Error::ok);
    ui.materials(2, palette);
    ui.materials(2, palette);
    unchanged();
    std::array<Material, material_limit + 1> full{};
    full.fill(Material{uint16_t(shader_limit)});
    CHECK(ui.begin(screen, 1) == Error::ok);
    ui.materials(shader_limit, full);
    unchanged();
    CHECK(ui.begin(screen, 1) == Error::ok);
    ui.materials(shader_limit, std::span(full).first(material_limit));
    ui.use_material(material_limit);
    ui.image(box, sprite);
    CHECK(ui.finish() == Error::ok && ui.view().materials.size() == material_limit);
}

void order(Ui& ui, Scene& scene) {
    CHECK(ui.begin(screen, 2, sprite) == Error::ok);
    ui.materials(2, palette);
    ui.image(box, sprite);
    {
        MaterialScope light(ui, 1);
        ui.image(box, sprite);
        {
            MaterialScope hidden(ui, 2);
        }
        ui.image(box, sprite);
        {
            MaterialScope water(ui, 2);
            ui.sprite(box, sprite, {.flip_y = true});
            ui.fill(box, {});
            ui.image(box, {2});
            Clip clip(ui, box);
            ui.image(box, {2});
        }
        scene.reset();
        scene.add({box, sprite, 25, 0, {}, 2}, {.flip_x = true});
        scene.add({box, sprite, 10}); // Inherit surrounding material.
        scene.add({box, sprite, 20, 0, {}, 3});
        scene.paint(ui);
        ui.image(box, sprite);
    }
    ui.image(box, sprite);
    CHECK(ui.finish() == Error::ok);
    const auto v = ui.view();
    constexpr int slots[]{0, 1, 2, 2, 2, 1, 3, 2, 1, 0};
    CHECK(v.batches.size() == std::size(slots) && v.quads.size() == 12);
    for (size_t i = 0; i < v.batches.size(); ++i) {
        CHECK(v.batches[i].material == slots[i]);
        CHECK(v.batches[i].count == (i == 1 || i == 2 ? 2u : 1u));
    }
    CHECK(v.batches[4].clip == box && v.batches[4].page == 2);
    CHECK(ui.begin(screen, 1) == Error::ok);
    scene.paint(ui);
    CHECK(ui.finish() == Error::material && ui.view().revision == v.revision);
    CHECK(ui.begin(screen, 1) == Error::ok);
    ui.materials(2, palette);
    for (unsigned i = 0; i <= batch_limit; ++i) {
        ui.use_material(uint16_t(i % 2 + 1));
        ui.image(box, sprite);
    }
    CHECK(ui.finish() == Error::batch_overflow && ui.view().revision == v.revision);
    CHECK(ui.begin(screen, 1) == Error::ok);
    ui.image(box, sprite);
    CHECK(ui.finish() == Error::ok && ui.view().materials.empty() && !ui.view().batches[0].material);
    ui.use_material(1);
    CHECK(ui.error() == Error::phase);
}
} // namespace

int main() {
    const auto ui = std::make_unique<rift::Ui>();
    const auto scene = std::make_unique<rift::Scene>();
    const auto before = allocations;
    rejection(*ui);
    order(*ui, *scene);
    effects(*ui);
    CHECK(allocations == before);
}
