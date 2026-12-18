// Conformance check for a host which owns its own input and graphics API.
// This does not exercise any proprietary SDK.
#include "project.hpp"
#include <cstdio>
#include <memory>

int main() {
    using namespace rift;
    auto client = std::make_unique<Client<project::App>>();
    auto& app = client->app;
    const Viewport port = project::viewport(1920, 1080, {80, 45, 80, 45}, 1);
    if (app.render(port) != Error::ok) {
        return 1;
    }
    (void)client->input({EventKind::next});
    if (!client->input({EventKind::accept})) {
        return 2;
    }
    client->advance(16);
    if (app.render(port) != Error::ok) {
        return 3;
    }
    const auto frame = app.ui.view();
    size_t consumed = 0;
    for (const auto& batch : frame.batches) {
        if (batch.first != consumed || batch.count == 0 || batch.page > project::pages.size() ||
            batch.clip.empty() || batch.count > frame.quads.size() - consumed) {
            return 4;
        }
        consumed += batch.count;
    }
    if (!consumed || consumed != frame.quads.size()) {
        return 5;
    }
    std::printf("{\"host\":\"headless\",\"quads\":%zu,\"controls\":%zu}\n", consumed,
                frame.controls.size());
}
