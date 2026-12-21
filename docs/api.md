# API reference

This page lists every public declaration in the core headers. Include them
as `<rift/...>`. Names live in namespace `rift` unless a section names a
nested namespace. Positions and sizes are logical units unless a name ends
in `_px` or `_ms`. Read the [frame contract](design.md) first. The
[error codes](#error-codes) table lists every rejection. The
[header index](#header-index) names every header, including the optional
effect packs.

A call that fails closed keeps the first error in the current frame. Later
drawing in that frame does nothing. `Ui::finish` returns the error, the last
good view stays published, and input is refused until the next `Ui::begin`.

## Frames and drawing

`rift/ui.hpp` holds the frame transaction, the drawing calls, semantic
controls and input routing. A `Ui` records a candidate display list into a
back bank and publishes it only when every call in the frame succeeded.

### Limits

| Constant | Value | Bounds |
| --- | ---: | --- |
| `quad_limit` | 12,288 | Quads in one frame |
| `batch_limit` | 1,024 | Batches in one frame |
| `control_limit` | 512 | Visible controls in one frame |
| `clip_limit` | 24 | Nested clips |
| `page_limit` | 64 | Texture pages besides page zero |
| `name_limit` | 47 | Bytes in a control ID |
| `label_limit` | 127 | Bytes in a control label |
| `text_limit` | 2,048 | Bytes in one label or paragraph string |

### Ui frames

`Ui` has fixed storage for two banks of quads, batches, materials and
controls. Construct it once in persistent host memory, not on a small stack.
It cannot be copied and it is not thread safe.

| Call | Effect | Fails closed |
| --- | --- | --- |
| `Ui::begin(bounds, pages = 0, white = {})` | Starts a frame. `bounds` is the logical screen and the outermost clip. `pages` declares texture pages 1 to `pages`. `white` must sample opaque white. Solid shapes use it. Clears the previous error and returns `Ui::error`. Cancels the gesture when `bounds` differs from the published bounds. | `Error::phase` while a frame is recording. `Error::viewport` for invalid or empty `bounds`. `Error::texture` for more than 64 pages or an invalid `white`. |
| `Ui::finish()` | Ends the frame. On success it swaps banks, increments the revision, reconciles hover, capture and focus, and returns `Error::ok`. Call it after every `begin`, including one that failed. | `Error::phase` outside a frame. `Error::unbalanced_clips` when clips remain pushed. Any error cancels the gesture and keeps the previous view. |
| `Ui::reject(error)` | Records `error` unless an error is already set, cancels the gesture and turns the rest of the frame into no-ops. `Error::ok` does nothing. It also works outside a frame. | None |
| `Ui::error()` | The current error. A failed frame keeps it until the next `begin`. | None |
| `Ui::view()` | The published `View`. It stays valid until the next successful `finish`. | None |
| `Ui::recording()` | True between `begin` and `finish`. | None |

A drawing, clip, material or control call outside a frame sets
`Error::phase` when no error is set yet. After a successful `finish`, Rift
reconciles input state with the new controls:

1. It cancels the capture if the captured control is gone or no longer the
   topmost hit at the press point.
2. It recomputes hover from the last pointer position.
3. It keeps focus while that control stays actionable. Otherwise it focuses
   the first actionable control in declaration order.

```cpp
#include <rift/ui.hpp>

rift::Error frame(rift::Ui& ui, rift::Rect screen) {
    if (ui.begin(screen) == rift::Error::ok) {
        ui.fill(screen, rift::rgb(0x0c202b));
        const rift::Rect play{24, 24, 160, 48};
        const auto state = ui.control("play", "Play", play);
        ui.fill(play, state.pressed ? rift::rgb(0x0e353a) : rift::rgb(0x152932));
        ui.stroke(play, state.focused ? 3.f : 1.f, rift::rgb(0xffda8c));
    }
    return ui.finish();
}
```

### Clip and MaterialScope

| Call | Effect | Fails closed |
| --- | --- | --- |
| `Ui::clip()` | The active clip while recording. The published bounds otherwise. | None |
| `Ui::push_clip(area)` | Intersects the active clip with `area`. Later geometry and controls are cut to it. | `Error::geometry` for an invalid `area`. `Error::clip_overflow` at 24 levels. |
| `Ui::pop_clip()` | Restores the previous clip. | `Error::clip_underflow` when nothing is pushed. |
| `Clip(ui, area)` | Pushes in its constructor and pops in its destructor. It cannot be copied. | As `push_clip` and `pop_clip`. |
| `Ui::materials(programs, table)` | Installs this frame's material table. `programs` is the host's program count. Slot `n` selects `table[n - 1]`. | `Error::material` for a second call in one frame, an empty table, more than 32 entries, more than 16 programs, or an entry that fails `Material::valid(programs)`. |
| `Ui::use_material(slot)` | Selects a slot for later textured geometry. Zero restores ordinary drawing. | `Error::material` when `slot` exceeds the installed count. |
| `Ui::active_material()` | The selected slot. Each frame starts at zero. | None |
| `MaterialScope(ui, slot)` | Selects `slot` and restores the previous slot in its destructor, in a rejected frame too. It cannot be copied. | As `use_material`. |

A quad emitted on page zero while a material is selected rejects the frame
with `Error::material`. Solid shapes use the page of the white image, so a
shaded solid needs a textured white image. See [Fragment shaders](shaders.md).

### Drawing calls

Every call takes logical units. A shape outside the clip, or with zero alpha
in every tint, emits nothing and counts toward `View::culled`. Each shape
is one quad unless its row says otherwise. A quad joins the previous batch
when page, clip and material match. Otherwise it opens a new one. More than
12,288 quads or 1,024 batches rejects the frame with `Error::quad_overflow`
or `Error::batch_overflow`.

| Call | Draws | Fails closed |
| --- | --- | --- |
| `Ui::fill(area, color)` | A solid rectangle. | `Error::geometry` for an invalid `area`. |
| `Ui::gradient(area, top, bottom)` | A rectangle shading from `top` at its upper edge to `bottom` at its lower edge. | `Error::geometry` for an invalid `area`. |
| `Ui::stroke(area, width, color)` | Four edges of `width` inside `area`. When twice `width` reaches the shorter side it fills `area`. A zero width or empty `area` draws nothing. | `Error::geometry` for an invalid `area` or a `width` outside 0 to `coordinate_limit`. |
| `Ui::line(a, b, width, color)` | A segment of `width` with butt ends. A zero width or zero length draws nothing. | `Error::geometry` for an invalid endpoint, a bad `width` or swept extents beyond `coordinate_limit`. |
| `Ui::image(area, source, tint = {})` | A textured rectangle. | `Error::texture` for an invalid `source`. `Error::geometry` for an invalid `area`. |
| `Ui::image(area, source, top, bottom)` | A textured rectangle with one tint on the top texture edge and one on the bottom edge, even when mirrored. | As above. |
| `Ui::image_quad(corners, source, top, bottom)` | A textured quad. Corners follow texture order: top left, top right, bottom right, bottom left. `top` tints the first two. | `Error::texture` for an invalid `source`. `Error::geometry` for an invalid corner. |
| `Ui::sprite(area, source, pose, tint = {})` | A textured rectangle mirrored and rotated by `pose`. An identity pose or empty `area` draws a plain image. A rotated sprite is culled by its transformed bounds. | `Error::texture` for an invalid `source`. `Error::geometry` for an invalid `area`, `pose` or transformed corner. |
| `Ui::polygon(points, top, bottom)` | An untextured quad through four points. `top` tints the first two. | `Error::geometry` for an invalid point. |
| `Ui::nine_slice(area, source, inset_dst, inset_uv, tint = {})` | Up to nine rectangles. `inset_dst` is in logical units and `inset_uv` in whole-texture UV. Corners keep their size and edges stretch. Empty slices are skipped. | `Error::texture` for an invalid `source` or slice. `Error::geometry` for an invalid `area` or insets that are negative or larger than `area` or the source region. |
| `Ui::validate_image(source)` | Draws nothing. Lets a compound painter check its source before it culls or subdivides it. Returns false when the frame cannot continue. | `Error::phase` outside a frame. `Error::texture` for an invalid `source`. |

### Color, Image and Pose

`Color` is RGBA with 8 bits per channel. It defaults to opaque white.
`rgb(0xRRGGBB, alpha = 255)` builds one from a hex value.

`Image` names an atlas region. Its `page` zero draws untextured geometry and
requires `uv` to be exactly `{0, 0, 1, 1}`. Pages 1 to the count declared in
`Ui::begin` take a normalized `uv` rectangle with a positive size inside
0 to 1. Page `n` is the host's texture page `n`.

`Pose` mirrors and rotates a sprite. `radians` turns clockwise on screen
around `pivot`. The `pivot` is normalized to the destination, so `{0, 0}` is
its upper left and `{0.5, 1}` its bottom center. It defaults to the center.
`flip_x` and `flip_y` mirror
in local space before the rotation.

- `Pose::valid()` requires finite `radians` and a pivot inside 0 to 1.
- `Pose::identity()` is true for zero rotation without mirroring.

### View, Quad and Batch

`View` is the published display list. A renderer reads it in order and
must finish before the next successful `Ui::finish`.

| Field | Meaning |
| --- | --- |
| `bounds` | The logical screen passed to `begin`. |
| `quads` | Quads in paint order. Later quads draw on top. |
| `batches` | Runs of quads that share a page, clip and material. |
| `controls` | Visible controls in declaration order. |
| `revision` | Incremented by each successful `finish`. |
| `culled` | Shapes and slices skipped as clipped out or transparent. |
| `white` | The white image passed to `begin`. |
| `materials` | The material table. Empty when none was installed. |

- `View::find(name)` returns the control with that ID or `nullptr`. It is a
  linear search.
- `View::hit(point)` returns the topmost control that contains `point`. A
  disabled control on top still blocks the hit, and the result is `nullptr`.
- `View::actionable(control)` is true when the control is enabled, its
  center lies inside its clipped bounds and no later control covers that
  center. Keyboard, gamepad, `Ui::focus` and agent taps all require it.

`Quad` holds four positions in `xy`, in texture corner order: top left, top
right, bottom right, bottom left. Mirroring reverses the winding, so disable
backface culling. `uv` is the normalized source rectangle. `top` tints the
first two corners and `bottom` the last two.

`Batch` holds the logical scissor `clip`, the `first` quad and `count`, the
texture `page` and a one-based `material` slot. Material zero selects the
ordinary texture and tint path.

### Controls

`Ui::control(name, label, area, role = Role::button, enabled = true, selected = false)`
registers a semantic control and returns its `State` from the last published
frame. Register a control before painting it. Later controls win overlaps.

- `name` is a stable ID of 1 to 47 bytes from `A-Z`, `a-z`, `0-9`, `.`, `_`
  and `-`. Anything else rejects the frame with `Error::invalid_name`.
- `label` is accessible text of 1 to 127 bytes of printable single-line
  UTF-8. Anything else rejects with `Error::invalid_label`.
- An invalid `area` rejects with `Error::geometry`. A value outside `Role`
  rejects with `Error::invalid_role`.
- The control's bounds are `area` cut to the active clip. A fully clipped
  control is not registered, returns an empty `State` and is not checked
  for a duplicate ID.
- A 513th visible control rejects with `Error::control_overflow`. A repeated
  visible ID rejects with `Error::duplicate_name`.
- A disabled control returns an empty `State` and still blocks hits beneath it.

`State` reports `hot` while the pointer hovers the control, `focused` while
it has focus in navigation mode, and `pressed` while it is hot and holds the
pointer capture.

`Control` records `name`, a NUL-terminated `label`, the clipped `bounds`,
`role`, `enabled` and `selected`.

`Name` stores an ID inline in 48 bytes padded with NUL. `Name::view()`
returns it as a string view. An empty `Name` converts to false. Names
compare by value.

`Role` states a control's purpose to agents and snapshots: `Role::button`,
`Role::tab`, `Role::item`, `Role::target` and `Role::toggle`. The examples use
`Role::target` for a large tap area such as a stage or a whole screen.
`describe(role)` returns the enumerator name, such as `"tab"`, or `"unknown"`.

### Events and focus

`FocusMode::navigation` shows focus through `State::focused`.
`FocusMode::quiet` restores a focus target without showing a ring.

| Kind | Meaning |
| --- | --- |
| `EventKind::move`, `EventKind::down`, `EventKind::up` | Pointer motion, press and release at `position`. |
| `EventKind::cancel` | Cancels the gesture. |
| `EventKind::left`, `EventKind::right`, `EventKind::above`, `EventKind::below` | Spatial focus movement. |
| `EventKind::next`, `EventKind::previous` | Focus movement in declaration order. It wraps. |
| `EventKind::accept` | Activates the focused control. |
| `EventKind::wheel` | Scrolls by `wheel_lines`. Only `Ui::scroll` reads it. |

`Event` holds the `kind`, a logical `position`, a `pointer` ID for one
contact, a `touch_device` that is zero for a hovering pointer such as a mouse,
and `wheel_lines`, where positive values move toward later rows. `Intent`
holds the `target` name of an activated control and converts to false when
nothing activated.

| Call | Effect | Fails closed |
| --- | --- | --- |
| `Ui::dispatch(event)` | Routes one event against the published view. Returns the activated control as an `Intent`, or an empty one. | During recording it rejects the frame with `Error::phase`. With an error set, or for `EventKind::cancel`, it cancels the gesture and returns nothing. |
| `Ui::scroll(grid, event)` | Offers a wheel or drag event to an active `Grid` before `dispatch`. True means the grid consumed the event. Repaint and do not dispatch it. | Returns false while recording, after an error, for an unusable grid or invalid position, or when the content fits. |
| `Ui::focus(name, mode = FocusMode::navigation)` | Moves focus to a published, actionable control and cancels any gesture. | Returns false while recording, after an error, or for a missing or unactionable control. |
| `Ui::cancel()` | Drops capture, hover, any drag and the active contact. | None |
| `Ui::focused()` | The focused control's `Name`. | None |
| `Ui::captured()` | The control that holds the pointer capture. | None |
| `Ui::pointer_active()` | True while a contact is down. | None |
| `Ui::hovered()` | The control under the pointer. | None |
| `Ui::navigation()` | True in navigation mode. | None |

`Ui::dispatch` handles navigation kinds as follows:

- They cancel any pointer gesture and enter navigation mode.
- `EventKind::accept` returns the focused control if it is actionable.
- Arrows move to the actionable control whose center lies ahead of the
  current one with the lowest score of forward distance squared plus four
  times the side distance squared. Ties keep the earlier control.
- `EventKind::next` and `EventKind::previous` visit actionable controls in
  declaration order and wrap.
- Without a focused control, arrows and `next` or `previous` do nothing.

Pointer events follow one contact at a time:

- An event from another contact while one is down is ignored. So are a
  touch move without a contact, a second press and a release without a press.
- An invalid position cancels the gesture.
- `EventKind::down` captures the hit control. It focuses that control if it
  is actionable and clears focus if it is not. A press on empty space keeps focus.
- `EventKind::up` releases the capture. It activates only when the pointer is
  still over the captured control. A touch release also clears hover.
- Pointer input leaves navigation mode.

`Ui::scroll` handles two kinds of input:

- A wheel event needs no active contact and a position inside the viewport.
  It moves `wheel_lines` times `cell_height + gap` and returns true only if
  the offset changed.
- A drag needs the same contact, a `move` or `up` and a press inside the
  viewport. After 6 logical units of vertical travel the grid owns the
  contact and clears capture and hover, so the press cannot activate. The
  grid keeps the contact at its scroll limits. `up` ends the drag. Any later
  `dispatch` from that contact cancels it.

## Geometry and layout

`rift/geometry.hpp` holds points, rectangles, viewports, track layout,
virtual grids and isometric projection. It does not depend on `Ui`.

### Point, Rect and Insets

`coordinate_limit` is 1,048,576 logical units. This guard band keeps
geometry away from infinities and device integer overflow. `Point` holds `x`
and `y`. `Insets` holds `left`, `top`, `right` and `bottom` distances. `Rect`
holds `x`, `y`, `w` and `h`. It is half open: it contains its left and top
edges but not its right and bottom edges.

| Call | Result |
| --- | --- |
| `Rect::right()`, `Rect::bottom()` | `x + w` and `y + h`. |
| `Rect::center()` | The midpoint. |
| `Rect::empty()` | True when `w` or `h` is zero or negative. |
| `Rect::contains(point)` | Half-open containment. |
| `Rect::inset(insets)`, `Rect::inset(each)` | Moves the edges inward. Width and height stop at zero. |
| `Rect::shifted(dx, dy)` | The same size at a new position. |
| `valid(point)` | True when both coordinates are within `coordinate_limit`. NaN fails. |
| `valid(rect)` | True when `x` and `y` are within `coordinate_limit` and `w` and `h` are 0 to `coordinate_limit`. NaN fails. |
| `intersect(a, b)` | The overlap. Disjoint rectangles give a zero size. |
| `centered(center, width, height)` | A rectangle of that size around `center`. |

### Viewport

`Viewport` holds `screen` and `safe` rectangles in logical units and `scale`
in pixels per logical unit.

- `Viewport::fit(width_px, height_px, safe_px, desired_scale)` divides the
  pixel size and the inset safe area by `desired_scale`. Each side needs 1 to
  65,536 pixels, the scale needs 1/16 to 64, insets need 0 to `coordinate_limit` and the safe
  area must not be empty. Otherwise it returns a viewport with zero scale.
- `Viewport::logical(pixels)` divides by `scale`. It returns `{0, 0}` when
  the scale is not positive.
- `Viewport::pixels(logical)` multiplies by `scale`.

### Track and split

`split(area, axis, gap, tracks, output)` lays out tracks along
`Axis::horizontal` or `Axis::vertical`, separated by `gap`. Each `Track` has
a fixed `basis` and a `share` of the remaining space. `Track::fixed(basis)`
sets only the basis. `Track::grow(share = 1)` sets only the share. With no
shares, leftover space stays unused. `track_limit` is 64.

It is all or nothing. It returns false and leaves `output` unchanged for an
invalid axis, area or gap, zero or more than 64 tracks, an `output` of
another size, a basis or share outside 0 to `coordinate_limit`, bases and
gaps longer than the area, or an invalid result.

<!-- snippet: frame -->
```cpp
const rift::Track tracks[]{rift::Track::fixed(56), rift::Track::grow(), rift::Track::fixed(64)};
rift::Rect rows[3];
if (!rift::split(v.safe, rift::Axis::vertical, 8, tracks, rows)) {
    ui.reject(rift::Error::layout);
}
```

### Grid

`Grid` is a virtual list or table of `count` cells, `columns` wide, scrolled
vertically inside `viewport` by `offset`. Cells are `cell_height` tall and
share the viewport width after gaps. `gap` separates rows and columns.
`offset` is a double so the last row keeps subpixel precision.

- `Grid::usable()` needs a valid, nonempty viewport, 1 to 4,096 columns, at
  most 1,000,000 cells, a `cell_height` of 1 to 65,536, a `gap` of 0 to
  `coordinate_limit`, a finite offset and a viewport wider than its gaps.
- `Grid::max_offset()` is the content height minus the viewport height, at
  least zero. It is zero for an unusable or empty grid.
- `Grid::visible()` returns the `Range` of cells in rows that overlap the
  viewport. `first` is inclusive and `end` is exclusive.
- `Grid::cell(index)` returns the cell's rectangle at the clamped offset, or
  an empty `Rect` for an out-of-range index or unusable grid.
- `Grid::reveal(index)` moves the offset as little as possible to show the
  cell, or aligns its top when it is taller than the viewport. It returns
  false and leaves the offset unchanged for an invalid index or unusable grid.

### Isometric

`Isometric` maps tile coordinates to the screen. `origin` is the screen
position of tile `{0, 0}`. `width` and `height` are the full diagonals of
one diamond.

- `Isometric::usable()` needs a valid origin and both sizes in 0.001 to
  `coordinate_limit`.
- `Isometric::project(tile, elevation = 0)` returns the screen point.
  Elevation moves it up.
- `Isometric::ground(screen)` inverts `project` at zero elevation.

Both return `{0, 0}` when the projection is not usable.

## Fonts and text

`rift/text.hpp` draws UTF-8 text from a bitmap glyph atlas. Text sizes are
logical units. Glyph metrics are atlas pixels.

### Glyph and Font

`Glyph` describes one `scalar`. `x`, `y`, `width` and `height` locate it in
the atlas. `left` is the horizontal bearing, `top` the bearing up from the
baseline, and `advance` the pen movement.

`Font(glyphs, page, width, height, em, cap_height)` borrows a glyph table that
must outlive it. It checks the following:

- `page` is 1 to 64 and the atlas is 1 to 16,384 pixels on each side.
- `em` is 1 to 1,024 and `cap_height` is 1 to twice `em`.
- The table has 1 to 65,536 glyphs with strictly ascending scalars, no
  surrogates and nothing above U+10FFFF. Each fits inside the atlas with a
  nonnegative advance.
- The table has a glyph for `?`.

A failed check leaves an empty font that converts to false. Text calls
then report `Error::font`.

| Call | Result |
| --- | --- |
| `Font::glyph(scalar)` | The glyph, or the `?` glyph when absent. An empty font returns a zero glyph. |
| `Font::image(glyph)` | The glyph's atlas region as an `Image` with normalized UV. |
| `Font::scale(size)` | `size / em`, the factor from atlas pixels to logical units. |
| `Font::cap_height()` | The cap height in atlas pixels. |

### Labels

`Type` sets `size` in logical units, above 0 up to 1,024, the `color`, the
`align` and `tracking`, extra space between scalars from 0 to 1,024 logical
units. `Align::start`, `Align::center` and `Align::end` place a line in its
box horizontally. Alignment defaults to `Align::start`.

`measure(font, text, type)` returns `Metrics` with an `error`, the `width`
and the number of `scalars`. It reports `Error::font` for an empty font. It
reports `Error::text` for an invalid `Type`, more than 2,048 bytes, invalid
UTF-8 or a control character, which includes C0, DEL and C1. On error the
width and count are zero.

`label(ui, font, text, box, type)` draws one line. It fits whole scalars and
an ellipsis within `box.w`. The ellipsis is U+2026, or `?` when the font
lacks it. If even the ellipsis does not fit, it draws nothing. The cap
height is centered vertically in `box`. Ink can overhang `box`. Wrap the
label in a `Clip` for strict bounds.

`label` does nothing when the frame already failed. It rejects an invalid
`box` with `Error::geometry`, an empty font with `Error::font` and bad text
as `measure` does. Empty text draws nothing. An empty `box` draws nothing
but still validates the text.

### Paragraphs

`measure_paragraph(font, text, box, type, line_height)` lays out wrapped
text without drawing. `paragraph(ui, font, text, box, type, line_height)`
draws the same lines inside a clip of `box` and rejects the frame with any
error it returns.

Both wrap at ASCII spaces and at LF or CRLF. A word wider than `box` splits
between scalars. Only full lines of `line_height` fit within `box.h`. When
text remains, the last line ends with an ellipsis. All text is validated
before anything is drawn, including a hidden suffix.

- An invalid `box` reports `Error::geometry`.
- A `line_height` outside 1 to 4,096 reports `Error::layout`.
- A bad font, `Type` or text reports `Error::font` or `Error::text`, as in
  `measure`. A lone CR is invalid.
- Empty text returns zeros. A zero-width box, or one shorter than a line,
  returns no lines with `truncated` set.

`ParagraphMetrics` holds the `error`, the `width` of the widest line, the
`height` of all lines, the number of `lines` and `truncated`, which is set
when text was hidden or one scalar was wider than `box`. It compares with `==`.

<!-- snippet: frame -->
```cpp
const rift::Type title{24, rift::rgb(0xdef2ef), rift::Align::center};
rift::label(ui, atlas::body, "Inventory", {16, 16, 280, 32}, title);
const auto note = rift::paragraph(ui, atlas::body, "Rain softens the trail.\nRest here.",
                                  {16, 56, 280, 88}, {16, rift::rgb(0xb8c8c8)}, 22);
if (note.truncated) {
    ui.reject(rift::Error::layout);
}
```

## Stock widgets

`rift/widgets.hpp` holds two ready-made painters in namespace
`rift::widgets`. They use only public `Ui` and text calls, so your own art
can replace them.

### ButtonStyle and button

`button(ui, font, r, id, title, style = {}, enabled = true, selected = false, role = Role::button)`
registers a control with ID `id` and label `title`, paints it and returns its
`State`. It paints nothing and returns an empty `State` when the frame has
failed or `r` is fully clipped.

- The fill is `ButtonStyle::pressed` while pressed, `hover` while hot,
  `selected` when selected and `surface` otherwise.
- The border uses `focus` when the button is focused, hot or selected, and
  `border` otherwise. It is 3 units wide when focused and 1 otherwise.
- The title is centered at `size`, inset 5 units at the sides and 1 unit
  at the top and bottom. It moves 1 unit lower while pressed. It uses
  `text`, or `disabled` when the button is disabled.

| Field | Default |
| --- | --- |
| `surface` | `rgb(0x152932)` |
| `border` | `rgb(0x467276)` |
| `text` | `rgb(0xdef2ef)` |
| `selected` | `rgb(0x1b5356)` |
| `hover` | `rgb(0x265259)` |
| `pressed` | `rgb(0x0e353a)` |
| `focus` | `rgb(0xffda8c)` |
| `disabled` | `rgb(0x778a8a)` |
| `size` | 18 |

### MeterStyle and meter

`meter(ui, r, current, maximum, style)` draws a horizontal gauge. It fills
`r` with `MeterStyle::bed` and outlines it with a 1-unit `border`. Inside a
2-unit inset it draws a gradient from `high` at the top to `low` at the
bottom, `current / maximum` of the width. A 1-unit `shine` runs along the
top of the fill. `high` and `low` default to white. `bed` defaults to
`rgb(0x090f14, 245)`, `border` to `rgb(0x928065)` and `shine` to
`rgb(0xfffdd6, 130)`.

It rejects with `Error::layout` for an invalid `r`, unless `maximum` is
positive and finite and `current` is 0 to `maximum`.

<!-- snippet: frame -->
```cpp
#include <rift/widgets.hpp>

const auto play = rift::widgets::button(ui, atlas::body, {24, 24, 160, 48}, "play", "Play");
rift::widgets::meter(ui, {24, 88, 160, 12}, 42, 60, {rift::rgb(0x7ee08a), rift::rgb(0x2f7d4a)});
```

## Gamepad sticks

`rift/input.hpp` turns an analog stick into discrete focus moves. `Stick`
reads no clock. The host passes monotonic milliseconds.

- `Stick::sample(x, y, now_ms, out)` takes signed 16-bit axes with positive Y
  down. It returns true and writes an `EventKind::left`, `right`, `above` or
  `below` event to `out` when a move should fire. Pass it to `Ui::dispatch`.
- `Stick::reset()` clears the state and disarms the stick. Call it after a
  pad attaches, focus changes or a reload.
- `Stick::held()` is true while a direction is engaged.

The thresholds are fixed:

1. A sample with both axes within 11,000 of center arms the stick. Nothing
   fires until it is armed. Time moving backward disarms it.
2. A new direction engages at 18,000 on its axis. A held direction releases
   at 11,000 or less.
3. Near a diagonal the held axis gets a 3,000 bias, so moves do not alternate.
4. Holding repeats after 330 ms, then every 95 ms. One sample fires at most
   one move, so a stalled frame never fires a burst.

```cpp
#include <rift/input.hpp>

void poll(rift::Ui& ui, rift::Stick& stick, int16_t x, int16_t y, uint64_t now_ms) {
    if (rift::Event move{}; stick.sample(x, y, now_ms, move)) {
        (void)ui.dispatch(move); // Arrows move focus and never activate.
    }
}
```

## Shortcuts and activation

`rift/shortcuts.hpp` routes keys and buttons through the same visible
controls as a tap. A shortcut names a control ID and never calls game code
directly. `Shortcut` itself is in [Client and composition](#client-and-composition).

- `Shortcuts` maps `back`, `menu` and ten `digits` to control IDs for the
  active layer. `digits[0]` is slot 1 and `digits[9]` is slot 0, in keyboard
  order. Empty entries do nothing. The map borrows its strings.
  `Shortcuts::target(key)` returns the ID bound to `key`.
- `ContactPolicy::keep` ignores a shortcut while a pointer is down.
  `ContactPolicy::cancel` lets a valid shortcut cancel that contact.
- `activate(app, id, contact = ContactPolicy::keep)` focuses `id` with
  `Ui::focus` in navigation mode, dispatches `EventKind::accept` and calls
  `app.intent` once. It returns false for an empty ID, a contact that `keep`
  protects, or a control that is missing or not actionable.
- `route_shortcut(app, key, bindings, contact = ContactPolicy::keep)` calls
  `activate` with `bindings.target(key)`.

`app` needs a `ui` member and `intent(Name)`.

<!-- snippet: app -->
```cpp
bool App::shortcut(rift::Shortcut key) {
    const rift::Shortcuts bindings{.back = "pack.close", .menu = "pack.open"};
    return rift::route_shortcut(*this, key, bindings);
}
```

## Scrolling collections

`rift/collection.hpp` builds long lists on `Grid`. Use `Ui::scroll` for
wheel and drag input and `Grid::reveal` after keyboard moves.

- `grid_neighbor(grid, at, direction)` returns the index next to `at`.
  Arrows stop at the edges and do not wrap rows. `EventKind::next` and
  `EventKind::previous` follow reading order across rows. It returns
  `std::nullopt` at an edge, for other kinds, for an out-of-range index and
  for an unusable grid.
- `visible_cells(ui, grid, paint)` clips to `grid.viewport` and calls
  `paint` with a `GridCell` for each cell that meets the visible area. It
  handles a parent clip that hides part of the viewport and stops after a
  frame error. An unusable grid rejects with `Error::layout`.
- `GridCell` holds the absolute `index`, the `visible_row` counted from the
  first visible row, and the cell's `box`.
- `scroll_thumb(grid, track, minimum = 0)` returns a thumb inside `track`.
  Its height is the visible fraction of `track`, at least `minimum` and at
  most the track. Its position follows the offset. It returns `track` when
  the content fits and an empty `Rect` for an unusable grid, an invalid or
  empty track, or a negative or infinite `minimum`.

<!-- snippet: items -->
```cpp
rift::visible_cells(ui, items_grid, [&](rift::GridCell cell) {
    const Item& item = items[cell.index];
    const auto state = ui.control(item.id, item.title, cell.box, rift::Role::item);
    draw_item(ui, cell.box, item, state);
});
```

Offer the wheel and drag to the grid before `dispatch`.

<!-- snippet: app -->
```cpp
bool App::intercept(rift::Event event) {
    return pack_open && ui.scroll(items_grid, event);
}
```

## World sprites

`rift/scene.hpp` sorts world sprites by depth and paints them in one pass.
`Scene` stores up to `sprite_limit` sprites, which is 4,096, in fixed storage.
Keep it in persistent memory.

| Field | Meaning |
| --- | --- |
| `destination` | The logical rectangle to draw. |
| `image` | The atlas region. |
| `ground_y` | The depth key, usually the feet. It must be at least -524,288 and below 524,288. |
| `layer` | A signed 8-bit band. Lower layers draw first. Defaults to 0. |
| `tint` | Defaults to white. |
| `material` | A material slot, or 0 to inherit the active one. |

Those are the fields of `Sprite`. A scene draws in ascending layer, then
ascending `ground_y` floored to 1/16 unit, then submission order.

| Call | Effect | Fails closed |
| --- | --- | --- |
| `Scene::add(sprite)` | Appends a sprite. | Does nothing after an earlier error. Stores `Error::sprite_overflow` past 4,096 sprites, `Error::material` for a slot above 32, and `Error::geometry` for an invalid destination or a `ground_y` out of range or NaN. |
| `Scene::add(sprite, pose)` | Appends a mirrored or rotated sprite. | Stores `Error::geometry` for an invalid `pose`. |
| `Scene::paint(ui)` | Sorts and draws every sprite in the active clip. A sprite with a material slot selects it and the active slot returns afterward. It does not clear the scene. | Rejects the frame with a stored error. Otherwise checks images and corners as `Ui::image` and `Ui::sprite` do. An empty scene draws nothing. |
| `Scene::reset()` | Removes every sprite and clears the stored error. | None |
| `Scene::error()` | The first error stored by `add`. | None |
| `Scene::size()` | The sprite count. | None |

Reset, fill and paint the scene in the same paint pass, since `compose` can
paint twice.

<!-- snippet: frame -->
```cpp
scene.reset();
scene.add({{40, 60, 32, 48}, {1, {0, 0, .25f, .5f}}, 108});
scene.add({{52, 50, 32, 48}, {1, {.25f, 0, .25f, .5f}}, 98}, {.radians = .2f, .pivot = {.5f, 1}});
scene.paint(ui);
```

## Shader materials

`rift/shader.hpp` describes fragment programs and the material slots a frame
can select. It does not depend on `Ui`. See [Fragment shaders](shaders.md)
for the shader language and host steps.

- `shader_limit` is 16 programs in a host table. `material_limit` is 32
  slots in one frame. `parameter_count` is 8.
- `Parameters` is eight four-component float vectors.
- `Material` holds a one-based `shader` index into the host's program table
  and its `params`. `Material::valid(programs)` is true when `shader` is 1 to
  `programs` and every parameter is finite.
- `FragmentShader` holds trusted project source as a `body` and optional
  `helpers`. The host compiles it at setup or reload. `Ui` never does.
- `project_shaders<App>()` returns `App::shaders` when the app declares it,
  and an empty span otherwise.

Install a table with `Ui::materials`. Select a slot with `Ui::use_material`,
`MaterialScope` or `Sprite::material`.

## Sprite lighting

`rift/lighting.hpp` tints sprites by position, in namespace `rift::lighting`.
It combines a sky gradient with up to `light_limit` point lights, which is 8,
and emits ordinary display-list geometry. Units are logical.

- `Shade` holds a `top` and a `bottom` tint for a two-tint image.
- `Sky` blends from its `far` shade to its `near` shade as a receiver
  approaches `focus`, within `radius`.
- `Light` has a position `at`, a `radius` and a `color` whose alpha sets
  its intensity.

### Rig

| Call | Effect |
| --- | --- |
| `Rig()` | A valid rig with no sky term. With no lights it returns the base tint unchanged. |
| `Rig(sky)` | A rig with a sky term. It is invalid unless `sky.focus` is valid and `sky.radius` is 0.001 to half of `coordinate_limit`. |
| `Rig::add(light)` | Adds a light. It returns false and invalidates the rig for good when the rig is already invalid, the light's position is invalid, its radius is outside that range or 8 lights exist. |
| `Rig::valid()` | False after a failed construction or `add`. |
| `Rig::sample(at, base = {}, scenery = true)` | The `Shade` at `at`. It starts from white. With `scenery` and a sky it blends far to near by `(1 - d²/r²)²`. Each light blends toward its color by the same falloff times its alpha, at 72% on the bottom. The result is multiplied by `base`. An invalid rig or point returns `base` for both tints. |
| `Rig::pools(ui, falloff)` | Draws each light as its `falloff` image, 2 radii wide and 1.32 radii tall, at 3/5 of its alpha. |
| `Rig::image(ui, box, source, feet, base = {}, scenery = true)` | Draws `source` with the shade sampled at `feet`. Pass `scenery = false` to give an actor local light only. |

`Rig::pools` and `Rig::image` reject an invalid rig with `Error::geometry`.
`Rig::image` also rejects invalid `feet`. Images are checked as in `Ui::image`.

### Shadows

- `contact(ui, falloff, feet, width, depth, ink)` draws a contact shadow:
  `falloff` stretched to `width` by `depth` around `feet`.
- `cast(ui, box, source, offset, ink)` flattens the sprite's own alpha into a
  shadow. Its bottom edge stays in place and its top lands at the bottom
  edge plus `offset`. The shadow starts at `ink` and fades to 2/5 of that
  alpha at the far end. It needs no shadow buffer or new texture.

`contact` rejects invalid `feet` or a `width` or `depth` outside 0 to
`coordinate_limit` with `Error::geometry`. `cast` rejects an invalid `box`
or `offset` the same way.

## Animated water

`rift/water.hpp` adds animated highlights, reflections and wakes over a
painted water bed, in namespace `rift::water`. The caller passes every
input on each call. Only `Wake` and `Pressure` keep state. See
[Lighting and water](shore.md).

`side_limit` is 2,048 cells per side. `wake_limit` is 8 rings.
`surface_limit` is 768 probes in one paint.

`distance(coverage, columns, rows)` prepares a field outside the frame. It
replaces each nonzero cell with its chessboard distance, in cells, to the
nearest dry cell, saturated at 255. Dry cells stay zero. Space outside the
array is not land, so add an apron from neighboring tiles. It returns false
and leaves the data unchanged unless the size is `columns` times `rows` with
each side 1 to 2,048.

### Field and Brushes

`Field` borrows prepared `depth` values for one call. It also has `columns`,
`rows`, the north-west `origin` and the `cell` size in logical units, which
defaults to 1.

- `Field::usable()` needs a matching size, a `cell` of at least 0.001 and
  valid, nonempty bounds.
- `Field::bounds()` is the covered rectangle.
- `Field::clearance(point)` returns the largest known wet square around the
  cell that contains `point`, reaching `depth - 1` cells each way and cut to
  the field. It is empty for a dry cell, a point outside or an unusable field.
- `Field::wet(point)` is true when the clearance is not empty.

`Brushes` holds the `glow`, `ripple`, `caustic` and `crest` images. `stone`
and `spark` are optional. On page zero the stone is omitted and the spark
becomes a thin vertical streak of glow.

`Detail::still` draws nothing. `Detail::low` doubles the spacing and skips
decoration. `Detail::full` draws everything.

### Pressure, Surface and Stats

`Pressure` lowers detail based on measured work time. Feed it work time,
never the interval between frames.

- `Pressure::record(work, allowance)` takes both in the same units. Eight
  consecutive samples over `allowance` set low detail. In low detail, 90
  consecutive samples below 75% of `allowance` clear it. Any other sample
  restarts the count. A zero `allowance` resets.
- `Pressure::low()` reports the state and `Pressure::reset()` clears it.

`Surface` holds `time_ms`, a `seed`, the `spacing` between sites in cells
(1 to 2,048, default 16), the `budget` (at most `surface_limit`, default
768), the `detail` (default full) and `night`. `Stats` reports the sites
`probes` visited, the `quads` drawn and `limited` when the budget forced a
coarser stride or stopped the pass.

### Painting water

| Call | Draws | Fails closed |
| --- | --- | --- |
| `water::paint(ui, field, brushes, surface)` | Highlights on visible water within `budget`, and returns `Stats`. It doubles the stride until the visible sites fit. It draws nothing for `Detail::still`, a zero budget, an offscreen field or a failed frame. | Checks every brush as `Ui::validate_image` does. `Error::geometry` for an unusable field, a `spacing` outside 1 to 2,048, a `budget` above 768 or an unknown detail. |
| `reflect(ui, field, body, image, time_ms, tint = rgb(0xb5eaff, 136), flip_x = false)` | Up to five wavering strips of `image` below the feet, 42% of the body's height, fading with distance and cut to wet clearance. Paint it before the actor. A dry actor draws nothing. | `Error::texture` for page zero. `Error::geometry` for an unusable field or invalid `body`. |
| `waterline(ui, field, brushes, feet, width, time_ms)` | A dark glow and a pulsing ripple at `feet`, at most `width` wide and inside clearance. At most two quads. | `Error::geometry` for an unusable field, invalid `feet` or a `width` outside 0 to `coordinate_limit`. |

### Wake

`Wake` records movement in world units. Update it once per accepted model
step, not in paint, because paint can run twice.

- `Wake::track(time_ms, world, wet)` adds a ring at most every 100 ms when
  the step is at least 0.5 units, keeping the last 8. A dry or invalid
  position clears the wake. Time moving backward, a gap over 1,280 ms or a
  jump over 64 units restarts it.
- `Wake::active(time_ms)` is true while rings exist and the newest is less
  than 1,280 ms old.
- `Wake::draw(ui, field, ripple, time_ms, origin, scale, radius)` draws each
  live ring at `origin + world * scale` as the front half of a ripple. It
  grows toward `radius` and fades over 1,280 ms, sized to stay inside
  clearance. It changes nothing. It rejects an unusable
  field, invalid `origin`, a `scale` that is not above 0 and up to
  `coordinate_limit`, or a `radius` outside 0 to half of `coordinate_limit`
  with `Error::geometry`.
- `Wake::clear()` forgets the history.

## Panel programs

`rift/panel.hpp` loads small binary panel layouts that a host can update
without rebuilding the game, in namespace `rift::panel`. Panels describe
fields and page links only. Text, painting, input and actions stay with the
host. See [Update a card without rebuilding the game](panels.md) for the
RPNL version 1 format.

- `Byte` is `std::uint8_t`. `max_cells` is 24, `max_pages` is 4 and
  `field_target` is 255.
- `Contract` declares what the host supports: 1 to 16 `fields`, at most 16
  `links`, at most 4 Boolean `facts`, and a `required` bitmask of fields that
  must appear on the first page.
- `Item` has an `id` and a `target` page. `Item::link()` is true unless
  `target` is `field_target`, which marks a field.
- `Placement` pairs an `item` with its `box`.
- `Layout` holds up to 24 placements. `Layout::size()` counts them,
  `Layout::height()` is the height used, `Layout::operator[]` indexes them,
  and `Layout::begin()` and `Layout::end()` iterate.

### Program

- `Program::load(bytes, roles)` decodes and checks every page under every
  combination of facts against the `Contract` in `roles`. Only a valid
  program replaces the current one. It returns false otherwise. The bytes
  can be released afterward.
- A `Program` converts to true once a load succeeds.
- `Program::fields(page, facts)` returns the bitmask of field IDs visible on
  `page`, or 0 when the page is unreachable.
- `Program::follow(page, facts, link)` returns the destination of a visible
  link, or `std::nullopt`. Call it after the link's control activates.
- `Program::layout(area, page, facts, measure)` places the visible items in
  rows. `measure(item, width)` returns a height above 0 and at most `area.h`,
  or 0 to decline. It must have no side effects. Cells split each row by share with the program's column
  gap. A row is as tall as its tallest cell, and rows stack with the row gap.

`Program::layout` returns `std::nullopt` for an invalid or empty area, an
unreachable page, a cell without width, a declined or oversized height, a
link narrower or shorter than 44 units, or rows taller than `area`. Paint
only a complete layout.

## Client and composition

`rift/client.hpp` connects an application to a host. It holds texture page
specs, shortcut keys, the two-pass `compose` call and the `Client` adapter.

- `TextureFilter::linear` filters smoothly. `TextureFilter::nearest` keeps
  pixel-art texels distinct.
- `TexturePage` describes one atlas page: a `filename` relative to the
  project's `assets/`, a `width` and `height` in pixels and a `filter`.
  Projects list pages in `project::pages`. Page `n` is entry `n - 1`. The
  SDL host requires 1 to 16,384 pixels per side, matching the PNG.
- `Shortcut` lists host keys in keyboard order: `Shortcut::back`,
  `Shortcut::menu`, then `Shortcut::slot1`, `Shortcut::slot2`,
  `Shortcut::slot3`, `Shortcut::slot4`, `Shortcut::slot5`, `Shortcut::slot6`,
  `Shortcut::slot7`, `Shortcut::slot8`, `Shortcut::slot9` and `Shortcut::slot0`.
- `digit_shortcut(code, out)` maps `'1'` to `'9'` to `slot1` to `slot9` and
  `'0'` to `slot0`. It returns false for any other code.
- `shortcut_digits` is 10, the number of digit slots.
- `key_letter(code)` returns the uppercase letter for an ASCII letter and
  `'\0'` for anything else.

### compose

`compose(ui, v, pages, white, paint, requested_focus = {}, mode = FocusMode::navigation)`
builds one published frame:

1. It calls `Ui::begin(v.screen, pages, white)`.
2. It checks the safe area. It must be valid and nonempty, inside `screen`
   with 0.001 units of tolerance at the right and bottom, with `scale` from
   1/16 to 64. Otherwise it rejects with `Error::viewport`.
3. It calls `paint()` and then `Ui::finish`.
4. After a successful frame it applies `requested_focus` with `Ui::focus`.
   It paints a second frame when that focus succeeded, hover changed, or
   focus changed in navigation mode.

It returns the first frame's error, or the second frame's result. `paint`
must only draw and register controls. Put state changes in `intent`, input
handlers and `advance`.

### Client

`Client<App>` adapts an app to a native host, a script or a test. `App`
needs `Ui ui`, `render(Viewport)` and `intent(Name)`. Other hooks are
optional and detected at compile time. `Client::app` is the app itself.

| Call | Effect |
| --- | --- |
| `Client::input(event)` | Calls `app.intercept(event)` first when it exists and the UI is idle and error-free. True there consumes the event. Otherwise dispatches and calls `app.intent` on activation. Returns true when either happened. |
| `Client::shortcut(key)` | Calls `app.shortcut(key)`. False while recording, after an error or without the hook. |
| `Client::accelerator(letter)` | Takes an uppercase letter from `key_letter` and calls `app.accelerator(letter)`. Without that hook, `B` triggers `Shortcut::menu`. False for other characters, while recording or after an error. |
| `Client::advance(ms)` | Calls `app.advance(ms)` when it exists. |
| `Client::animating()` | `app.animating()` when it exists, false otherwise. |
| `Client::expect(key, value)` | `app.expect(key, value)` when it exists, false otherwise. Scripted checks use it. |

```cpp
#include <rift/client.hpp>

struct App {
    rift::Ui ui;
    int presses = 0;
    void intent(rift::Name target) {
        if (target.view() == "count") {
            ++presses;
        }
    }
    rift::Error render(rift::Viewport v) {
        return rift::compose(ui, v, 0, {}, [&] {
            const rift::Rect box{v.safe.x + 16, v.safe.y + 16, 160, 48};
            const auto state = ui.control("count", "Count presses", box);
            ui.fill(box, state.pressed ? rift::rgb(0x0e353a) : rift::rgb(0x152932));
        });
    }
};

static rift::Client<App> client; // Fixed storage. Keep it off small stacks.

bool tap_count(rift::Point at) {
    const auto v = rift::Viewport::fit(780, 1688, {0, 94, 0, 68}, 2);
    if (client.app.render(v) != rift::Error::ok) {
        return false;
    }
    (void)client.input({rift::EventKind::down, at, 1});
    return client.input({rift::EventKind::up, at, 1});
}
```

## Reload state

`rift/reload.hpp` moves app state across a hot reload as versioned 32-bit
words, in namespace `rift::reload`. See the [state contract](hot-reload.md#state-contract)
for an example.

- `reload::State` holds a `schema` version, a word `count` and up to 4,096
  `words`. It compares with `==`.
- `Writer(state)` resets `count`. `Writer::write(value)` appends a word.
  Writing past 4,096 words fails the writer. `Writer::ok()` reports success.
- `Reader(state)` reads in order. `Reader::read(maximum = UINT32_MAX)` returns
  the next word. A read past the end or above `maximum` returns 0 and fails
  the reader for good. `Reader::done()` is true when no read failed and
  every word was read.
- `save(app, state)` sets `state.schema` to `App::state_schema`, which must
  be positive, calls `app.save(writer)` and returns `Writer::ok()`.
- `restore(candidate, state)` rejects a count over 4,096, schema zero and a
  schema newer than `App::state_schema`. An equal schema calls
  `candidate.restore(reader)`. An older one calls
  `candidate.migrate(schema, reader)` when it exists. Either must return
  true and read every word. Otherwise `restore` returns false.

Restore into a fresh candidate and publish it only after it renders.

## Agent inspection

`rift/agent.hpp` reports the published UI as JSON and taps controls by ID,
in namespace `rift::agent`. It does no work while drawing.

- `snapshot_bytes` is 1,024 plus 560 per control slot, 287,744 bytes, enough
  for a full frame.
- `inspect(ui, scale, buffer)` writes one NUL-terminated JSON object to
  `buffer` and returns it. It returns an empty view for an empty buffer, a
  `scale` outside 0 to 64, a recording frame or a buffer that is too small.
  The buffer then holds an empty string.
- `Snapshot` owns a `snapshot_bytes` buffer. `Snapshot::read(app, scale)`
  returns the JSON or `nullptr`.

The snapshot has `schema` (1), `revision`, `error` (from `describe`),
`scale`, `bounds_px`, `focus`, `capture`, `hover`, `navigation`, `quads`,
`batches`, `materials` (only when nonzero), `culled` and `controls`. Each
control has `id`, `role`, `label`, `enabled`, `actionable`, `selected` and
`rect_px`. Rectangles are `[x, y, width, height]` in pixels with two
decimals. `actionable` is false for every control while an error is set or a
contact is down. This is the snapshot of the client example above after
its first render, with line breaks added:

```json
{"schema":1,"revision":1,"error":"ok","scale":2.000000,
 "bounds_px":[0.00,0.00,780.00,1688.00],"focus":"count","capture":"",
 "hover":"","navigation":false,"quads":1,"batches":1,"culled":0,
 "controls":[{"id":"count","role":"button","label":"Count presses",
  "enabled":true,"actionable":true,"selected":false,
  "rect_px":[32.00,126.00,320.00,96.00]}]}
```

`tap(ui, name)` presses and releases at the center of the control's
clipped bounds through `Ui::dispatch`, as a pointer would. It returns a
`Tap` with a `status` and the resulting `action`. Pass that action to
`app.intent`, then render again.

| Status | Meaning |
| --- | --- |
| `Status::busy` | A frame is recording or a contact is down. |
| `Status::rejected` | An error is set, or the release did not activate. |
| `Status::missing` | No published control has that ID. |
| `Status::disabled` | The control is disabled. |
| `Status::occluded` | Its center is clipped or covered. |
| `Status::activated` | The release activated the control. |

```cpp
#include <rift/agent.hpp>

#include <array>
#include <cstdio>

static std::array<char, rift::agent::snapshot_bytes> buffer;

rift::Intent press(rift::Ui& ui, std::string_view id) {
    const auto result = rift::agent::tap(ui, id);
    if (result.status != rift::agent::Status::activated) {
        const auto json = rift::agent::inspect(ui, 2, buffer);
        std::fprintf(stderr, "%s\n", json.empty() ? "{}" : json.data());
    }
    return result.action;
}
```

## Error codes

`rift/ui.hpp` declares `Error`. `describe(code)` returns the enumerator
name as a string, such as `"quad_overflow"`, and `"unknown"` for a value
out of range.

Every error leaves the last good view published. Keep presenting it.
`Ui::dispatch` and `Ui::focus` refuse input until the next `Ui::begin`, so no
action reaches a stale or partial frame. Log `describe(code)`, fix the cause
and paint again. The default SDL host stops on a fatal active frame error.

| Code | `describe` | Triggered by | Fix |
| --- | --- | --- | --- |
| `Error::ok` | `"ok"` | Success from `Ui::begin`, `Ui::finish` and `compose`. | Present the new view. |
| `Error::phase` | `"phase"` | `Ui::begin` while recording. `Ui::finish` outside a frame. A drawing, clip, material, control or `Ui::validate_image` call outside a frame, or `Scene::paint` of a nonempty scene. `Ui::dispatch` while recording. | Draw only between `begin` and `finish`, or inside `compose`. Route input between frames. |
| `Error::viewport` | `"viewport"` | Invalid or empty bounds in `Ui::begin`. In `compose`, a safe area that is invalid, empty or outside the screen, or a scale outside 1/16 to 64. | Refit with `Viewport::fit` from the current pixel size. Skip frames while it returns zero scale. |
| `Error::geometry` | `"geometry"` | A NaN or out-of-range rectangle, point, width or inset in any drawing call, `Ui::push_clip`, `Ui::control`, `label` or `paragraph`. `Scene::add` with a bad destination, ground or pose, or a transformed corner out of range at paint. An invalid lighting rig, feet, box or offset. An unusable water field, invalid `Surface` settings, body, feet, width, wake origin, scale or radius. An `fx::draw` grid with an invalid anchor, a pixel size outside 1 to 256 or a scale outside 1/16 to 64. | Keep values finite and within `coordinate_limit`. Check the caller's arithmetic. |
| `Error::texture` | `"texture"` | `Ui::begin` with more than 64 pages or an invalid white image. An `Image` whose page exceeds the declared count or whose UV is out of range in any image call, a `Ui::nine_slice` slice, `Ui::validate_image` or `Scene::paint`. `water::reflect` with page zero. | Pass the real page count to `begin`. Regenerate the atlas regions. |
| `Error::clip_overflow` | `"clip_overflow"` | `Ui::push_clip` at 24 levels. | Flatten the nesting. |
| `Error::clip_underflow` | `"clip_underflow"` | `Ui::pop_clip` with nothing pushed. | Pair pushes and pops, or use `Clip`. |
| `Error::unbalanced_clips` | `"unbalanced_clips"` | `Ui::finish` with clips still pushed. | Pop every clip before `finish`, or use `Clip` scopes. |
| `Error::quad_overflow` | `"quad_overflow"` | A quad past 12,288. The examples also raise it when an effect omitted marks. | Cull offscreen content, virtualize lists and lower effect budgets. |
| `Error::batch_overflow` | `"batch_overflow"` | A batch past 1,024. | Group draws by page, clip and material. |
| `Error::control_overflow` | `"control_overflow"` | A visible control past 512. | Register only visible rows with `visible_cells`. |
| `Error::duplicate_name` | `"duplicate_name"` | Two visible controls with one ID in a frame. | Derive IDs from stable keys, such as `item.42`. |
| `Error::invalid_name` | `"invalid_name"` | A control ID that is empty, longer than 47 bytes or has a character outside `A-Z`, `a-z`, `0-9`, `.`, `_` and `-`. | Fix the ID. |
| `Error::invalid_label` | `"invalid_label"` | A control label that is empty, longer than 127 bytes, invalid UTF-8 or has a control character. | Shorten or clean the label. |
| `Error::text` | `"text"` | A `Type` with a size outside 0 to 1,024 or tracking outside 0 to 1,024. Text over 2,048 bytes, invalid UTF-8 or a control character in `measure`, `label` or `paragraph`. Paragraphs allow LF and CRLF. | Validate and clean text where it enters the game. |
| `Error::font` | `"font"` | An empty `Font` in `measure`, `label` or `paragraph`. | Check that the font converts to true after construction. |
| `Error::sprite_overflow` | `"sprite_overflow"` | `Scene::add` past 4,096 sprites, reported by `Scene::paint`. | Call `Scene::reset` each frame and cull before adding. |
| `Error::layout` | `"layout"` | A paragraph line height outside 1 to 4,096. `visible_cells` with an unusable grid. `widgets::meter` with a bad rectangle or value. The examples also raise it after a failed `split` or a truncated paragraph. | Fix the grid, line height or values. |
| `Error::invalid_role` | `"invalid_role"` | `Ui::control` with a value outside `Role`. | Pass a `Role` enumerator. |
| `Error::material` | `"material"` | `Ui::materials` called twice in one frame, or with an empty table, over 32 entries, over 16 programs or an invalid entry. `Ui::use_material` above the installed count. A quad on page zero while a material is selected. `Scene::add` with a slot above 32, or a sprite slot above the installed count at paint. | Install one table per frame before selecting slots. Keep slots in range. Draw shaded geometry from a textured page. |

## Header index

The core headers depend only on the C++20 standard library.

| Header | Purpose |
| --- | --- |
| `rift/ui.hpp` | [Frames, drawing, controls and input routing](#frames-and-drawing). |
| `rift/geometry.hpp` | [Rectangles, viewports, split layout, grids and isometric projection](#geometry-and-layout). |
| `rift/text.hpp` | [Bitmap fonts, labels and paragraphs](#fonts-and-text). |
| `rift/widgets.hpp` | [Stock button and meter](#stock-widgets). |
| `rift/input.hpp` | [Analog stick to focus moves](#gamepad-sticks). |
| `rift/shortcuts.hpp` | [Shortcut maps routed through visible controls](#shortcuts-and-activation). |
| `rift/collection.hpp` | [Grid navigation, visible cells and scroll thumbs](#scrolling-collections). |
| `rift/scene.hpp` | [Depth-sorted world sprites](#world-sprites). |
| `rift/shader.hpp` | [Fragment programs and material slots](#shader-materials). |
| `rift/lighting.hpp` | [Sprite tints, light pools and shadows](#sprite-lighting). |
| `rift/water.hpp` | [Water highlights, reflections and wakes](#animated-water). |
| `rift/panel.hpp` | [Panel programs a host can update](#panel-programs). |
| `rift/client.hpp` | [Texture pages, shortcut keys, `compose` and `Client`](#client-and-composition). |
| `rift/reload.hpp` | [Versioned state for hot reload](#reload-state). |
| `rift/agent.hpp` | [JSON snapshots and semantic taps](#agent-inspection). |

The effect packs are optional and header-only. Their samplers depend on no
host or UI. Only `rift/fx/draw.hpp` includes Rift's UI.

| Header | Purpose |
| --- | --- |
| `rift/fx.hpp` | The fire, storm, gate and ember sampler `fx::Buffer`. See [Procedural pixel effects](pixel-fx.md). |
| `rift/fx/types.hpp` | Shared effect types: `Kind`, `Phase`, `Timing`, `Palette`, `Cue`, `Mark` and `Budget`. |
| `rift/fx/draw.hpp` | The `fx::draw` adapter. It costs at most one Rift quad per mark. |
| `rift/fx/fire.hpp` | Flame silhouettes for `rift/fx.hpp`. |
| `rift/fx/gate.hpp` | Gate streams and orbits for `rift/fx.hpp`. |
| `rift/fx/storm.hpp` | Lightning strikes for `rift/fx.hpp`. |
| `rift/fx/particles.hpp` | Embers, sparks, seals and bursts for `rift/fx.hpp`. |
| `rift/fx/pulse.hpp` | A small UI accent that uses the same mark protocol. |
| `rift/fx/ink.hpp` | The tile rasterizer and palette inks. |
| `rift/fx/motion.hpp` | Noise and integer wave tables. |
| `rift/fx/combat.hpp` | The seven-effect combat sampler. See [Rift Combat FX](combat-fx.md). |
| `rift/fx/combat/types.hpp` | Combat cue kinds and timing. |
| `rift/fx/combat/paint.hpp` | Private drawing vocabulary for `rift/fx/combat.hpp`. |
| `rift/fx/library.hpp` | All six packs behind `fx::library::sample`. See [Rift FX](fx-library.md). |
| `rift/fx/library/brush.hpp` | The run-based brush the packs draw with. |
| `rift/fx/library/catalog.hpp` | Effect labels, colors, timing and loop flags. |
| `rift/fx/library/combat.hpp` | Adapts the combat sampler to the six-pack cue contract. |
| `rift/fx/library/motifs.hpp` | Shared silhouettes, such as spears and bolts. |
| `rift/fx/library/surface.hpp` | Ground response and light hints for the host. |
| `rift/fx/elemental.hpp` | The elemental pack. |
| `rift/fx/environment.hpp` | The weather and environment pack. |
| `rift/fx/projectiles.hpp` | The projectile pack. |
| `rift/fx/rewards.hpp` | The rewards pack. |
| `rift/fx/status.hpp` | The status effect pack. |

The shader effects are optional and header-only too. They build ordinary
[fragment programs and materials](#shader-materials). See [Shader effects](shader-fx.md).

| Header | Purpose |
| --- | --- |
| `rift/shader_fx.hpp` | `shader_fx::Library`, which lists a project's programs, and its bounded `Table` of frame slots. |
| `rift/shader_fx/sprite.hpp` | Sprite effects: `Flash`, `Duotone`, `Outline`, `Shine`, `Dissolve` and `Aura`. |
| `rift/shader_fx/surface.hpp` | Scene effects: `Lighting`, `Water` and its `Ripple`. |
| `rift/shader_fx/common.hpp` | Shared parameter checks and GLSL helpers for the effects. |
