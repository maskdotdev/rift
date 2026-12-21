// Host-only compiler. Bake the RPG from examples/ruins, the lab from
// examples/lab or the documentation reader from site/reader. No font
// rasterizer is linked into Rift.
#include <SDL3/SDL.h>
#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_MULTIPLE_MASTERS_H

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <memory>

namespace {
using Surface = std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)>;
constexpr int width = 2048, height = 512;
// The site draws the lab on texture page 1 and the documentation on page 2.
uint16_t font_page = 1;
struct Pixel {
    uint8_t r, g, b, a;
};
static_assert(sizeof(Pixel) == 4);
[[noreturn]] void die(const char* error) {
    std::fprintf(stderr, "bake: %s (%s)\n", error, SDL_GetError());
    std::exit(1);
}
Pixel& at(SDL_Surface* surface, int x, int y) {
    if (x < 0 || y < 0 || x >= surface->w || y >= surface->h) {
        die("out of atlas space");
    }
    auto* row = static_cast<uint8_t*>(surface->pixels) + y * surface->pitch;
    return reinterpret_cast<Pixel*>(row)[x];
}
void sprites(SDL_Surface* atlas, const char* path, int n, int stride, int y_start, int size) {
    Surface original(SDL_LoadPNG(path), SDL_DestroySurface);
    if (!original || original->w != 1254 || original->h != 1254) {
        die(path);
    }
    Surface source(SDL_ConvertSurface(original.get(), SDL_PIXELFORMAT_RGBA32), SDL_DestroySurface);
    if (!source) {
        die("cannot unpack sprite sheet");
    }
    // Average premultiplied color, then return straight alpha. Dropping transparent
    // texels from the color average avoids dark halos on a bright background.
    for (int i = 0; i < n * n; ++i) {
        const int dst_x = (i % (1024 / stride)) * stride + (stride - size) / 2;
        const int dst_y = (i / (1024 / stride)) * stride + y_start + (stride - size) / 2;
        for (int y = 0; y < size; ++y) {
            for (int x = 0; x < size; ++x) {
                uint32_t r = 0, g = 0, b = 0, a = 0;
                constexpr int samples = 4;
                for (int sy = 0; sy < samples; ++sy) {
                    for (int sx = 0; sx < samples; ++sx) {
                        const int u =
                            ((i % n * size + x) * 8 + 2 * sx + 1) * source->w / (n * size * 8);
                        const int v =
                            ((i / n * size + y) * 8 + 2 * sy + 1) * source->h / (n * size * 8);
                        Pixel p = at(source.get(), u, v);
                        a += p.a;
                        r += uint32_t(p.a) * p.r;
                        g += uint32_t(p.a) * p.g;
                        b += uint32_t(p.a) * p.b;
                    }
                }
                auto& out = at(atlas, dst_x + x, dst_y + y);
                if (a > 0) {
                    out = {uint8_t(r / a), uint8_t(g / a), uint8_t(b / a), uint8_t(a / 16)};
                }
            }
        }
    }
}

void masks(SDL_Surface* atlas) {
    for (int y = 0; y < 64; ++y) {
        for (int x = 0; x < 64; ++x) {
            const float dx = float(x) - 31.5f, dy = float(y) - 31.5f;
            const float distance = std::sqrt(dx * dx + dy * dy);
            const float t = std::max(0.f, 1.f - distance / 31);
            auto mask = [&](int start, float alpha) {
                const auto value = uint8_t(std::clamp(alpha * 255.f + .5f, 0.f, 255.f));
                at(atlas, atlas->w - 1024 + start + x, 448 + y) = {255, 255, 255, value};
            };
            mask(0, 31.f - distance);
            mask(128, t * t * (3 - 2 * t));
            mask(256, 2.f - std::abs(distance - 29));
            mask(384, 1);
            mask(512, std::min(31.f - std::max(std::abs(dx), std::abs(dy)),
                               55.f - std::abs(dx) - std::abs(dy)));
        }
    }
}

// A sharp edge for the eclipse at desktop density. The 64 px mask is
// still useful for the smaller particles, where filtering softens the edge.
void eclipse(SDL_Surface* atlas) {
    for (int y = 0; y < 256; ++y) {
        for (int x = 0; x < 256; ++x) {
            const float d = std::hypot(float(x) - 127.5f, float(y) - 127.5f);
            const float edge = std::clamp(127.f - d, 0.f, 1.f);
            at(atlas, 1024 + x, 176 + y) = {255, 255, 255, uint8_t(edge * 255 + .5f)};
        }
    }
}

struct Shelf {
    int left = 1026, width_px = width, height_px = height;
    int x = left, y = 2, line = 0;
    void place(int w, int h) {
        if (x + w + 2 >= width_px) {
            x = left;
            y += line + 4;
            line = 0;
        }
        if (y + h + 2 >= height_px || x + w + 2 >= width_px) {
            die("font atlas full");
        }
        line = std::max(line, h);
    }
};

void bake_font(FT_Library lib, SDL_Surface* atlas, Shelf& shelf, FILE* header, const char* file,
               const char* name, int em, int weight, const char* ascii_subset = nullptr) {
    FT_Face face = nullptr;
    if (FT_New_Face(lib, file, 0, &face)) {
        die(file);
    }
    FT_Fixed coordinate = FT_Fixed(weight) << 16;
    if ((FT_HAS_MULTIPLE_MASTERS(face) && weight &&
         FT_Set_Var_Design_Coordinates(face, 1, &coordinate)) ||
        FT_Set_Pixel_Sizes(face, 0, unsigned(em))) {
        die("font settings");
    }
    if (!FT_Get_Char_Index(face, '?') || !FT_Get_Char_Index(face, 'H')) {
        die("font needs H and a question mark");
    }
    const auto flags = FT_LOAD_RENDER | FT_LOAD_TARGET_NORMAL;
    if (FT_Load_Char(face, 'H', flags)) {
        die("missing H");
    }
    const int cap = face->glyph->bitmap_top;
    std::fprintf(header, "inline constexpr rift::Glyph %s_glyphs[]{\n", name);
    const auto pack = [&](uint32_t scalar) {
        if (ascii_subset && scalar != '?' &&
            (scalar > 126 || !std::strchr(ascii_subset, int(scalar)))) {
            return;
        }
        if (!FT_Get_Char_Index(face, scalar)) {
            return;
        }
        if (FT_Load_Char(face, scalar, flags)) {
            die("rasterizing glyph");
        }
        const auto& bitmap = face->glyph->bitmap;
        if (bitmap.pixel_mode != FT_PIXEL_MODE_GRAY) {
            die("expected gray coverage");
        }
        const int w = int(bitmap.width), h = int(bitmap.rows);
        shelf.place(w, h);
        for (int y = -1; y <= h; ++y) {
            for (int x = -1; x <= w; ++x) {
                const bool in = x >= 0 && y >= 0 && x < w && y < h;
                const uint8_t alpha = in ? bitmap.buffer[y * bitmap.pitch + x] : uint8_t(0);
                at(atlas, shelf.x + x, shelf.y + y) = {255, 255, 255, alpha};
            }
        }
        std::fprintf(header, "    {%u, %d, %d, %d, %d, %d, %d, %d},\n", scalar, shelf.x, shelf.y, w, h,
                     face->glyph->bitmap_left, face->glyph->bitmap_top,
                     int((face->glyph->advance.x + 32) / 64));
        shelf.x += w + 4;
    };
    for (uint32_t c = 32; c <= 126; ++c) {
        pack(c);
    }
    for (uint32_t c = 160; c <= 255; ++c) {
        pack(c);
    }
    for (uint32_t c : {0x152u, 0x153u, 0x178u, 0x2013u, 0x2014u, 0x2018u, 0x2019u, 0x201cu, 0x201du,
                       0x2022u, 0x2026u, 0x2190u, 0x2192u, 0x2212u}) {
        pack(c);
    }
    std::fprintf(header, "};\ninline const rift::Font %s{%s_glyphs, %u, %d, %d, %d, %d};\n", name,
                 name, unsigned(font_page), atlas->w, atlas->h, em, cap);
    FT_Done_Face(face);
}
} // namespace

int main(int argc, char** argv) {
    const bool single = argc == 3 && std::strcmp(argv[1], "--font") == 0;
    const bool fonts = argc == 4 && std::strcmp(argv[1], "--fonts") == 0;
    const bool lab = argc == 2 && std::strcmp(argv[1], "--lab") == 0;
    const bool docs = argc == 2 && std::strcmp(argv[1], "--docs") == 0;
    if (!single && !fonts && !lab && !docs && argc != 1) {
        die("usage: rift_bake [--font font.ttf | --fonts body.ttf title.ttf | --lab | --docs]");
    }
    const int w = single || fonts ? 1024 : width, h = docs ? 1536 : single ? 256 : height;
    Surface atlas(SDL_CreateSurface(w, h, SDL_PIXELFORMAT_RGBA32), SDL_DestroySurface);
    if (!atlas) {
        die("atlas allocation");
    }
    if (!SDL_FillSurfaceRect(atlas.get(), nullptr, 0)) {
        die("clear");
    }
    if (single || docs) {
        for (int y = h - 8; y < h; ++y) {
            for (int x = w - 8; x < w; ++x) {
                at(atlas.get(), x, y) = {255, 255, 255, 255};
            }
        }
    } else {
        if (lab) {
            sprites(atlas.get(), "../ruins/art/items.png", 4, 128, 256, 120);
            eclipse(atlas.get());
        } else if (!fonts) {
            sprites(atlas.get(), "art/actors.png", 2, 256, 0, 248);
            sprites(atlas.get(), "art/items.png", 4, 128, 256, 120);
        }
        masks(atlas.get());
    }
    FT_Library lib;
    if (FT_Init_FreeType(&lib)) {
        die("initialize FreeType");
    }
    FILE* header = std::fopen("atlas.hpp", "wb");
    if (!header) {
        die("write metrics");
    }
    const char* ns = docs ? "reader::atlas" : (single || fonts || lab) ? "project::atlas" : "ruins::atlas";
    std::fprintf(
        header,
        "// Generated by tools/bake.cpp\n#pragma once\n#include <rift/text.hpp>\nnamespace %s {\n", ns);
    Shelf shelf = single || docs ? Shelf{2, w, h - 8} : Shelf{};
    if (docs) {
        // Give 3x phone screens and 2x desktops enough coverage samples per
        // stem. The browser stores just the alpha channel of this page.
        font_page = 2;
        const char* sans = "../../examples/ruins/fonts/SourceSans3.ttf";
        bake_font(lib, atlas.get(), shelf, header, sans, "body", 68, 440);
        bake_font(lib, atlas.get(), shelf, header, sans, "strong", 68, 660);
        bake_font(lib, atlas.get(), shelf, header, "fonts/SourceCodePro-Regular.ttf", "mono", 60, 0);
        bake_font(lib, atlas.get(), shelf, header, sans, "heading", 96, 660,
                  " !\"#$%&'()*+,-./0123456789:;<=>?@ABCDEFGHIJKLMNOPQRSTUVWXYZ[\\]^_`"
                  "abcdefghijklmnopqrstuvwxyz{|}~");
        bake_font(lib, atlas.get(), shelf, header, "../../examples/ruins/fonts/Alegreya.ttf", "display",
                  172, 700, " ?ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz.");
        std::fprintf(header,
                     "inline constexpr rift::Image white{2, {%d.f/%d,%d.f/%d,1.f/%d,1.f/%d}};\n",
                     w - 4, w, h - 4, h, w, h);
    } else if (single) {
        bake_font(lib, atlas.get(), shelf, header, argv[2], "body", 36, 570);
        std::fprintf(
            header,
            "inline constexpr rift::Image white{1, {1020.f/1024,252.f/256,1.f/1024,1.f/256}};\n");
    } else if (fonts) {
        shelf = Shelf{2, w, h - 64};
        bake_font(lib, atlas.get(), shelf, header, argv[2], "body", 34, 610);
        bake_font(lib, atlas.get(), shelf, header, argv[3], "title", 48, 650);
    } else if (lab) {
        // The titles use a small alphabet. Spend the actor area on large,
        // sharp lettering while keeping a single page for the whole lab.
        shelf.height_px = 176;
        bake_font(lib, atlas.get(), shelf, header, "../ruins/fonts/SourceSans3.ttf", "body", 34, 610);
        Shelf titles{2, 1024, 256};
        bake_font(lib, atlas.get(), titles, header, "../ruins/fonts/Alegreya.ttf", "title", 158, 650,
                  "Orbit Vault Loom Pond City Flare");
    } else {
        bake_font(lib, atlas.get(), shelf, header, "fonts/SourceSans3.ttf", "body", 34, 610);
        bake_font(lib, atlas.get(), shelf, header, "fonts/Alegreya.ttf", "title", 48, 650);
    }
    std::fprintf(header, "} // namespace %s\n", ns);
    if (std::fclose(header) != 0) {
        die("flush metrics");
    }
    if (!single && !docs && shelf.y + shelf.line + 2 > 448) {
        die("glyphs overlap mask strip");
    }
    FT_Done_FreeType(lib);
    if (!SDL_SavePNG(atlas.get(), "assets/atlas.png")) {
        die("save atlas");
    }
    std::printf("atlas %dx%d, shelf %d\n", w, h, shelf.y + shelf.line);
}
