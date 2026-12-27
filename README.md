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
blood lint app/*.blood pkg/*/*.blood
blood build takt.main -o ./takt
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

Structured as a Blood workspace (`workspace.blood`) with strict capability and FFI boundaries:

- `pkg/pattern` (`caps: []`) — pure data model (`Project`, `Pattern`, `Track`, `Step`, `VoiceKind`), Euclidean rhythm generator, and starter pattern banks
- `pkg/codec` (`caps: []`, `toml`) — hand-editable TOML project serialization and validation (`codec.encode`, `codec.decode`, `codec.Error`)
- `pkg/synth` (`caps: []`) — 8-voice drum synthesizer, Cytomic 2-pole SVF, zero-alloc stereo mixer, and oscilloscope ring
- `pkg/sequencer` (`caps: []`) — sample-accurate clock with swing, ratchets, probability PRNG, `sequencer.Engine`, and `sequencer.AudioOut` service (`AudioOut.Null`)
- `pkg/bounce` (`caps: []`, `flac`) — offline lossless 16-bit stereo FLAC encoder (`bounce.to_flac`, `bounce.Error`)
- `pkg/coreaudio` (`ffi`) — isolated macOS CoreAudio FFI boundary (`coreaudio.Macos`, `coreaudio.Live`, `c/audio_macos.c` linked with `AudioToolbox`)
- `app/` (`takt`) — CLI entry (`takt`, `takt render`, `takt --snapshot`), scoped audio & I/O workers (`worker.blood`), and pure `pkg/tui` retained-frame interface (`ui.blood`)
