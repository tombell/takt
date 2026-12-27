<p align="center">
    <img src="docs/takt.png" alt="takt" width="600">
</p>

# takt

A polyrhythmic terminal drum machine and beat sequencer for macOS.

`takt` synthesizes all eight voices on the fly—no sample packs required—and ships with four ready-to-play pattern banks, per-track step lengths, per-step parameter locks, hand-editable TOML project files, and lossless FLAC bounce.

## Features

- **8 built-in synth voices** — Kick (`BD`), Snare (`SD`), Clap (`CP`), Closed Hat (`CH`, chokes `OH`), Open Hat (`OH`), Low Tom (`LT`), Rim/Perc (`RS`), and Sub/Acid Bass (`BS`).
- **Polyrhythms** — set each track's length independently (`1..32` steps) across two pages (`01–16` / `17–32`) with live per-track playheads.
- **Parameter locks** — lock pitch (`-24..+24st`), decay (`-50..+50%`), trigger probability (`0..100%`), ratchets (`1x..4x`), and velocity accents (ghost / normal / accent) on individual steps.
- **Euclidean rhythms** — distribute hits evenly across any track length (`e`) and rotate them (`E`).
- **4 starter banks (`A`–`D`)** — House, Breakbeat, Polyrhythm (`16/12/9/7`), and blank Init.
- **Save & bounce** — save projects as plain TOML (`w`) and export 16-bit 44.1 kHz stereo `.flac` loops interactively (`b`) or from the command line (`takt render`).

## Getting Started

Requires macOS (Apple Silicon), [Blood](https://blood-lang.org/) `0.0.20`, and Clang 16+.

```fish
git clone https://github.com/tombell/takt.git
cd takt
blood pkg fetch
blood build takt.main -o ./takt
./takt
```

Open an existing project or create a named one:

```fish
./takt groove.toml
```

Render a pattern straight to lossless FLAC without opening the UI:

```fish
./takt render --bank A --bars 4 -o house.flac
./takt render groove.toml --bank C --bars 4 -o poly.flac
```

## Controls

Use at least 66×22 terminal cells. At 110×32, the pads grow to 5×2 cells and the lower edge shows velocity. Diamonds mark parameter locks, brackets mark the cursor, and each track has its own playhead.

Click a pad to toggle it or a track label to audition it. Click a fader to select it, then use `+` or `-` to adjust its value. The transport, bank tabs, page selector and mute/solo badges also respond to clicks.

| Key | Action |
|---|---|
| `h`/`j`/`k`/`l` or Arrows | Move cursor |
| `Space` | Play / Stop |
| `x` / `Enter` | Toggle step |
| `v` | Cycle velocity (Normal / Accent / Ghost) |
| `p` | Audition selected track |
| `1`–`8` / `m` / `s` | Quick mute / Mute / Solo track |
| `<` / `>` | Track length (`1..32` steps) |
| `Tab` | Switch page (`01–16` / `17–32`) |
| `e` / `E` | Cycle Euclidean rhythm / Rotate hits |
| `f` / `F` | Cycle parameter (Step & Track) |
| `+` / `-` | Adjust focused parameter |
| `r` / `0` | Cycle ratchet (`1x..4x`) / Clear step p-locks |
| `[` / `]` (`{` / `}`) | Tempo ±1 (±5) BPM |
| `,` / `.` | Swing ±2% (`50%..75%`) |
| `A` / `B` / `C` / `D` | Switch pattern bank |
| `R` / `c` | Reset clock to bar 1 / Clear track |
| `w` / `b` | Save TOML / Bounce 4-bar FLAC |
| `?` / `q` | Help overlay / Quit |

## Project Files

Pressing `w` writes a compact, hand-editable `.toml` file. Active steps use `.` (off), `g` (ghost), `x` (normal), and `X` (accent), with optional `locks` for per-step overrides:

```toml
[[bank]]
name = "A"
bpm = 124
swing = 55

[[bank.track]]
voice = "BD"
length = 16
pattern = "X...x...X...x..g"
locks = [
  { step = 16, vel = 64, prob = 45 },
]
```

## Documentation

For workspace layout, audio engine internals, synthesis details, and developer commands, see [docs/architecture.md](docs/architecture.md).
