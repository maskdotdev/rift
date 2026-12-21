# Drive the client from an agent

Start with a semantic snapshot. Use stable IDs to express intent and a
rendered image to verify presentation. The CLI sends build logs to stderr.
`inspect`, `replay` and `capture` emit one JSON document on success.

```sh
./rift inspect --size 390x844
./rift replay examples/ruins/traces/pack.rift
./rift capture out/pack.png --trace examples/ruins/traces/pack.rift
printf 'tap pack.open\nexpect page pack\n' | ./rift inspect --trace -
```

These commands start a fresh deterministic model. No local service, login
or game server is involved. `inspect` and `replay` work without SDL.
`capture` and `record` default to SDL software rendering. Software draws the
geometry without running fragment shaders. Use `--gpu` with either command
for an offscreen GPU readback on a [supported backend](shaders.md).
The snapshot includes a `materials` count when the frame uses shaders.

```sh
printf 'key f\nwait 640\n' | ./rift capture --gpu --project examples/moonwake --trace - out/wake.png
```

## Read a snapshot

The default app snapshot is the UI document. The Amber Gate puts that
document in `ui` beside game fields such as `page`, `hero`, `foe`, `energy`,
`equipped`, `turns`, `effect` and `remaining` (effect time in milliseconds). The UI schema includes the revision, error, scale,
bounds, focus, capture, hover, navigation mode, counts and controls.

Each control has an ID, label, role, enabled and selected flags and a
clipped `rect_px` in `[x, y, width, height]` order. `actionable` means that a
semantic center tap is currently possible. A disabled overlay can occlude
an enabled button. An active contact also blocks a synthetic tap. Inspect
the game state again after an action. A successful input alone says nothing
about the business outcome.

## Trace grammar

One step per line. Blank lines and full-line `#` comments are allowed.
A file contains at most 4,096 lines of up to 256 bytes each. A failed
step reports the line and current focus to stderr and exits nonzero.

| Step | Meaning |
| --- | --- |
| `tap ID` | Send a down and up through the center of an actionable control. |
| `down ID`, `move ID`, `up ID` | Build a gesture using the named control's center. Events follow physical hit testing. |
| `key left`, `right`, `up`, `down`, `next`, `previous` | Navigate by geometry or declaration order. Use `key` before each direction. |
| `key 1` through `key 9`, then `key 0` | Activate one of the game’s numbered shortcuts. An unbound key fails the command. |
| `key a` through `key z` | Send a letter to the app's accelerator hook. ASCII case is normalized. B invokes Menu on clients without the hook. An unbound letter fails the command. |
| `key accept`, `key cancel` | Activate focus or cancel pointer capture. |
| `key menu`, `key back`, `back` | Open the project's menu or send its back shortcut. |
| `wheel ID ROWS` | Scroll at a visible control by a signed number of rows, from −4096 to 4096. Fails when nothing can move. |
| `wait MS` | Advance model time by 0–60,000 ms without sleeping. |
| `size WIDTHxHEIGHT` | Change drawable size. Each side is 240–4,096 px with aspect ratio at most 4:1 in either direction. |
| `expect visible ID`, `absent`, `enabled`, `disabled`, `actionable`, `selected`, `focus` | Assert UI state. Visible means present in the clipped control list. |
| `expect page pack`, `expect equipped gear.ring`, `expect hero 71` | Game-specific assertions. The example also exposes `foe`, `turns`, `energy`, `count`, `effect` and `remaining`. |

## Control a running game

```sh
./rift dev --hidden
# From a second terminal
./rift live sessions
./rift live inspect
./rift live tap act.ember
./rift live key menu
./rift live tap gear.ring
./rift live tap pack.use
./rift live capture out/equipped.png
./rift live quit
```

Live sessions accept the same pointer, wheel and key commands as traces.
For example, with `./rift dev --project examples/starter` running, use

```sh
./rift live wheel waypoint.2 2 --project examples/starter
./rift live down waypoint.11 --project examples/starter
./rift live move waypoint.8 --project examples/starter
./rift live key cancel --project examples/starter
```

Start a gesture with `down` and end it with `up` or `key cancel`. Inspect
again after a scroll because a virtualized control can leave the screen.
A synthetic release cannot finish a player's physical press. A successful
reload cancels any active gesture. The next press starts on the new frame.

Use `--target desktop`, `--target headless`, `--target ios-sim` or `--target android` when several
sessions are active. With `--project DIR` pass the same directory to both
commands. A game reply contains `ok`, `pid`, `target`, `attempt`, `active` and
`state`. A rejected action returns JSON and exit code 1. The native bridge
uses a single outstanding request, atomic file exchange and a per-request
nonce. On timeout inspect the game before retrying a state-changing action.

In a browser read `window.rift.inspect()`. In a web preview also check
`window.rift.status()`. Send normal keyboard, mouse or touch inputs.
[web_smoke.py](../tools/web_smoke.py) shows how to drive a browser by ID.
The exported web snapshot is readable by the page. Avoid exposing sensitive
application fields in custom game snapshots.

## Wait for a save

For a running preview, wait for the current sources to reach the game
before checking a screen. This also works with a manually paused clock.

```sh
./rift live sync --target headless &&
  ./rift live capture out/edited.png --target headless
```

The watcher ties each result to the exact file metadata it sent. A newer
save supersedes a pending result. Native `sync` waits up to 60 seconds and
returns JSON with the target, PID, event and `ok`. Success requires the
host to acknowledge presentation. A failed compile, rejected handoff,
exhausted transfer retries, closed session or timeout returns exit code 1.
If the session isn't running, start it first. A timeout leaves the watcher
running. `sync` neither advances the clock nor blocks other game commands.

In a web preview use `const result = await window.rift.sync()` and check
`result.ok` before calling `window.rift.inspect()`. A successful build can be
accepted by one tab and rejected by another because their game states differ.
The browser reports the outcome for this document.

## Record a timed replay

Use FFmpeg with libx264 to encode a silent H.264 MP4. No display is required.
The output JSON includes the final state, logical duration in milliseconds,
frame count, frame rate, dimensions and file path.

```sh
./rift record examples/ruins/traces/encounter.rift out/encounter.mp4 --fps 60
printf 'key 2\nwait 1000\nexpect foe 138\n' |
  ./rift record - out/ember.mp4 --size 390x844
```

Actions happen at the current instant. Use `wait` to leave a result visible.
The recorder divides waits at global frame times, up to 120 seconds total.
Multiple short waits do not accumulate frame-rounding error. The encoded
duration rounds up to the next whole frame. The project receives smaller
`advance` steps than a single model replay. Use elapsed-time-based effects
or a fixed simulation step to keep both paths consistent.

Choose a fixed even width and height with `--size` and a rate of 1–60 fps.
Changing the viewport within the trace, a failed assertion or a failed
encoder stops publication and preserves the existing output file. The
software-rendered clip is a visual check and gives no device frame-rate data.

## Hold an exact animation frame

Start `./rift dev --headless`. This live host uses SDL's dummy video driver
and software renderer, with no real gamepad or wall-clock animation. It
can run alongside an interactive game. From another terminal run

```sh
./rift live size 390x844 --target headless
./rift live key 2 --target headless
./rift live wait 250 --target headless
./rift live capture out/ember.png --target headless
# Edit and save game code.
./rift live sync --target headless &&
  ./rift live capture out/ember-edited.png --target headless
./rift live quit --target headless
```

Only this target accepts live `size` and `wait`. They use the same bounds as
a trace. `wait` advances the game's clock once without sleeping. Repainting
or compiling does not advance the effect. Preserve the effect's elapsed
time in your state hooks for it to survive reload.

## Regression loop

1. Write the smallest trace showing the bad behavior. Confirm it fails.
2. Change the model or layout. Re-run the trace against the same inputs.
3. Capture a narrow portrait, a short landscape and a desktop view. Check
   text, hit areas, safe insets and controller focus independently.
4. Run `./rift check`. Use `./rift check --live` when changing reload, host
   or saved-state behavior. Run the sanitizer and [target checks](verification.md)
   appropriate for the change. Distinguish model, renderer and device evidence.
