#include "../allocations.hpp"
#include <rift/scene.hpp>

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
        CHECK(v.batches[i].count == (i == 1 || i == 2 ? 2 : 1));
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
    CHECK(allocations == before);
}
