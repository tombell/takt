<p align="center">
    <img src="docs/takt.png" alt="takt" width="600">
</p>

# takt

A polyrhythmic terminal drum machine and beat sequencer for macOS.

`takt` synthesizes ten built-in drum and bass voices on the fly, loads `.flac` one-shot samples on any track, runs every voice through a BPM-synced stereo delay, room reverb, and live DJ master FX bus, and exports lossless `.flac` loops and hand-editable `.toml` projects.

![takt main sequencer view](docs/screenshot-main.png)

## Features

- **10 built-in synth voices** — Kick (`BD`), Snare (`SD`), Clap (`CP`), Closed Hat (`CH`, chokes `OH`), Open Hat (`OH`), Low Tom (`LT`), Rim/Perc (`RS`), Sub/Acid Bass (`BS`), 808 Cowbell (`CB`), and Dub Minor-7th Chord (`CD`), swappable live on any track (`V`).
- **`.flac` one-shot sample tracks** — load 16- or 24-bit mono/stereo `.flac` samples onto any track with an in-app fuzzy-search browser (`L`) and live audition on highlight.
- **Send FX & Master Performance Bus** — per-track delay and reverb sends, BPM-synced stereo ping-pong delay (`1/16`–`1/2`), stereo room reverb, live bipolar DJ LPF/HPF filter sweep, analog bus drive, and bitcrusher/downsampler grit.
- **Polyrhythms & Parameter Locks** — independent track lengths (`1..32` steps across two pages), Euclidean rhythms (`e`/`E`), per-step pitch (`-24..+24st`), decay (`-50..+50%`), probability (`0..100%`), ratchets (`1x..4x`), velocity accents, and 303-style acid slide (`S`).
- **4 starter banks (`A`–`D`)** — House, Breakbeat, Polyrhythm (`16/12/9/7` with Chord & Cowbell), and blank Init.
- **Save & bounce** — save projects as plain TOML (`w`) and export 16-bit 44.1 kHz stereo `.flac` loops interactively (`b`) or from the command line (`takt render`).

## Screenshots

### Polyrhythm & Master Performance FX

Independent track lengths (`16`/`12`/`9`/`7`), Dub Chord (`CD`) and Cowbell (`CB`) voices, sample-backed tracks (`SP`), and the `BUS` panel with a live resonant DJ low-pass filter:

![takt polyrhythm and master FX bus view](docs/screenshot-fx.png)

### Fuzzy `.flac` Sample Browser

Press `L` on any track to fuzzy-search `.flac` one-shots and audition hits live as you move through matches:

![takt fuzzy FLAC sample browser modal](docs/screenshot-samples.png)

## Getting Started

Requires macOS (Apple Silicon), [Blood](https://blood-lang.org/) `0.0.20`, and Clang 16+.

```fish
git clone https://github.com/tombell/takt.git
cd takt
blood pkg fetch
blood build takt.main -o ./takt
./takt
```

Open a project file and point the sample picker (`L`) at a folder of `.flac` hits:

```fish
./takt --samples ~/Samples groove.toml
```

Render a pattern straight to lossless FLAC without opening the UI:

```fish
./takt render --bank A --bars 4 -o house.flac
./takt render groove.toml --bank C --bars 4 -o poly.flac
```

## Controls

Click any step pad, bank tab, mute/solo badge, track label, `SND`/`FX`/`BUS` tab, fader, or `[SLD]` pill with the mouse, or drive everything from the keyboard:

| Key | Action |
|---|---|
| `h`/`j`/`k`/`l` or Arrows | Move cursor |
| `Space` | Play / Stop |
| `x` / `Enter` | Toggle step |
| `v` | Cycle velocity (Normal / Accent / Ghost) |
| `S` / `r` / `0` | Toggle 303 slide / Cycle ratchet (`1x..4x`) / Clear step p-locks |
| `p` / `V` / `L` | Audition track / Swap synth voice / Load `.flac` sample |
| `t` | Cycle left panel (`SND` Track / `FX` Sends / `BUS` Master) |
| `(` / `)` / `\` | Sweep live DJ filter (LPF / HPF) / Snap flat |
| `1`–`8` / `m` / `s` | Quick mute / Mute / Solo track |
| `<` / `>` / `Tab` | Track length (`1..32` steps) / Switch page (`01–16` / `17–32`) |
| `e` / `E` | Cycle Euclidean rhythm / Rotate hits |
| `f` / `F` | Cycle focused parameter |
| `+` / `-` | Adjust focused parameter |
| `[` / `]` (`{` / `}`) | Tempo ±1 (±5) BPM |
| `,` / `.` | Swing ±2% (`50%..75%`) |
| `A` / `B` / `C` / `D` | Switch pattern bank |
| `R` / `c` | Reset clock to bar 1 / Clear track |
| `w` / `b` | Save TOML / Bounce 4-bar FLAC |
| `?` / `q` | Help overlay / Quit |

## Project Files

Pressing `w` writes a compact, hand-editable `.toml` file preserving voices, `.flac` sample paths, FX bus settings, sends, polyrhythms, slides, and parameter locks:

```toml
[[bank]]
name = "A"
bpm = 124
swing = 55
delay_div = 3
delay_feedback = 42
reverb_size = 54
filter = 0
drive = 18
crush = 0

[[bank.track]]
slot = 8
voice = "BS"
length = 16
delay_send = 10
pattern = "x..x..x...x..x.x"
locks = [
  { step = 11, vel = 108, pitch = 7, decay = 15, slide = true },
]
```

## Documentation

For workspace layout, audio engine internals, synthesis/FX details, and developer commands, see [docs/architecture.md](docs/architecture.md).
