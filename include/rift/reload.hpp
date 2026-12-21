#pragma once

#include <array>
#include <cstddef>
#include <cstdint>

namespace rift::reload {
// Only app-owned scalar state crosses a reload. No pointers, padding, GPU handles
// or implied compatibility between different builds. Hosts must restore into a
// fresh candidate and publish it only after a successful render.
struct State {
    uint32_t schema = 0;
    uint32_t count = 0;
    std::array<uint32_t, 4096> words{};
    bool operator==(const State&) const = default;
};

// Appends words from count zero. Writing past the capacity fails the writer.
class Writer final {
  public:
    explicit Writer(State& target) : state_(target) { state_.count = 0; }
    void write(uint32_t value) {
        if (!valid_ || state_.count >= state_.words.size()) {
            valid_ = false;
            return;
        }
        state_.words[state_.count++] = value;
    }
    bool ok() const { return valid_; }

  private:
    State& state_;
    bool valid_ = true;
};

// Reads words in order. A read past the end or above maximum returns zero
// and fails the reader for good.
class Reader final {
  public:
    explicit Reader(const State& source) : state_(source) {}
    // Validate before narrowing, indexing a table, or converting to an enum.
    [[nodiscard]] uint32_t read(uint32_t maximum = UINT32_MAX) {
        if (!valid_ || index_ >= state_.count || index_ >= state_.words.size() ||
            state_.words[index_] > maximum) {
            valid_ = false;
            return 0;
        }
        return state_.words[index_++];
    }
    bool done() const { return valid_ && index_ == state_.count; }

  private:
    const State& state_;
    size_t index_ = 0;
    bool valid_ = true;
};

// Stamps App::state_schema and calls app.save(writer).
template <class App> [[nodiscard]] bool save(const App& app, State& state) {
    static_assert(App::state_schema > 0);
    state.schema = App::state_schema;
    Writer writer(state);
    app.save(writer);
    return writer.ok();
}
// Rejects schema zero and newer schemas. An older schema needs migrate().
// Every word must be read. See docs/api.md#reload-state.
template <class App> [[nodiscard]] bool restore(App& candidate, const State& state) {
    if (state.count > state.words.size() || !state.schema || state.schema > App::state_schema) {
        return false;
    }
    Reader reader(state);
    if (state.schema == App::state_schema) {
        return candidate.restore(reader) && reader.done();
    }
    // Only the game knows which older layouts can be decoded safely.
    if constexpr (requires { candidate.migrate(state.schema, reader); }) {
        return candidate.migrate(state.schema, reader) && reader.done();
    }
    return false;
}
} // namespace rift::reload
