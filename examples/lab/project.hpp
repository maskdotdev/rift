#pragma once
#include <cstdio>
#include <rift/agent.hpp>
#include <rift/client.hpp>
#include <rift/reload.hpp>
#include <rift/scene.hpp>

namespace project {
inline constexpr std::array pages{rift::TexturePage{"atlas.png", 2048, 512}};
rift::Viewport viewport(int width, int height, rift::Insets safe = {}, float density = 1);

enum class Mode : uint32_t { orbit, vault, loom };
struct Experiment {
    const char* id;
    const char* name;
    const char* method;
    const char* unit;
    std::array<uint32_t, 3> values;
    std::array<const char*, 3> labels;
};
inline constexpr Experiment experiments[]{
    {"scene.orbit", "Orbit", "DEPTH SORT", "sprites", {256, 1024, 4096}, {"256", "1,024", "4,096"}},
    {"scene.vault", "Vault", "VIRTUAL GRID", "slots", {1000, 100000, 1000000}, {"1K", "100K", "1M"}},
    {"scene.loom", "Loom", "BATCH COST", "clips", {1, 64, 512}, {"1", "64", "512"}}};
inline constexpr const char* presets[]{"load.low", "load.medium", "load.high"};
inline constexpr const char* jumps[]{"vault.first", "vault.middle", "vault.last"};
inline constexpr uint32_t cycle_ms = 120000;
inline constexpr uint32_t scroll_units = 1'000'000'000;

struct Model {
    Mode mode = Mode::orbit;
    std::array<uint32_t, 3> loads{2, 2, 0};
    uint32_t time_ms = 0;
    bool paused = false;
    uint32_t anchor = 0, selected = 0;
    const Experiment& experiment() const { return experiments[size_t(mode)]; }
    uint32_t level() const { return loads[size_t(mode)]; }
    uint32_t workload() const { return experiment().values[level()]; }
};

// Keep samples in time order for the plot and rank order for nearest-rank p95.
// Updating either index costs at most one pass over the fixed sample window.
class History final {
  public:
    static constexpr size_t capacity = 120;
    void add(uint64_t ns);
    void clear() { count_ = next_ = 0; }
    size_t size() const { return count_; }
    uint64_t p95_ns() const { return count_ ? sorted_[(count_ * 95 - 1) / 100] : 0; }
    uint64_t at(size_t i) const { return samples_[(next_ + capacity - count_ + i) % capacity]; }

  private:
    std::array<uint64_t, capacity> samples_{}, sorted_{};
    size_t count_ = 0, next_ = 0;
};

namespace paint {
class Orbit final {
  public:
    Orbit();
    void draw(rift::Ui&, rift::Scene&, const Model&, rift::Rect field) const;

  private:
    struct Particle {
        float x, z, drift_sin, drift_cos;
        float offset, diameter;
        uint32_t hue;
        uint8_t speed, alpha;
        bool bright;
    };
    std::array<Particle, rift::sprite_limit - 1> cloud_;
};
} // namespace paint

class App final {
  public:
    rift::Ui ui;
    rift::Scene scene;
    paint::Orbit orbit;
    Model model;
    History history;
    [[nodiscard]] rift::Error render(rift::Viewport port);
    void record_build(uint64_t ns) {
        if (!model.paused) {
            history.add(ns);
        }
    }
    void intent(rift::Name name);
    bool intercept(rift::Event event);
    rift::Range visible() const { return published_grid.visible(); }
    void advance(uint32_t ms);
    bool animating() const { return !model.paused; }
    bool shortcut(rift::Shortcut key);
    bool expect(std::string_view key, std::string_view value) const;
    static constexpr uint32_t state_schema = 2;
    void save(rift::reload::Writer& out) const;
    bool restore(rift::reload::Reader& in);

  private:
    rift::Viewport published_port{};
    rift::Grid published_grid{};
    uint32_t focus_slot = 0;
};

// Serialize on demand only. A deterministic replay has no clock samples.
struct Snapshot {
    std::array<char, rift::agent::snapshot_bytes + 384> bytes{};
    const char* read(const App& app, float scale) {
        const auto& m = app.model;
        const auto range = app.visible();
        char latency[32] = "null";
        if (app.history.size()) {
            std::snprintf(latency, sizeof latency, "%llu",
                          static_cast<unsigned long long>(app.history.p95_ns()));
        }
        const int prefix = std::snprintf(
            bytes.data(), 382,
            "{\"schema\":1,\"scene\":\"%s\",\"workload\":%u,\"time_ms\":%u,\"paused\":%s,"
            "\"selected_slot\":%u,\"first_slot\":%u,\"last_slot\":%u,"
            "\"samples\":%zu,\"build_p95_ns\":%s,\"ui\":",
            m.experiment().name, m.workload(), m.time_ms, m.paused ? "true" : "false", m.selected,
            range.end ? range.first + 1 : 0, range.end, app.history.size(), latency);
        if (prefix < 0 || prefix >= 382) {
            return nullptr;
        }
        auto buffer = std::span<char>(bytes).subspan(size_t(prefix), rift::agent::snapshot_bytes);
        const auto result = rift::agent::inspect(app.ui, scale, buffer);
        if (result.empty()) {
            return nullptr;
        }
        const auto end = size_t(prefix) + result.size();
        bytes[end] = '}';
        bytes[end + 1] = 0;
        return bytes.data();
    }
};
} // namespace project
