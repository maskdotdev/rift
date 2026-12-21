// Context for painting the visible rows of a scrolling list.
#include <rift/collection.hpp>

#include <span>

struct Item {
    const char* id;
    const char* title;
};
void draw_item(rift::Ui& ui, rift::Rect box, const Item& item, rift::State state);

[[maybe_unused]] static void frame(rift::Ui& ui, const rift::Grid& items_grid,
                                   std::span<const Item> items) {
// @snippet
}
