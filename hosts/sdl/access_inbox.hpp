#pragma once
#include <atomic>
#include <rift/ui.hpp>

namespace rift::sdl {
// One slot crosses from Android's UI thread to SDL. A generation and its
// optional request move together, so replacing a screen invalidates pending
// requests and racing callbacks in one operation. Only SDL calls publish,
// cancel and take. The platform callback does not dereference a Runtime.
class AccessInbox final {
  public:
    struct Request {
        size_t index = control_limit;
        bool press = false;
        explicit operator bool() const { return index < control_limit; }
    };
    uint32_t publish() {
        if (++sequence_ == 0) {
            ++sequence_;
        }
        slot_.store(uint64_t(sequence_) << 32);
        return sequence_;
    }
    bool active() const { return slot_.load() != 0; }
    void cancel() { slot_.store(0); }
    bool post(uint32_t generation, size_t index, bool press) {
        if (!generation || index >= control_limit) {
            return false;
        }
        auto before = slot_.load();
        if (uint32_t(before >> 32) != generation || (before & activation)) {
            return false;
        }
        // A newer focus may replace focus. Never dislodge an activation.
        const auto after = (before & screen) | (index + 1) | (press ? activation : 0);
        return slot_.compare_exchange_strong(before, after);
    }
    Request take() {
        const auto value = slot_.fetch_and(screen);
        if (!(value & index_mask)) {
            return {};
        }
        return {size_t(value & index_mask) - 1, bool(value & activation)};
    }

  private:
    static constexpr uint64_t screen = 0xffffffff00000000ull;
    static constexpr uint64_t activation = 1ull << 31, index_mask = activation - 1;
    std::atomic<uint64_t> slot_{};
    uint32_t sequence_ = 0;
};
} // namespace rift::sdl
