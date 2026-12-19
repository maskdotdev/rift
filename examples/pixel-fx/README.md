# Spellwell

Run `./rift play --project examples/pixel-fx` from the Rift root. The project
ID is `dev.rift.spellwell`. All art, controls and clocks live in this example.
The reusable effects start at [rift/fx.hpp](../../include/rift/fx.hpp).

![Firebloom, Skybreak and Starfall in the spell court](../../docs/evidence/pixel-fx/court.webp)

| Control | Action |
|---|---|
| 1, 2, 3 or a spell icon | Cast Firebloom, Skybreak or Starfall |
| Altar | Restart the current cast |
| 4 or pause | Freeze or resume game time |
| 5 or step | Pause and advance 16 ms, wrapping at 2,400 ms |
| Timeline | Pause at the start of anticipation, impact or decay |
| Palette | Cycle the spell's native colors, jade and rose |
| Seed | Advance the pattern from 000 through 999 |
| Load | Request 64, 2,048 or 16,384 ambient embers |
| Expand | Hide the HUD. Tap anywhere to bring it back |

Switching spells while paused holds the new spell at the beginning. Use
the timeline to compare poses, then change seed or palette without changing time.
The two higher loads show active particles and refused requests. At overload
the court admits 4,096 ambient embers and preserves the active spell and HUD.

See the [API, evidence and reproduction guide](../../docs/pixel-fx.md).
