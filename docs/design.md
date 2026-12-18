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
joins only adjacent texture and clip matches. World sprites have an explicit
ground depth separate from the visible image origin. UI drawing is in logical
units. Device pixels, safe insets, orientation and viewport conversion belong
to the host. Later controls, including disabled ones, block hits underneath.
Keyboard, gamepad and agent actions require a clear hit at the clipped center.
Direct pointers can use an exposed edge. A press is revoked if another control
covers its starting point, even if the overlay disappears before release.
For a modal, omit background controls or cover them with an input blocker.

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
