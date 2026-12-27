# Architecture

`takt` is organized as a [Blood](https://blood-lang.org/) workspace (`workspace.blood`) that separates pure domain/DSP code from external format dependencies, macOS CoreAudio FFI, and the interactive TUI.

## Workspace Layout

Each package under `pkg/` marks a capability, dependency, or FFI boundary, matching its folder and namespace name:

| Package | Caps / FFI | Dependencies | Responsibility |
|---|---|---|---|
| `pkg/pattern` | `caps: []` | none | Pure data model (`Project`, `Pattern`, `Track`, `Step`, `VoiceKind`, `ParamFocus`), Euclidean rhythm math (`euclid.blood`), and starter banks (`presets.blood`). |
| `pkg/codec` | `caps: []` | `pattern`, `toml` | Hand-editable TOML serialization and validation (`codec.encode`, `codec.decode`, `codec.Error`). |
| `pkg/synth` | `caps: []` | `pattern` | 8-voice drum/bass synthesizer (`synth.Voice`), Cytomic 2-pole SVF, stereo mixer (`synth.Mixer`), deterministic `xorshift64*` PRNG, and 64-sample oscilloscope ring. |
| `pkg/sequencer` | `caps: []` | `pattern`, `synth` | Sample-accurate step clock (`sequencer.Engine`), drift-free swing, ratchets, probability triggers, atomic telemetry packing, and `sequencer.AudioOut` service (`AudioOut.Null`). |
| `pkg/bounce` | `caps: []` | `pattern`, `sequencer`, `flac` | Offline 16-bit 44.1 kHz stereo lossless FLAC renderer (`bounce.to_flac`, `bounce.Error`). |
| `pkg/coreaudio` | `ffi` | `sequencer` | Isolated macOS FFI boundary (`coreaudio.Macos`, `coreaudio.Live`, `c/audio_macos.c` linked with `-framework AudioToolbox`). |
| `app/` (`takt`) | `tui`, `terminal`, `coreaudio` | all workspace pkgs + `ui.tokens` | CLI entry (`main.blood`), scoped audio & disk I/O workers (`worker.blood`), and pure `pkg/tui` retained-frame interface (`ui.blood`). |

## Audio Engine & Threading

### Zero-Allocation Render Path

`synth.Mixer` and `sequencer.Engine` store all 16 polyphonic voice slots, ratchet queues, and oscilloscope buffers inline as fixed-size arrays. Both `synth.Mixer.render_interleaved` and `sequencer.Engine.render_block` are verified allocation-free via `@budget(max_heap_allocs: 0)` in `pkg/synth/synth_tests.blood` and `pkg/sequencer/sequencer_tests.blood`.

### macOS CoreAudio Shim (`pkg/coreaudio/c/audio_macos.c`)

To avoid invoking Blood code from Apple-managed real-time CoreAudio pthreads, `c/audio_macos.c` runs a 100% C `AudioQueue` output callback (3 buffers × 256 stereo `f32` frames) fed by a lock-free C11 `<stdatomic.h>` SPSC ring buffer (8,192 frames).

On the Blood side, `app/worker.blood` runs `run_audio_worker` inside a scoped `std.tasks.PoolTasks` `fork`:

1. Drains `sequencer.AudioCmd` messages from `Channel<AudioCmd>` without blocking.
2. Renders 256-frame (`~5.8 ms`) interleaved stereo blocks whenever `sequencer.AudioOut.buffered_frames()` drops below 1,024 frames (`~23 ms`).
3. Writes packed transport state (`playing | global_step`) and L/R peak permilles into `Shared<Atomic<u64>>`, copies `ScopeSnapshot` via non-blocking `Shared.try_with_mutex`, and signals the TUI via `Sink<UiMsg>.try_send(UiMsg.AudioTick)` + `terminal.Waker.wake()`.

Because `sequencer.AudioOut` is a `shareable service`, `app/worker_tests.blood` swaps in `sequencer.AudioOut.Null` to test the full multi-threaded worker and wake channel without audio hardware.

### Asynchronous Disk I/O

`tui.run` callbacks do not perform filesystem I/O directly. Instead, `w` (save TOML) and `b` (bounce 4-bar FLAC) enqueue `IoJob` messages onto a second scoped worker (`run_io_worker` in `app/worker.blood`), keeping UI rendering and live audio completely glitch-free during encoding.

## Synthesis & Timing Notes

- **Swing without drift:** Each 8th-note pair (`pair = 30 * 44100 / bpm` samples) splits into `even = pair * swing / 100` and `odd = pair - even` (`swing` in `50..=75`), so every pair sums identically to the exact 8th-note duration.
- **Voices (`pkg/synth/synth.blood`):**
  - `BD` — exponential pitch-sweep sine + transient click + `tanh` drive.
  - `SD` — dual-frequency shell body + SVF band/highpass white noise.
  - `CP` — three staggered 10 ms bandpass noise bursts + room decay tail.
  - `CH` / `OH` — 6-oscillator 808 inharmonic square bank (`205.3..800 Hz`) + highpass SVF; triggering `CH` smoothly fades out any ringing `OH`.
  - `LT` — pitch-swept sine with 2nd harmonic warmth.
  - `RS` — dual modal sine resonators + short filtered transient knock.
  - `BS` — saw + sine sub through a resonant 2-pole SVF lowpass with decaying cutoff envelope, tuned in semitones from `C2` (`65.41 Hz`).

## Development & Verification

```fish
# Run all workspace unit, DSP zero-alloc, FLAC, worker, and TUI audit tests
blood test

# Typecheck and lint all workspace packages (including dead-code analysis)
blood check
blood lint --dead --entry takt.main app/*.blood pkg/*/*.blood

# Build native release binary (links pkg/coreaudio/c/audio_macos.c + AudioToolbox)
blood build takt.main -o ./takt

# Inspect headless TUI layout at arbitrary dimensions
./takt --snapshot 80 24
./takt --snapshot 116 32

# Verify offline FLAC output with macOS CoreAudio tools
./takt render --bank A --bars 2 -o /tmp/takt-verify.flac; and afinfo /tmp/takt-verify.flac
```
