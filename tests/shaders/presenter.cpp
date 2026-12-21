#include <cstdio>
#include <cstdlib>
#include <limits>
#include <memory>
#include <rift/sdl.hpp>
#include <rift/shader_fx.hpp>

#define CHECK(...)                                                                                     \
    do {                                                                                               \
        if (!(__VA_ARGS__)) {                                                                          \
            std::fprintf(stderr, "shader presenter:%d: %s, SDL %s\n", __LINE__, #__VA_ARGS__,          \
                         SDL_GetError());                                                              \
            std::abort();                                                                              \
        }                                                                                              \
    } while (0)

namespace {
using namespace rift;
constexpr std::array sources{
    FragmentShader{"return readPage(uv) * tint * param[0];"},
    FragmentShader{"return vec4(pos.x > 10.0 ? 1.0 : 0.0, 1.0 - texel.y * 8.0, texel.x * 8.0, 1.0);"}};
constexpr Rect screen{0, 0, 32, 24};

// SDL GPU keys a pipeline by the shader address. Replacing a shader or
// releasing a set must never let a new program inherit a previous color.
void reloads(SDL_Renderer* renderer, sdl::Presenter& painter, Ui& ui, SDL_Texture* white) {
    constexpr std::array colors{FragmentShader{"return vec4(1.0,0.0,0.0,1.0);"},
                                FragmentShader{"return vec4(0.0,1.0,0.0,1.0);"},
                                FragmentShader{"return vec4(0.0,0.0,1.0,1.0);"},
                                FragmentShader{"return vec4(1.0,1.0,0.0,1.0);"}};
    constexpr std::array expected{rgb(0xff0000), rgb(0x00ff00), rgb(0x0000ff), rgb(0xffff00)};
    const std::array pages{white};
    constexpr std::array materials{Material{1}, Material{2}};
    CHECK(ui.begin(screen, 1) == Error::ok);
    ui.materials(2, materials);
    ui.use_material(1);
    ui.image({0, 0, 16, 24}, {1});
    ui.use_material(2);
    ui.image({16, 0, 16, 24}, {1});
    CHECK(ui.finish() == Error::ok);
    sdl::Shaders shaders;
    for (size_t n = 0; n < 20; ++n) {
        const auto i = n % colors.size();
        if (n % 3 == 0) {
            shaders.release();
        }
        // Equal sources can appear twice, even on their first load.
        const std::array replacement{colors[i], colors[i]};
        CHECK(shaders.load(renderer, replacement));
        CHECK(painter.draw(renderer, ui.view(), pages, 2, &shaders));
        auto* pixels = SDL_RenderReadPixels(renderer, nullptr);
        for (int x : {20, 44}) {
            Color c;
            CHECK(pixels && SDL_ReadSurfacePixel(pixels, x, 12, &c.r, &c.g, &c.b, &c.a));
            CHECK(c == expected[i]);
        }
        SDL_DestroySurface(pixels);
    }
}

void effects(SDL_Renderer* renderer, sdl::Presenter& painter, Ui& ui) {
    namespace fx = shader_fx;
    using Kit = fx::Library<fx::Lighting, fx::Water, fx::Outline, fx::Flash, fx::Shine, fx::Dissolve,
                            fx::Aura, fx::Duotone>;
    sdl::Shaders shaders;
    CHECK(shaders.load(renderer, Kit::programs));
    // A red square with transparent padding, followed by a solid blue tile.
    // Sampling across the boundary would create a false outline or blue water.
    auto* surface = SDL_CreateSurface(16, 8, SDL_PIXELFORMAT_RGBA32);
    CHECK(surface && SDL_FillSurfaceRect(surface, nullptr, 0));
    const SDL_Rect square{2, 2, 4, 4}, neighbour{8, 0, 8, 8};
    CHECK(SDL_FillSurfaceRect(surface, &square, SDL_MapSurfaceRGBA(surface, 255, 0, 0, 255)));
    CHECK(SDL_FillSurfaceRect(surface, &neighbour, SDL_MapSurfaceRGBA(surface, 0, 0, 255, 255)));
    const std::array pages{sdl::shader_texture(renderer, surface)};
    SDL_DestroySurface(surface);
    CHECK(pages[0] && SDL_SetTextureScaleMode(pages[0], SDL_SCALEMODE_LINEAR));
    CHECK(SDL_SetTextureBlendMode(pages[0], SDL_BLENDMODE_BLEND));
    constexpr Image tile{1, {0, 0, .5f, 1}}, blue{1, {.5f, 0, .5f, 1}};
    constexpr Rect frame{0, 0, 64, 48};
    CHECK(ui.begin(frame, 1) == Error::ok);
    Kit::bind(ui, fx::Outline{.tile = tile.uv, .color = rgb(0x00ff00), .width = 1},
              fx::Flash{.color = rgb(0x00ffff), .amount = 1},
              fx::Dissolve{.tile = tile.uv, .progress = 1},
              fx::Dissolve{.tile = tile.uv, .progress = 0},
              fx::Duotone{.shadows = rgb(0xff00ff), .highlights = rgb(0xff00ff)},
              fx::Lighting{.ambient = rgb(0), .lights = {{{{44, 4}, 4, rgb(0xffffff)}}}},
              fx::Shine{.tile = tile.uv, .progress = .5f, .width = .4f},
              fx::Aura{.tile = tile.uv, .color = rgb(0x00ff88), .time_ms = 342},
              fx::Water{.tile = tile.uv, .time_ms = 495, .strength = 1, .glint = rgb(0, 0)},
              fx::Water{.tile = blue.uv, .glint = rgb(0, 0), .cover = {16, 24, 16, 16}},
              fx::Flash{.amount = 0});
    ui.fill(frame, rgb(0));
    for (uint16_t slot = 1; slot <= 8; ++slot) {
        MaterialScope draw(ui, slot);
        ui.image({8.f * (slot - 1), 0, 8, 8}, tile);
    }
    ui.use_material(9);
    ui.image({0, 8, 16, 32}, tile);
    ui.use_material(10);
    ui.image({16, 8, 16, 32}, blue);
    ui.use_material(2);
    ui.image({32, 8, 16, 16}, tile, rgb(0xffffff, 128));
    ui.use_material(11);
    ui.sprite({48, 8, 16, 16}, tile, {.flip_x = true}, rgb(0x7f0000));
    CHECK(ui.finish() == Error::ok);
    CHECK(painter.draw(renderer, ui.view(), pages, 1, &shaders));
    auto* pixels = SDL_RenderReadPixels(renderer, nullptr);
    CHECK(pixels);
    const auto at = [&](int x, int y) {
        Color c{};
        CHECK(SDL_ReadSurfacePixel(pixels, x, y, &c.r, &c.g, &c.b, &c.a));
        return c;
    };
    CHECK(at(1, 3) == rgb(0x00ff00) && at(3, 3) == rgb(0xff0000));
    CHECK(at(7, 3) == rgb(0) && at(12, 3) == rgb(0x00ffff));
    CHECK(at(20, 3) == rgb(0) && at(28, 3) == rgb(0xff0000));
    CHECK(at(36, 3) == rgb(0xff00ff));
    CHECK(at(44, 3).r > 210 && at(42, 2).r < at(44, 3).r);
    CHECK(at(52, 3).g > 80 && at(60, 3).g > 0);
    for (int y = 8; y < 40; ++y) {
        for (int x = 0; x < 16; ++x) {
            CHECK(at(x, y).b == 0);
        }
    }
    CHECK(at(20, 20) == rgb(0x0000ff) && at(20, 28) == rgb(0));
    CHECK(std::abs(int(at(40, 16).g) - 128) <= 1 && at(33, 9) == rgb(0));
    CHECK(at(56, 16) == rgb(0x7f0000));
    SDL_DestroySurface(pixels);
    SDL_DestroyTexture(pages[0]);
}

void exercise(SDL_Renderer* renderer, bool gpu) {
    const auto painter = std::make_unique<sdl::Presenter>();
    const auto ui = std::make_unique<Ui>();
    SDL_Surface* white = SDL_CreateSurface(8, 8, SDL_PIXELFORMAT_RGBA32);
    CHECK(white && SDL_FillSurfaceRect(white, nullptr, 0xffffffff));
    SDL_Texture* page = sdl::shader_texture(renderer, white);
    SDL_DestroySurface(white);
    CHECK(page);
    const std::array pages{page};
    sdl::Shaders shaders;
    CHECK(shaders.load(renderer, sources));
    CHECK(shaders.accelerated() == gpu);
    std::array materials{Material{1}, Material{1}, Material{2}};
    materials[0].params[0] = {1, 0, 0, 1};
    materials[1].params[0] = {0, 1, 0, 1};
    CHECK(ui->begin(screen, 1, {1}) == Error::ok);
    ui->fill(screen, rgb(0x112233));
    ui->materials(sources.size(), materials);
    {
        MaterialScope shade(*ui, 1);
        ui->image({0, 0, 8, 20}, {1});
        ui->use_material(2);
        ui->image({8, 0, 8, 20}, {1});
        ui->use_material(3);
        Clip crop(*ui, {3, 12, 20, 6});
        ui->image(screen, {1});
    }
    ui->image({24, 0, 8, 16}, {1}, rgb(0x0000ff));
    CHECK(ui->finish() == Error::ok);
    const auto view = ui->view();
    CHECK(!painter->draw(renderer, view, pages, 2));
    CHECK(painter->stats().draws == 0);
    View invalid = view;
    invalid.materials = invalid.materials.first(2);
    CHECK(!painter->draw(renderer, invalid, pages, 2, &shaders));
    CHECK(painter->stats().draws == 0);
    SDL_Surface* other = SDL_CreateSurface(16, 16, SDL_PIXELFORMAT_RGBA32);
    CHECK(other);
    SDL_Renderer* foreign = SDL_CreateSoftwareRenderer(other);
    CHECK(foreign);
    const std::array wrong{
        SDL_CreateTexture(foreign, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_STATIC, 8, 8)};
    CHECK(wrong[0] && !painter->draw(renderer, view, wrong, 2, &shaders));
    CHECK(!painter->stats().draws);
    SDL_DestroyTexture(wrong[0]);
    SDL_DestroyRenderer(foreign);
    SDL_DestroySurface(other);
    for (int fault = 0; fault < 2; ++fault) {
        auto bad = materials;
        if (fault) {
            bad.back().params[3][0] = std::numeric_limits<float>::quiet_NaN();
        } else {
            bad.back().shader = 3;
        }
        invalid.materials = bad;
        CHECK(!painter->draw(renderer, invalid, pages, 2, &shaders));
        CHECK(!painter->stats().draws);
    }
    auto broken = sources;
    broken.back().body = {};
    CHECK(!shaders.load(renderer, broken));
    broken.back().body = std::string_view{"a\0b", 3};
    CHECK(!shaders.load(renderer, broken));
    constexpr std::array<FragmentShader, shader_limit + 1> too_many{};
    CHECK(!shaders.load(renderer, too_many));
    if (gpu) {
        // Stage a shared uncached program before the error to exercise rollback.
        constexpr FragmentShader fresh{"return vec4(0.1,0.2,0.3,1.0);"};
        constexpr FragmentShader bad{"this is an intentional compiler error"};
        constexpr std::array candidate{fresh, fresh, bad};
        CHECK(!shaders.load(renderer, candidate));
    }
    SDL_ClearError();
    // All attempted replacements failed. The old programs must still work.
    CHECK(painter->draw(renderer, view, pages, 2, &shaders));
    CHECK(painter->stats().draws == 5);
    SDL_Surface* pixels = SDL_RenderReadPixels(renderer, nullptr);
    CHECK(pixels && pixels->w == 64 && pixels->h == 48);
    const auto at = [&pixels](int x, int y) {
        Color color{};
        CHECK(SDL_ReadSurfacePixel(pixels, x, y, &color.r, &color.g, &color.b, &color.a));
        return color;
    };
    CHECK(at(52, 5) == rgb(0x0000ff));
    CHECK(at(46, 42) == rgb(0x112233));
    if (gpu) {
        CHECK(at(4, 6) == rgb(0xff0000));
        CHECK(at(20, 6) == rgb(0x00ff00));
        CHECK(at(9, 26) == rgb(0x0000ff));
        CHECK(at(33, 26) == rgb(0xff00ff));
        CHECK(at(5, 26) == rgb(0xff0000));
        CHECK(at(46, 26) == rgb(0x112233));
    } else {
        CHECK(at(4, 6) == Color{} && at(20, 6) == Color{});
    }
    SDL_DestroySurface(pixels);

    // One material spans pages with different texel sizes, then revisits the
    // first page. Red depends on the presenter scale and blue on page width.
    if (gpu) {
        auto* wide = SDL_CreateSurface(16, 8, SDL_PIXELFORMAT_RGBA32);
        CHECK(wide && SDL_FillSurfaceRect(wide, nullptr, 0xffffffff));
        const std::array mixed{page, sdl::shader_texture(renderer, wide)};
        SDL_DestroySurface(wide);
        CHECK(mixed[1]);
        CHECK(ui->begin(screen, 2, {1}) == Error::ok);
        ui->materials(sources.size(), materials);
        ui->use_material(3);
        ui->image({0, 0, 8, 8}, {1});
        ui->image({8, 0, 8, 8}, {2});
        ui->image({16, 0, 8, 8}, {1});
        CHECK(ui->finish() == Error::ok);
        for (int scale : {1, 2}) {
            CHECK(painter->draw(renderer, ui->view(), mixed, float(scale), &shaders));
            pixels = SDL_RenderReadPixels(renderer, nullptr);
            CHECK(pixels && at(2, 2) == rgb(0x0000ff));
            const auto mid = at(12 * scale, 2);
            CHECK(mid.r == 255 && mid.g == 0 && (mid.b == 127 || mid.b == 128));
            CHECK(at(18 * scale, 2) == rgb(0xff00ff));
            CHECK(at(13, 2).r == (scale == 1 ? 255 : 0));
            SDL_DestroySurface(pixels);
        }
        SDL_DestroyTexture(mixed[1]);

        // A single material must observe both dimensions of each texture,
        // including non-power-of-two sizes and more than eight distinct pages.
        std::array<SDL_Texture*, 14> sizes{};
        CHECK(ui->begin(screen, uint16_t(sizes.size()), {1}) == Error::ok);
        ui->materials(sources.size(), materials);
        ui->use_material(3);
        for (size_t i = 0; i < sizes.size(); ++i) {
            auto* surface = SDL_CreateSurface(9 + int(i), 23 - int(i), SDL_PIXELFORMAT_RGBA32);
            CHECK(surface && SDL_FillSurfaceRect(surface, nullptr, 0xffffffff));
            sizes[i] = sdl::shader_texture(renderer, surface);
            SDL_DestroySurface(surface);
            CHECK(sizes[i]);
            ui->image({2 * float(i), 0, 2, 8}, {uint16_t(i + 1)});
        }
        CHECK(ui->finish() == Error::ok);
        CHECK(painter->draw(renderer, ui->view(), sizes, 1.5f, &shaders));
        pixels = SDL_RenderReadPixels(renderer, nullptr);
        CHECK(pixels);
        for (size_t i = 0; i < sizes.size(); ++i) {
            const auto color = at(3 * int(i) + 1, 3);
            CHECK(std::abs(int(color.b) - 255 * 8 / (9 + int(i))) <= 1);
            CHECK(std::abs(255 - int(color.g) - 255 * 8 / (23 - int(i))) <= 1);
            CHECK(color.r == (i >= 5 ? 255 : 0));
            SDL_DestroyTexture(sizes[i]);
        }
        SDL_DestroySurface(pixels);
    }

    // Cross the uniform ring boundary with one program and all 32 material
    // slots. The first stripe also spans two vertex chunks. A reused state or
    // a misplaced index offset changes an earlier stripe before readback.
    if (gpu) {
        std::array<Material, 32> stripes{};
        for (size_t i = 0; i < stripes.size(); ++i) {
            stripes[i].shader = 1;
            stripes[i].params[0] = {float(i >= 16), float(i % 2), 0, 1};
        }
        CHECK(ui->begin(screen, 1, {1}) == Error::ok);
        ui->materials(sources.size(), stripes);
        // Put the visible first stripe in the tail chunk. The last stripe
        // covers the padding, so dropping the tail leaves the old frame visible.
        ui->use_material(1);
        for (size_t i = 0; i < sdl::Presenter::chunk; ++i) {
            ui->image({31, 0, 1, screen.h}, {1});
        }
        for (size_t i = 0; i < stripes.size(); ++i) {
            ui->use_material(uint16_t(i + 1));
            ui->image({float(i), 0, 1, screen.h}, {1});
        }
        CHECK(ui->finish() == Error::ok);
        CHECK(painter->draw(renderer, ui->view(), pages, 2, &shaders));
        CHECK(painter->stats().draws == stripes.size() + 1);
        pixels = SDL_RenderReadPixels(renderer, nullptr);
        CHECK(pixels && pixels->w == 64 && pixels->h == 48);
        for (int i = 0; i < 32; ++i) {
            CHECK(at(2 * i + 1, 24) == rgb((i >= 16 ? 0xff0000u : 0u) | (i % 2 ? 0x00ff00u : 0u)));
        }
        SDL_DestroySurface(pixels);
    }
    shaders.release();
    if (gpu) {
        reloads(renderer, *painter, *ui, page);
    }
    SDL_DestroyTexture(page);
    if (gpu) {
        effects(renderer, *painter, *ui);
    }
}
} // namespace

int main(int argc, char**) {
    if (argc == 1) {
        auto* output = SDL_CreateSurface(64, 48, SDL_PIXELFORMAT_RGBA32);
        auto* renderer = SDL_CreateSoftwareRenderer(output);
        CHECK(renderer);
        exercise(renderer, false);
        SDL_DestroyRenderer(renderer);
        SDL_DestroySurface(output);
    } else {
        CHECK(SDL_Init(SDL_INIT_VIDEO));
#ifdef RIFT_SDL_GLES
        CHECK(SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES));
        CHECK(SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3));
        CHECK(SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0));
        auto* window = SDL_CreateWindow("Rift shader test", 64, 48, SDL_WINDOW_OPENGL);
        CHECK(window);
        auto* renderer = SDL_CreateRenderer(window, "opengles2");
        CHECK(renderer);
        exercise(renderer, true);
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        std::puts("GLES test passed");
#elif defined(RIFT_SDL_SIMULATOR_METAL)
        auto* window =
            SDL_CreateWindow("Rift shader test", 64, 48, SDL_WINDOW_HIDDEN | SDL_WINDOW_METAL);
        CHECK(window);
        auto* renderer = SDL_CreateRenderer(window, "metal");
        CHECK(renderer);
        exercise(renderer, true);
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
#else
        auto* renderer = SDL_CreateGPURenderer(nullptr, nullptr);
        CHECK(renderer);
        std::printf("Offscreen driver %s\n",
                    SDL_GetGPUDeviceDriver(SDL_GetGPURendererDevice(renderer)));
        auto* output =
            SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32, SDL_TEXTUREACCESS_TARGET, 64, 48);
        CHECK(output && SDL_SetRenderTarget(renderer, output));
        exercise(renderer, true);
        CHECK(SDL_SetRenderTarget(renderer, nullptr));
        SDL_DestroyTexture(output);
        SDL_DestroyRenderer(renderer);
#endif
        SDL_Quit();
    }
}
