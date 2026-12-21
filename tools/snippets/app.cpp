// Context for App member functions defined in a project's app.cpp.
#include <rift/collection.hpp>
#include <rift/shortcuts.hpp>

struct App {
    rift::Ui ui;
    rift::Grid items_grid;
    bool pack_open = false;
    void intent(rift::Name target);
    bool shortcut(rift::Shortcut key);
    bool accelerator(char letter);
    bool intercept(rift::Event event);
    int accessible_status(std::span<char> out) const;
};

// @snippet
