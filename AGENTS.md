# Rift

Rift is a portable C++20 game UI library. The example is a downstream application.
Keep the core independent of SDL, files, the OS, time, the game and package managers.
Do not expose private platform SDK material in this tree.

* Read docs/design.md before changing a contract. Write the failure case first.
* Keep each checkout's build directory separate. Standalone native Ninja
  and Makefile builds automatically use ccache when available. Use RIFT_JOBS
  to limit parallelism on busy hosts. For embedded builds, configure the
  compiler launchers in the parent project. See docs/targets.md.
* Use ./rift check for a clean build, invariant tests and scenario replays.
  Use ./rift inspect, ./rift replay, ./rift capture and ./rift bench for evidence.
  After editing a running preview, use ./rift live sync or await rift.sync()
  in the browser before checking the new frame. See docs/agents.md.
* A frame is a transaction. Validate before writing. Never publish partial geometry
  or semantic targets. Fail closed on input loss, focus changes and rejected frames.
* No heap, recursion, exceptions, asynchronous IO or unbounded queues on the core
  frame path. Keep work explicit, limits testable, and time and inputs injected.
* Keep IDs stable and unique. Describe controls by purpose. Pass pointer, keyboard
  and gamepad actions through the same routing path as headless tests.
* Measure release binaries. Report the host, workload, percentiles, memory and
  what is excluded. A CPU benchmark does not establish GPU or device performance.
* Keep generated build files in out/ and tools and source archives in .work/.
  Keep example artwork and its attribution separate from the runtime.
* Inspect git status and diffs first. Preserve other contributors' work. Do not
  commit, publish, sign for distribution or deploy without explicit permission.
