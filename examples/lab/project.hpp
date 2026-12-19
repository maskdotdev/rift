#pragma once
#include <cstdio>
#include <rift/agent.hpp>
#include <rift/client.hpp>
#include <rift/reload.hpp>
#include <rift/scene.hpp>

namespace project {
inline constexpr std::array pages{rift::TexturePage{"atlas.png", 2048, 512}};
rift::Viewport viewport(int width, int height, rift::Insets safe = {}, float density = 1);

enum class Mode : uint32_t { orbit, vault, loom, pond, city, flare };
struct Style {
    const char* id;
    const char* label;
};
struct Experiment {
    rift::Shortcut key;
    const char* id;
    const char* name;
    const char* method;
    const char* unit;
    std::array<uint32_t, 3> values;
    std::array<const char*, 3> labels;
    std::array<Style, 2> styles{};
};
inline constexpr Experiment experiments[]{
    {rift::Shortcut::slot1,
     "scene.orbit",
     "Orbit",
     "DEPTH SORT",
     "sprites",
     {256, 1024, 4096},
     {"256", "1,024", "4,096"}},
    {rift::Shortcut::slot2,
     "scene.vault",
     "Vault",
     "VIRTUAL GRID",
     "slots",
     {1000, 100000, 1000000},
     {"1K", "100K", "1M"}},
    {rift::Shortcut::slot3,
     "scene.loom",
     "Loom",
     "BATCH COST",
     "clips",
     {1, 64, 512},
     {"1", "64", "512"}},
    {rift::Shortcut::slot6,
     "scene.pond",
     "Pond",
     "JOINT MOTION",
     "koi",
     {8, 32, 96},
     {"8", "32", "96"},
     {{{"pond.swim", "Free swim"}, {"pond.feed", "Feed koi"}}}},
    {rift::Shortcut::slot7,
     "scene.city",
     "City",
     "ISOMETRIC LIGHT",
     "towers",
     {36, 100, 196},
     {"36", "100", "196"},
     {{{"city.night", "Midnight"}, {"city.dawn", "Sunrise"}}}},
    {rift::Shortcut::slot8,
     "scene.flare",
     "Flare",
     "SPARK TRAILS",
     "sparks",
     {256, 1024, 3072},
     {"256", "1,024", "3,072"},
     {{{"flare.wave", "Cascade"}, {"flare.finale", "Finale"}}}},
};
inline constexpr const char* presets[]{"load.low", "load.medium", "load.high"};
inline constexpr const char* jumps[]{"vault.first", "vault.middle", "vault.last"};
inline constexpr uint32_t cycle_ms = 120000;
inline constexpr uint32_t scroll_units = 1'000'000'000;
inline constexpr uint32_t transition_ms = 1200;

struct Model {
    Mode mode = Mode::orbit;
    std::array<uint32_t, std::size(experiments)> loads{2, 2, 0, 1, 1, 1};
    std::array<bool, std::size(experiments) - size_t(Mode::pond)> styles{};
    uint32_t blend_ms = 0;
    uint32_t time_ms = 0;
    bool paused = false;
    uint32_t anchor = 0, selected = 0;
    const Experiment& experiment() const { return experiments[size_t(mode)]; }
    uint32_t level() const { return loads[size_t(mode)]; }
    uint32_t workload() const { return experiment().values[level()]; }
    bool alternate() const { return mode >= Mode::pond && styles[size_t(mode) - size_t(Mode::pond)]; }
    float blend() const {
        const float t = float(blend_ms) / float(transition_ms);
        return t * t * (3.f - 2.f * t);
    }
};

// Independent of simulation time and build samples. Close each window at the
// first successful presentation at least half a second after the baseline.
class FrameRate final {
  public:
    void add(uint64_t now_ns);
    void clear() { *this = {}; }
    double value() const { return rate_; }

  private:
    uint64_t first_ = 0, last_ = 0;
    uint32_t intervals_ = 0;
    bool started_ = false;
    double rate_ = 0;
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
    void record_present(uint64_t ns, bool interrupted) {
        if (interrupted || model.paused) {
            rate.clear();
        }
        if (!model.paused) {
            rate.add(ns);
        }
    }
    double fps() const { return model.paused ? 0 : rate.value(); }
    void intent(rift::Name name);
    bool intercept(rift::Event event);
    rift::Range visible() const { return published_grid.visible(); }
    void advance(uint32_t ms);
    bool animating() const { return !model.paused; }
    bool shortcut(rift::Shortcut key);
    bool expect(std::string_view key, std::string_view value) const;
    static constexpr uint32_t state_schema = 3;
    void save(rift::reload::Writer& out) const;
    bool restore(rift::reload::Reader& in);
    bool migrate(uint32_t schema, rift::reload::Reader& in);

  private:
    FrameRate rate;
    void reset_timing() {
        history.clear();
        rate.clear();
    }
    bool read_model(rift::reload::Reader& in, bool legacy);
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
        char latency[32] = "null", fps[32] = "null";
        if (app.fps() > 0) {
            std::snprintf(fps, sizeof fps, "%.1f", app.fps());
        }
        if (app.history.size()) {
            std::snprintf(latency, sizeof latency, "%llu",
                          static_cast<unsigned long long>(app.history.p95_ns()));
        }
        const int prefix = std::snprintf(
            bytes.data(), 382,
            "{\"schema\":1,\"scene\":\"%s\",\"workload\":%u,\"time_ms\":%u,\"paused\":%s,"
            "\"selected_slot\":%u,\"first_slot\":%u,\"last_slot\":%u,"
            "\"samples\":%zu,\"build_p95_ns\":%s,\"fps\":%s,\"ui\":",
            m.experiment().name, m.workload(), m.time_ms, m.paused ? "true" : "false", m.selected,
            range.end ? range.first + 1 : 0, range.end, app.history.size(), latency, fps);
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
