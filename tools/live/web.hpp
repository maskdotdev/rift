#pragma once
// Included only in the opt-in Emscripten development module, after Runtime.
#include <rift/reload.hpp>

namespace {
struct Transfer {
    rift::reload::State state;
    rift::Name focus;
};
static_assert(sizeof(Transfer) == sizeof(rift::reload::State) + sizeof(rift::Name));
} // namespace

// clang-format off
EM_JS(void, rift_copy_from_game, (const void* address, int length), {
    Module['riftTransfer'] = HEAPU8.slice(address, address + length);
});
EM_JS(int, rift_copy_to_game, (void* address, int length), {
    const data = Module['riftTransfer'];
    if (!data || data.length !== length) return 0;
    HEAPU8.set(data, address);
    return 1;
});
// clang-format on

extern "C" EMSCRIPTEN_KEEPALIVE int rift_save() {
    if (!live || !live->game.ui().view().revision) {
        return 0;
    }
    static Transfer packet;
    packet = {};
    if (!rift::reload::save(live->game.client.app, packet.state)) {
        return 0;
    }
    if (live->game.ui().navigation()) {
        packet.focus = live->game.ui().focused();
    }
    rift_copy_from_game(&packet, sizeof packet);
    return 1;
}

extern "C" EMSCRIPTEN_KEEPALIVE int rift_restore() {
    if (!live || live->port.scale <= 0) {
        return 0;
    }
    static Transfer packet;
    const int copied = rift_copy_to_game(&packet, sizeof packet);
    if (!copied || packet.focus.data.back() != 0 ||
        !rift::reload::restore(live->game.client.app, packet.state)) {
        return 0;
    }
    live->inbox.take(live->events);
    live->game.ui().cancel();
    if (live->game.render(live->port) != rift::Error::ok) {
        return 0;
    }
    if (packet.focus) {
        live->game.ui().focus(packet.focus.view());
    }
    live->dirty = true;
    live->last_ms = SDL_GetTicks();
    return live->iterate() ? 1 : 0;
}
