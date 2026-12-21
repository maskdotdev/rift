#pragma once
#include "spells.hpp"

namespace reader {
// An inline example. Its controls belong to the article and use the same
// coordinate system as the text, including when the page reflows.
struct Lesson {
    static constexpr float turn_ms = 1800;
    static constexpr const char* ids[]{"lesson.copy", "lesson.play", "lesson.time", "lesson.dial"};
    static float height(float width);
    static rift::Rect rune(rift::Rect r, size_t i);
    static rift::Rect control(rift::Rect r, size_t i);
    static const char* step(const Spells& history);
    static void choices(rift::Ui& ui, rift::Rect line, const Spells& history);
    static void paint(rift::Ui& ui, rift::Rect box, const Spells& history, bool copied);
    static rift::Rect face(rift::Rect r);
    static void dial(rift::Ui& ui, rift::Rect r, const Spells& history);
    static void rewind(rift::Ui& ui, rift::Rect box, const Spells& history, bool trip, float travel);
};
} // namespace reader
