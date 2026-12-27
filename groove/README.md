# Groovebox firmware (superseded)

Our own firmware for the FM-1: two acid bass machines, an 808-style and a 909-style
drum machine, per-machine step sequencers with swing and polymeter, a mixer and effects.
It was an early attempt; ReBorn-1's firmware today is in [open/](../open/).

- `engine/` portable C, no libc. The same files build for the FM-1 and for WebAssembly.
- `sim/` browser simulator. `sim/build.sh` writes `build/sim/index.html` (needs clang with the wasm32 target).
