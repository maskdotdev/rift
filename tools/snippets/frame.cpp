// Context for fragments that paint inside one frame of a project's render().
#include <rift/client.hpp>
#include <rift/collection.hpp>
#include <rift/scene.hpp>
#include <rift/shortcuts.hpp>
#include <rift/text.hpp>

namespace atlas {
inline const rift::Font body{};
}

[[maybe_unused]] static void frame(rift::Ui& ui, rift::Viewport v, rift::Scene& scene) {
    (void)ui, (void)v, (void)scene;
// @snippet
}
