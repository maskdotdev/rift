#pragma once

#include <rift/shader_fx/sprite.hpp>
#include <rift/shader_fx/surface.hpp>
#include <type_traits>

namespace rift::shader_fx {

// The type list determines the host program table. Frame slots are independent
// so several sprites can use different settings for the same program.
template <class... Effects> struct Library {
    static_assert(sizeof...(Effects) > 0 && sizeof...(Effects) <= shader_limit);

  private:
    template <class T> static constexpr size_t count = (size_t(std::is_same_v<T, Effects>) + ...);

  public:
    static_assert(((count<Effects> == 1) && ...), "List each effect type once");
    inline static constexpr std::array<FragmentShader, sizeof...(Effects)> programs{
        Effects::program...};

    template <class T> static consteval uint16_t index() {
        static_assert(count<T> == 1, "Add the effect type to this shader library");
        constexpr bool matches[]{std::is_same_v<T, Effects>...};
        for (uint16_t i = 0; i < sizeof...(Effects); ++i) {
            if (matches[i]) {
                return i + 1;
            }
        }
        return 0;
    }

    template <class T> [[nodiscard]] static Material material(const T& effect) {
        return effect.material(index<T>());
    }

    // Install all slots in one transaction. A rejected descriptor yields an
    // invalid material so Ui rejects the whole candidate, including controls.
    template <class... T> static void bind(Ui& ui, const T&... effects) {
        static_assert(sizeof...(T) > 0 && sizeof...(T) <= material_limit);
        const std::array table{material(effects)...};
        ui.materials(programs.size(), table);
    }

    // For conditional effects, keep the returned slots and bind once after
    // collection. An overflow rejects the entire frame, even if the caller
    // skips the draw whose slot could not be reserved.
    template <size_t Capacity> class Table {
        static_assert(Capacity > 0 && Capacity <= material_limit);

      public:
        template <class T> [[nodiscard]] uint16_t add(const T& effect) {
            if (used_ == Capacity) {
                overflow_ = true;
                return 0;
            }
            slots_[used_] = Library::material(effect);
            return ++used_;
        }
        void bind(Ui& ui) const {
            if (overflow_) {
                ui.reject(Error::material);
            } else if (used_) {
                ui.materials(programs.size(), std::span(slots_).first(used_));
            }
        }

      private:
        std::array<Material, Capacity> slots_{};
        uint16_t used_ = 0;
        bool overflow_ = false;
    };
};
} // namespace rift::shader_fx
