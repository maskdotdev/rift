#include "commands.hpp"
#include <rift/inbox.hpp>
#include <rift/sdl.hpp>
#include <rift/textures.hpp>

#include <array>
#include <cstdio>
#include <cstdlib>
#include <memory>
#define CHECK(...)                                                                                     \
    do {                                                                                               \
        if (!(__VA_ARGS__)) {                                                                          \
            std::fprintf(stderr, "failure at %d: %s, SDL %s\n", __LINE__, #__VA_ARGS__,                \
                         SDL_GetError());                                                              \
            std::abort();                                                                              \
        }                                                                                              \
    } while (0)
namespace {
using namespace rift;

void inbox() {
    sdl::Inbox queue;
    CHECK(queue.valid());
    sdl::Events burst;
    SDL_Event e{};
    e.type = SDL_EVENT_MOUSE_MOTION;
    for (size_t i = 0; i < 2000; ++i) {
        e.motion.x = float(i);
        queue.post(e);
    }
    queue.take(burst);
    CHECK(!burst.cancel && !burst.overflow && burst.count == 1 && burst.input[0].motion.x == 1999);
    e.type = SDL_EVENT_KEY_DOWN;
    for (size_t i = 0; i <= sdl::Events::capacity; ++i) {
        queue.post(e);
    }
    e.type = SDL_EVENT_MOUSE_BUTTON_UP;
    queue.post(e);
    queue.take(burst);
    CHECK(burst.overflow && burst.cancel && burst.redraw && !burst.count);
    queue.post(e);
    queue.take(burst);
    CHECK(!burst.overflow && burst.count == 1);
    queue.post(e);
    e.type = SDL_EVENT_WILL_ENTER_BACKGROUND;
    queue.post(e);
    e.type = SDL_EVENT_MOUSE_BUTTON_UP;
    queue.post(e);
    queue.take(burst);
    CHECK(burst.count == 0 && burst.cancel && burst.activity == sdl::Events::Activity::background);
    e.type = SDL_EVENT_DID_ENTER_FOREGROUND;
    queue.post(e);
    e.type = SDL_EVENT_RENDER_DEVICE_RESET;
    queue.post(e);
    queue.take(burst);
    CHECK(burst.reset && burst.redraw && burst.activity == sdl::Events::Activity::foreground);
    queue.take(burst);
    CHECK(!burst.reset && !burst.cancel && !burst.redraw && burst.count == 0);
}
void input() {
    constexpr Rect bounds{0, 0, 400, 800};
    SDL_Event e{};
    Event out{};
    e.type = SDL_EVENT_FINGER_DOWN;
    e.tfinger.touchID = 1;
    e.tfinger.fingerID = 4001;
    e.tfinger.x = .25f;
    e.tfinger.y = .5f;
    CHECK(sdl::translate(e, bounds, 1200, 2400, out));
    CHECK(out.kind == EventKind::down && out.position == Point{100, 400} && out.pointer == 4001 &&
          out.touch_device == 1);
    e = {};
    e.type = SDL_EVENT_MOUSE_BUTTON_UP;
    e.button.x = 300;
    e.button.y = 1200;
    e.button.button = SDL_BUTTON_LEFT;
    CHECK(sdl::translate(e, bounds, 1200, 2400, out));
    CHECK(out.kind == EventKind::up && out.position == Point{100, 400} && !out.pointer);
    e.button.which = SDL_TOUCH_MOUSEID;
    CHECK(!sdl::translate(e, bounds, 1200, 2400, out));
    e = {};
    e.type = SDL_EVENT_KEY_DOWN;
    e.key.key = SDLK_SPACE;
    e.key.repeat = true;
    CHECK(!sdl::translate(e, bounds, 400, 800, out));
    e.key.repeat = false;
    CHECK(sdl::translate(e, bounds, 400, 800, out) && out.kind == EventKind::accept);
    e = {};
    e.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN;
    e.gbutton.button = SDL_GAMEPAD_BUTTON_DPAD_DOWN;
    CHECK(sdl::translate(e, bounds, 400, 800, out) && out.kind == EventKind::below);
    e.gbutton.button = SDL_GAMEPAD_BUTTON_SOUTH;
    CHECK(sdl::translate(e, bounds, 400, 800, out) && out.kind == EventKind::accept);
    e = {};
    e.type = SDL_EVENT_MOUSE_WHEEL;
    e.wheel.mouse_x = 150;
    e.wheel.mouse_y = 90;
    e.wheel.y = -1.5f;
    CHECK(sdl::translate(e, bounds, 600, 1200, out));
    CHECK(out.kind == EventKind::wheel && out.position == Point{100, 60} && out.wheel_lines == 1.5f);
    e.wheel.direction = SDL_MOUSEWHEEL_FLIPPED;
    CHECK(sdl::translate(e, bounds, 600, 1200, out) && out.wheel_lines == -1.5f);
    e.type = SDL_EVENT_WINDOW_FOCUS_LOST;
    CHECK(sdl::translate(e, bounds, 400, 800, out) && out.kind == EventKind::cancel);
}
void letters() {
    struct Menu {
        Ui ui;
        char picked = 0;
        bool accelerator(char letter) {
            picked = letter;
            return letter == 'I';
        }
        bool shortcut(Shortcut) { std::abort(); }
        void intent(Name) { std::abort(); }
    };
    struct Legacy {
        Ui ui;
        bool shortcut(Shortcut key) { return key == Shortcut::menu; }
        void intent(Name) { std::abort(); }
    };
    auto client = std::make_unique<Client<Menu>>();
    auto original = std::make_unique<Client<Legacy>>();
    for (char c = 'a'; c <= 'z'; ++c) {
        SDL_Event e{};
        e.type = SDL_EVENT_KEY_DOWN;
        e.key.key = SDL_Keycode(c);
        const char canonical = char(c - 'a' + 'A');
        CHECK(sdl::accelerator(e) == canonical);
        CHECK(commands::key(*client, std::string_view(&c, 1)) == (c == 'i'));
        CHECK(client->app.picked == canonical);
        CHECK(commands::key(*original, std::string_view(&c, 1)) == (c == 'b'));
        Shortcut key = Shortcut::back;
        CHECK(sdl::shortcut(e, key) == (c == 'b'));
        CHECK(key == (c == 'b' ? Shortcut::menu : Shortcut::back));
        e.key.mod = SDL_KMOD_SHIFT;
        CHECK(sdl::accelerator(e) == canonical);
        e.key.repeat = true;
        CHECK(!sdl::accelerator(e));
        e.key.repeat = false;
        e.type = SDL_EVENT_KEY_UP;
        CHECK(!sdl::accelerator(e));
    }
    CHECK(!client->accelerator('[') && !client->accelerator('1'));
    auto& ui = client->app.ui;
    CHECK(ui.begin({0, 0, 44, 44}) == Error::ok);
    CHECK(!client->accelerator('I'));
    ui.reject(Error::layout);
    CHECK(ui.finish() == Error::layout && !client->accelerator('I'));
    CHECK(client->app.picked == 'Z');
}
void modified_input() {
    SDL_Event raw{};
    raw.type = SDL_EVENT_KEY_DOWN;
    for (const auto mod : {SDL_KMOD_CTRL, SDL_KMOD_ALT, SDL_KMOD_GUI, SDL_KMOD_MODE}) {
        raw.key.mod = SDL_Keymod(mod);
        for (const auto code :
             {SDLK_B, SDLK_ESCAPE, SDLK_1, SDLK_0, SDLK_RETURN, SDLK_SPACE, SDLK_RIGHT, SDLK_TAB}) {
            raw.key.key = code;
            Shortcut key{};
            Event event{};
            CHECK(!sdl::accelerator(raw));
            CHECK(!sdl::shortcut(raw, key));
            CHECK(!sdl::translate(raw, {0, 0, 390, 844}, 390, 844, event));
        }
    }
    raw.key.mod = SDL_KMOD_SHIFT;
    raw.key.key = SDLK_1;
    Shortcut key{};
    CHECK(!sdl::shortcut(raw, key));
    raw.key.key = SDLK_TAB;
    Event event{};
    CHECK(sdl::translate(raw, {0, 0, 390, 844}, 390, 844, event) && event.kind == EventKind::previous);
}

void number_row() {
    struct Recorder {
        Shortcut last = Shortcut::back;
        bool bound = true;
        bool shortcut(Shortcut key) {
            last = key;
            return bound;
        }
        bool input(Event) { std::abort(); }
    } recorder;
    constexpr std::string_view digits = "1234567890";
    for (size_t i = 0; i < digits.size(); ++i) {
        SDL_Event event{};
        event.type = SDL_EVENT_KEY_DOWN;
        event.key.key = SDL_Keycode(digits[i]);
        Shortcut key{};
        CHECK(sdl::shortcut(event, key));
        CHECK(size_t(key) == size_t(Shortcut::slot1) + i);
        CHECK(commands::key(recorder, digits.substr(i, 1)) && recorder.last == key);
        event.key.repeat = true;
        CHECK(!sdl::shortcut(event, key));
        event.key.repeat = false;
        event.type = SDL_EVENT_KEY_UP;
        CHECK(!sdl::shortcut(event, key));
    }
    for (const auto bad : {"", "/", ":", "10", "00", "B", "a", "Z"}) {
        CHECK(!commands::key(recorder, bad));
    }
    recorder.bound = false;
    CHECK(!commands::key(recorder, "6") && recorder.last == Shortcut::slot6);
}

void controller() {
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    CHECK(SDL_Init(SDL_INIT_GAMEPAD));
    SDL_VirtualJoystickDesc description;
    SDL_INIT_INTERFACE(&description);
    description.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    description.naxes = SDL_GAMEPAD_AXIS_COUNT;
    description.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    const auto id = SDL_AttachVirtualJoystick(&description);
    CHECK(id);
    auto* pad = SDL_OpenGamepad(id);
    CHECK(pad);
    auto* joystick = SDL_GetGamepadJoystick(pad);
    CHECK(joystick);
    Event event{};
    Stick stick;
    CHECK(!sdl::sample(pad, stick, 0, event));
    CHECK(SDL_SetJoystickVirtualAxis(joystick, SDL_GAMEPAD_AXIS_LEFTX, 23000));
    SDL_UpdateGamepads();
    CHECK(sdl::sample(pad, stick, 7, event) && event.kind == EventKind::right);
    CHECK(!sdl::sample(pad, stick, 8, event));
    CHECK(SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_NORTH, true));
    CHECK(SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_SOUTH, true));
    CHECK(SDL_SetJoystickVirtualButton(joystick, SDL_GAMEPAD_BUTTON_EAST, true));
    SDL_UpdateGamepads();
    bool menu = false, accept = false, back = false;
    SDL_Event raw{};
    for (int i = 0; i < 256 && SDL_PollEvent(&raw); ++i) {
        if (raw.type != SDL_EVENT_GAMEPAD_BUTTON_DOWN || raw.gbutton.which != id) {
            continue;
        }
        Shortcut key{};
        if (sdl::shortcut(raw, key)) {
            menu |= key == Shortcut::menu;
            back |= key == Shortcut::back;
        } else if (sdl::translate(raw, {0, 0, 400, 600}, 400, 600, event)) {
            accept |= event.kind == EventKind::accept;
        }
    }
    CHECK(menu && accept && back);
    CHECK(SDL_DetachVirtualJoystick(id));
    SDL_UpdateGamepads();
    CHECK(!sdl::sample(pad, stick, 1000, event) && !stick.held());
    SDL_CloseGamepad(pad);
    SDL_Quit();
}

void large_gradient() {
    // A high atlas coordinate times a large destination area can overflow
    // SDL's software triangle sampler even when RenderPresent succeeds.
    auto ui = std::make_unique<Ui>();
    auto painter = std::make_unique<sdl::Presenter>();
    auto* dst = SDL_CreateSurface(1024, 640, SDL_PIXELFORMAT_RGBA32);
    CHECK(dst);
    auto* sw = SDL_CreateSoftwareRenderer(dst);
    CHECK(sw);
    auto* sheet = SDL_CreateSurface(2048, 32, SDL_PIXELFORMAT_RGBA32);
    const SDL_Rect green{0, 0, 32, 32};
    CHECK(sheet && SDL_FillSurfaceRect(sheet, nullptr, 0xffffffff));
    CHECK(SDL_FillSurfaceRect(sheet, &green, SDL_MapSurfaceRGBA(sheet, 0, 255, 0, 255)));
    auto* texture = SDL_CreateTextureFromSurface(sw, sheet);
    SDL_DestroySurface(sheet);
    CHECK(texture);

    constexpr Rect screen{0, 0, 512, 320};
    constexpr Image white{1, {1800.f / 2048, .5f, 2.f / 2048, .125f}};
    constexpr Image icon{1, {0, 0, 32.f / 2048, 1}};
    CHECK(ui->begin(screen, 1, white) == Error::ok);
    ui->image(screen, icon);
    ui->gradient(screen, rgb(0xff0000), rgb(0x0000ff));
    ui->image({100, 100, 32, 32}, icon);
    CHECK(ui->finish() == Error::ok);
    CHECK(ui->view().batches.size() == 1);
    // A rejected candidate cannot change what the last frame means.
    CHECK(ui->begin(screen, 1, icon) == Error::ok);
    ui->reject(Error::geometry);
    CHECK(ui->finish() == Error::geometry);
    CHECK(painter->draw(sw, ui->view(), {&texture, 1}, 1));
    CHECK(SDL_RenderPresent(sw));
    CHECK(painter->stats().draws == 1);
    CHECK(painter->draw(sw, ui->view(), {&texture, 1}, 2));
    CHECK(SDL_RenderPresent(sw));
    CHECK(painter->stats().draws == 3 && painter->stats().quads == 3);
    const auto at = [&](int x, int y) {
        Color c;
        CHECK(SDL_ReadSurfacePixel(dst, x, y, &c.r, &c.g, &c.b, &c.a));
        return c;
    };
    const Color top = at(200, 64), bottom = at(900, 576);
    CHECK(top.r > 220 && top.g == 0 && top.b < 35);
    CHECK(bottom.r < 35 && bottom.g == 0 && bottom.b > 220);
    CHECK(at(220, 220) == rgb(0x00ff00));
    SDL_DestroyTexture(texture);
    SDL_DestroyRenderer(sw);
    SDL_DestroySurface(dst);
}

void pixels() {
    auto ui = std::make_unique<Ui>();
    auto renderer = std::make_unique<sdl::Presenter>();
    std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)> dst(
        SDL_CreateSurface(97, 97, SDL_PIXELFORMAT_RGBA32), SDL_DestroySurface);
    CHECK(dst);
    SDL_Renderer* sw = SDL_CreateSoftwareRenderer(dst.get());
    CHECK(sw);
    CHECK(SDL_SetRenderDrawColor(sw, 0, 0, 0, 255) && SDL_RenderClear(sw));
    const Rect screen{0, 0, 100, 100};
    CHECK(ui->begin(screen, 1) == Error::ok);
    ui->image(screen, {1});
    CHECK(ui->finish() == Error::ok);
    CHECK(!renderer->draw(sw, ui->view(), {}, .97f));
    CHECK(renderer->stats().draws == 0);
    SDL_Surface* white = SDL_CreateSurface(32, 32, SDL_PIXELFORMAT_RGBA32);
    CHECK(white && SDL_FillSurfaceRect(white, nullptr, 0xffffffff));
    SDL_Texture* texture = SDL_CreateTextureFromSurface(sw, white);
    SDL_DestroySurface(white);
    CHECK(texture);
    sdl::Textures atlas;
    const std::array mismatch{TexturePage{"rift_sdl_contract.png", 32, 32}};
    const std::array wrong_size{TexturePage{"rift_sdl_contract.png", 8, 8}};
    FILE* scratch = std::fopen("rift_sdl_contract.png", "wbx");
    CHECK(scratch);
    CHECK(std::fclose(scratch) == 0);
    CHECK(SDL_SavePNG(dst.get(), "rift_sdl_contract.png"));
    CHECK(!atlas.load(sw, "", mismatch));
    CHECK(atlas.pages().empty());
    const std::array right_size{TexturePage{"rift_sdl_contract.png", 97, 97}};
    CHECK(atlas.load(sw, "", right_size));
    SDL_ScaleMode mode{};
    CHECK(SDL_GetTextureScaleMode(atlas.pages()[0], &mode) && mode == SDL_SCALEMODE_LINEAR);
    const std::array mixed{right_size[0],
                           TexturePage{"rift_sdl_contract.png", 97, 97, TextureFilter::nearest}};
    CHECK(atlas.load(sw, "", mixed));
    CHECK(SDL_GetTextureScaleMode(atlas.pages()[0], &mode) && mode == SDL_SCALEMODE_LINEAR);
    CHECK(SDL_GetTextureScaleMode(atlas.pages()[1], &mode) && mode == SDL_SCALEMODE_NEAREST);
    const auto* nearest = atlas.pages()[1];
    auto malformed = mixed;
    malformed[1].filter = static_cast<TextureFilter>(255);
    CHECK(!atlas.load(sw, "", malformed));
    CHECK(atlas.pages().size() == 2 && atlas.pages()[1] == nearest);
    CHECK(atlas.load(sw, "", right_size));
    const auto* texture_before = atlas.pages()[0];
    // The application may add temporary pages for one draw. Reset and shutdown
    // must retire these before the host destroys its textures or renderer.
    struct Static {} fixed;
    struct Streaming {
        std::array<SDL_Texture*, 2> slots{};
        SDL_Texture* extra;
        void release_textures() { slots = {}; }
        std::span<SDL_Texture* const> texture_pages(SDL_Renderer* renderer,
                                                   std::span<SDL_Texture* const> base) {
            CHECK(renderer && base.size() == 1);
            slots = {base.front(), extra};
            return slots;
        }
    } dynamic{{}, texture};
    CHECK(sdl::draw_pages(fixed, sw, atlas.pages()).data() == atlas.pages().data());
    sdl::release_pages(fixed);
    const auto pages = sdl::draw_pages(dynamic, sw, atlas.pages());
    CHECK(pages.size() == 2 && pages[0] == texture_before && pages[1] == texture);
    sdl::release_pages(dynamic);
    CHECK(!dynamic.slots[0] && !dynamic.slots[1] && atlas.pages()[0] == texture_before);
    CHECK(!atlas.load(sw, "", wrong_size));
    CHECK(atlas.pages().size() == 1 && atlas.pages()[0] == texture_before);
    atlas.release();
    CHECK(atlas.pages().empty());
    CHECK(SDL_RemovePath("rift_sdl_contract.png"));
    CHECK(ui->begin(screen, 1) == Error::ok);
    {
        Clip clip(*ui, {10, 10, 80, 80});
        ui->nine_slice(screen, {1}, {19, 19, 19, 19}, {.125f, .125f, .125f, .125f}, rgb(0xff0000));
    }
    for (size_t i = 0; i < 2049; ++i) {
        ui->fill({0, 0, 1, 1}, rgb(0x00ff00));
    }
    CHECK(ui->finish() == Error::ok);
    CHECK(renderer->draw(sw, ui->view(), {&texture, 1}, .97f));
    CHECK(SDL_RenderPresent(sw));
    CHECK(renderer->stats().draws == 3 && renderer->stats().clips == 2);
    for (int y = 2; y < 97; ++y) {
        for (int x = 2; x < 97; ++x) {
            Uint8 r, g, b, a;
            CHECK(SDL_ReadSurfacePixel(dst.get(), x, y, &r, &g, &b, &a));
            const bool inside = x >= 9 && x < 88 && y >= 9 && y < 88;
            CHECK(r == (inside ? 255 : 0) && !g && !b && a == 255);
        }
    }
    SDL_DestroyTexture(texture);

    // An asymmetric texture distinguishes a mirror from a moved rectangle.
    SDL_Surface* halves = SDL_CreateSurface(16, 16, SDL_PIXELFORMAT_RGBA32);
    SDL_Rect left{0, 0, 8, 16};
    CHECK(halves && SDL_FillSurfaceRect(halves, nullptr, SDL_MapSurfaceRGB(halves, 0, 0, 255)));
    CHECK(SDL_FillSurfaceRect(halves, &left, SDL_MapSurfaceRGB(halves, 255, 0, 0)));
    texture = SDL_CreateTextureFromSurface(sw, halves);
    SDL_DestroySurface(halves);
    CHECK(texture);
    CHECK(ui->begin(screen, 1) == Error::ok);
    ui->sprite({4, 4, 32, 32}, {1}, {.flip_x = true});
    ui->sprite({44, 4, 32, 32}, {1}, {1.57079632679f});
    CHECK(ui->finish() == Error::ok);
    CHECK(renderer->draw(sw, ui->view(), {&texture, 1}, 1));
    CHECK(SDL_RenderPresent(sw));
    CHECK(renderer->stats().draws == 1);
    const auto at = [&](int x, int y) {
        Color c{};
        CHECK(SDL_ReadSurfacePixel(dst.get(), x, y, &c.r, &c.g, &c.b, &c.a));
        return c;
    };
    CHECK(at(10, 20) == rgb(0x0000ff) && at(30, 20) == rgb(0xff0000));
    CHECK(at(60, 10) == rgb(0xff0000) && at(60, 30) == rgb(0x0000ff));
    SDL_DestroyTexture(texture);
    SDL_DestroyRenderer(sw);
}
} // namespace

int main() {
    inbox();
    input();
    letters();
    modified_input();
    number_row();
    pixels();
    large_gradient();
    controller();
    std::puts("SDL input, virtual controller, lifecycle, overflow and software raster checks passed");
}
