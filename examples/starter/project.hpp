#pragma once
#include <rift/agent.hpp>
#include <rift/client.hpp>
#include <rift/reload.hpp>

namespace project {
using Snapshot = rift::agent::Snapshot;
inline constexpr std::array pages{rift::TexturePage{"atlas.png", 1024, 256}};
rift::Viewport viewport(int width, int height, rift::Insets safe = {}, float density = 1);

class App final {
  public:
    rift::Ui ui;
    [[nodiscard]] rift::Error render(rift::Viewport view);
    void intent(rift::Name name);
    bool intercept(rift::Event event);
    void advance(uint32_t ms);
    bool animating() const { return remaining > 0; }

    static constexpr uint32_t state_schema = 2;
    void save(rift::reload::Writer& out) const;
    bool restore(rift::reload::Reader& in);

  private:
    uint32_t selected = 0, origin = 2, remaining = 0;
    rift::Grid grid{};
    const char* request_focus = nullptr;
};
} // namespace project
