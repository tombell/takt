<p align="center">
    <img src="docs/takt.png" alt="takt" width="600">
</p>

# takt

A polyrhythmic TUI drum machine and beat sequencer written in [Blood](https://blood-lang.org/), with a pure-Blood 8-voice drum synthesizer, macOS CoreAudio (`AudioToolbox`) live output, TOML project persistence, and lossless FLAC bounce.

## Features

- **8 synthesized voices** — 808/909-inspired Kick (`BD`), Snare (`SD`), Clap (`CP`), Closed Hat (`CH`, chokes `OH`), Open Hat (`OH`), Low Tom (`LT`), Rim/Perc (`RS`), and resonant Sub/Acid Bass (`BS`), mixed in a zero-heap-allocation stereo render loop (`@budget(max_heap_allocs: 0)`).
- **Polyrhythms** — per-track step lengths (`1..=32`) with independent wrap-around playheads per row and 2-page editing (`01–16` / `17–32`).
- **Parameter locks (p-locks)** — per-step pitch (`-24..+24st`), decay (`-50..+50%`), trigger probability (`0..100%`), ratchets (`1x..4x`), and velocity accents (ghost / normal / accent).
- **Euclidean rhythm generator** — cycle pulse counts (`e`) and rotate hits (`E`) on any track.
- **4 starter pattern banks (`A`–`D`)** — House, Breakbeat, Polyrhythm (`16/12/9/7`), and blank Init.
- **TOML save/load & lossless FLAC export** — save editable project files (`w`) and bounce 16-bit 44.1 kHz stereo `.flac` loops interactively (`b`) or headlessly (`takt render`).

## Build & Run

Requires Blood `0.0.20` and Clang 16+ on macOS (arm64).

```fish
blood test
blood check
blood lint *.blood
blood build -o ./takt
./takt
```

Open or create a specific project file:

```fish
./takt groove.toml
```

Headless FLAC bounce:

```fish
./takt render --bank A --bars 4 -o house.flac
./takt render groove.toml --bank C --bars 4 -o poly.flac
```

## Controls

| Key | Action |
|---|---|
| `h`/`j`/`k`/`l` or Arrows | Move cursor (or click any pad/control) |
| `Space` | Play / Stop |
| `x` / `Enter` | Toggle step |
| `v` | Cycle step velocity (Normal / Accent / Ghost) |
| `p` | Audition selected track |
| `1`–`8` / `m` / `s` | Quick mute / Mute / Solo track |
| `<` / `>` | Adjust track length (`1..=32`) |
| `Tab` | Switch step page (`01–16` / `17–32`) |
| `e` / `E` | Cycle Euclidean rhythm / Rotate hits |
| `f` / `F` | Cycle focused parameter (Step & Track) |
| `+` / `-` | Adjust focused parameter |
| `r` / `0` | Cycle step ratchet (`1x..4x`) / Clear p-locks |
| `[` / `]` (`{` / `}`) | Tempo ±1 (±5) BPM |
| `,` / `.` | Swing ±2% (`50%..75%`) |
| `A` / `B` / `C` / `D` | Switch pattern bank |
| `R` / `c` | Reset clock to bar 1 / Clear track |
| `w` / `b` | Save TOML / Bounce 4-bar FLAC |
| `?` / `q` | Help overlay / Quit |

## Architecture

- `model.blood` — `Project`, `Pattern`, `Track`, `Step`, Euclidean generator, starter banks
- `codec.blood` — TOML project serialization and validation (`pkg/toml`)
- `dsp.blood` — 8-voice drum synthesizer, Cytomic 2-pole SVF, stereo mixer, oscilloscope ring
- `engine.blood` — sample-accurate clock with swing, ratchets, probability PRNG, and background audio worker
- `audio_out.blood` + `c/audio_macos.c` — Blood `service AudioOut` backed by a lock-free C11 SPSC ring buffer and macOS `AudioQueue` (`AudioToolbox`), plus `AudioOut.Null` for tests
- `bounce.blood` — offline 16-bit stereo FLAC encoder (`pkg/flac`)
- `ui.blood` — pure `pkg/tui` retained-frame interface, mouse hit targets, and keyboard controller
- `main.blood` — CLI entry (`takt`, `takt render`, `takt --snapshot`) and scoped audio/I/O worker orchestration
