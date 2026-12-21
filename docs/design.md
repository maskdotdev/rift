# Frame contract

The unit of work is one view at one instant. The application owns game state,
the renderer owns textures, and the UI owns two fixed-capacity display lists.
No display list borrows text, application objects or GPU pointers.

1. Feed bounded input events against the **last published** controls. Use a
   monotonic tick supplied by the host. Pointer capture belongs to one contact.
   Releasing off target, losing the device or losing focus cancels the gesture.
2. Apply the resulting intent in the application. Construct the next frame in
   the inactive bank. Retain no external pointers across frames.
3. Reject ambiguous identifiers, invalid numbers, bad resource references,
   unbalanced clips and capacity overflow. A rejection invalidates captures.
   Application state is outside the transaction. Never undo a server action
   because an unrelated screen failed to paint.
4. Swap banks only at a successful finish. A view into a published bank lasts
   until the next successful finish. The renderer may consume the published
   bank repeatedly without rebuilding it. It must finish reading it before reuse.

All logical bounds are half open. Earlier paint is behind later paint. Batching
joins only adjacent texture, clip and material matches. World sprites have an explicit
ground depth separate from the visible image origin. Rotated sprites cull
against their transformed bounds. Quad order refers to texture corners and
reflected sprites reverse winding. Disable backface culling. UI drawing is in logical
units. Device pixels, safe insets, orientation and viewport conversion belong
to the host. Later controls, including disabled ones, block hits underneath.
Keyboard, gamepad and agent actions require a clear hit at the clipped center.
Direct pointers can use an exposed edge. A press is revoked if another control
covers its starting point, even if the overlay disappears before release.
For a modal, omit background controls or cover them with an input blocker.

The two-tint `image` overload and `image_quad` use the same atlas, clip
and capacity checks as an ordinary image. Supply four positions
in source order (top left, top right, bottom right, bottom left). The two
tints follow the first and second pairs even when drawing upside down.
The [lighting and water helpers](shore.md) produce ordinary display-list
geometry. They register no controls and retain no mask pointers in a frame.
Prepare coverage outside the frame path. Advance wake history once per
accepted model step, since a paint can run twice.

The white image passed to `Ui::begin` must sample opaque white. It belongs
to the published frame along with the quads. GPU hosts batch these samples
with adjacent sprites. SDL software rendering can overflow its texture
coordinate calculation on a large triangle. The presenter draws affected
white samples as untextured color in place, preserving clips and paint order.
This fallback applies only to the declared white image.

An optional [material table](shaders.md) belongs to each display list. The
core copies validated program indices and finite parameters into the candidate
bank. Zero selects ordinary drawing. A shaded batch needs a nonzero texture
page. Shader source, compilation and resource lifetime belong to the host.

## Capacity and cost

Keep the UI and scene in persistent host storage. Placing the UI on a small
thread stack can overflow it. Two banks contain all active and candidate
quads, batches and controls. The scene owns a fixed sprite array and sorting
scratch. The agent serializer uses caller-owned memory only when requested.

| Resource | Limit |
| --- | ---: |
| Quads per published frame | 12,288 |
| Consecutive draw batches | 1,024 |
| Fragment programs per host table | 16 |
| Materials per frame | 32 |
| Four-component float parameters per material | 8 |
| Visible semantic controls | 512 |
| Nested clips | 24 |
| Texture pages in addition to page zero | 64 |
| Sprites in a scene | 4,096 |
| Tracks in one split | 64 |
| [Panel](panels.md) cells / pages / Boolean facts | 24 / 4 / 4 |
| Grid records | 1,000,000 |
| Bytes per control ID / label | 47 / 127 |
| Bytes per label or paragraph input | 2,048 |
| Inbound SDL events per burst | 96 |

IDs use ASCII letters, digits, dots, hyphens and underscores. Visible IDs
are unique within a frame. Duplicate detection uses bounded open addressing
with full equality on collisions. Pointer hit testing scans controls in
reverse order. Spatial navigation ranks forward candidates by distance with
a penalty for cross-axis movement. Overlap checks can cost quadratic work
within the control bound. Use a virtual grid for large collections.

The optional `rift::Stick` takes signed 16-bit axes and monotonic milliseconds.
Require a neutral sample after attach or reset. It favors the held axis near
a diagonal and uses separate engage and release thresholds. Holding repeats
after 330 ms, then every 95 ms. A stalled frame cannot emit multiple moves.
The SDL host polls the active pad without queueing axis noise. A focus change,
button press, pointer input or successful reload resets held navigation.

Long frames, interrupted input, and device resets are separate events.
Queue overflow discards the entire burst and cancels capture. The core
cannot allocate more space or publish part of an oversized list. To change
a bound, review both memory budgets and the relevant overflow tests.

## Failure model

A frame can be too large, a viewport or numeric input invalid, a renderer lost,
a resource unavailable, a control hidden while held or a platform interrupted.
Use explicit errors at the data boundary and assertions for internal invariants.
The shell can show the prior valid display while a new frame is rejected.
Wall time, network, external resources and platform callbacks never control
how many iterations the core runs.

## Scope

This is a client rendering and interaction library. Authentication, commerce,
authoritative game logic, account privileges and download policy stay with the
application and its target-specific host. There is no downloaded code loader.
