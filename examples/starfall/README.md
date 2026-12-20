# Starfall

A travelling mage faces a bronze guardian on a moonlit causeway. The six tabs cover all 50 effects in the [Rift FX library](../../docs/fx-library.md). Each spell uses the same public sampler that a game can call directly.

![A fire spell lights the guardian, water and stonework in Starfall](../../docs/evidence/fx-library/starfall.png)

From the Rift checkout, run the following command.

```sh
./rift play --project examples/starfall
```

The tour starts automatically. Choose a pack and an icon to repeat a single effect. Tap the scene to restart it. **Peak** freezes the signature pose and keeps the scene paused when you choose other effects. This makes it easy to compare materials, colors and silhouettes.

| Control | What it does |
|---|---|
| Water, Stone, Grass, Snow | Change the ground beneath the actors. Watch for splashes, chips, bent grass or powder. |
| Native | Cycle through the default colors and five alternate palettes. |
| Full | Cycle effect intensity through 255, 160 and 80. |
| Corners | Hide the controls. Tap the scene in this mode to bring them back. |
| Play or Pause, Step, Peak | Resume or freeze time, advance 16 ms, or hold a chosen pose. |
| 1/4×, Auto, Flip | Toggle quarter speed, advance through the packs, or reverse the action. |
| 1 FX | Switch to six full instances, 64 compact instances or the original scene. |

Use the arrow keys or controller D-pad and Enter or Accept. Number keys 1 through 9 activate a slot in the current pack. Press 0 to pause or resume, and Back to toggle the controls. The display shows the host's measured presentation rate when available and the current mark count when paused or before the first reading.

## Inspect, replay and export

```sh
./rift check --project examples/starfall
./rift inspect --project examples/starfall
./rift replay examples/starfall/traces/crowd.rift --project examples/starfall
printf 'tap fx.glacier\ntap time.peak\n' | ./rift capture out/glacier.png \
  --project examples/starfall --size 1280x720 --trace -
./rift record --project examples/starfall --size 1280x720 --fps 60 \
  examples/starfall/traces/tour.rift out/starfall.mp4
python3 -m tools.starfall.offline
```

Recording needs FFmpeg. The offline command uses Emscripten, verifies the web export and writes **examples/starfall/out/Starfall.html**. Open that file directly in a browser with WebAssembly and WebGL enabled. A viewer that blocks scripts displays a still from the game with instructions.

The scenery, five poses per actor, ground strips, lettering and 50 icons occupy one 768 × 512 nearest-filtered texture. See [art credits](assets/credits.txt). The optional sampler uses none of those assets. To rebuild the atlas, configure the checks in the [library guide](../../docs/fx-library.md) and run the following commands.

```sh
out/fx-checks/fx_bake out/starfall-atlas.png
cmp out/starfall-atlas.png examples/starfall/assets/starfall.png
```
