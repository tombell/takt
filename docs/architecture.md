# Architecture

`takt` is organized as a [Blood](https://blood-lang.org/) workspace (`workspace.blood`) that separates pure domain/DSP code from external format dependencies, macOS CoreAudio FFI, and the interactive TUI.

## Workspace Layout

Each package under `pkg/` marks a capability, dependency, or FFI boundary, matching its folder and namespace name:

| Package | Caps / FFI | Dependencies | Responsibility |
|---|---|---|---|
| `pkg/pattern` | `caps: []` | none | Pure data model (`Project`, `Pattern`, `MasterFx`, `Track`, `Step`, 10 `VoiceKind`s, `ParamFocus`), Euclidean rhythm math (`euclid.blood`), and starter banks (`presets.blood`). |
| `pkg/codec` | `caps: []` | `pattern`, `toml` | Hand-editable TOML serialization and validation (`codec.encode`, `codec.decode`, `codec.Error`). |
| `pkg/synth` | `caps: []` | `pattern` | 10-voice drum/chord/bass synth (`synth.Voice`), 303 portamento slide, linear-interpolated `SampleBank` playback, `FxBus` (BPM stereo ping-pong delay, 8-comb/4-allpass stereo room reverb, bipolar DJ SVF filter, bitcrusher, bus drive), and 64-sample oscilloscope ring (`synth.blood`, `fx.blood`). |
| `pkg/sample` | `caps: []` | `synth`, `flac` | Native 16-/24-bit mono/stereo `.flac` decoder into normalized `synth.SampleData` (`sample.decode_flac`, `sample.Error`). |
| `pkg/sequencer` | `caps: []` | `pattern`, `synth` | Sample-accurate step clock (`sequencer.Engine`), drift-free swing, ratchets, probability triggers, atomic telemetry packing, and `sequencer.AudioOut` service (`AudioOut.Null`). |
| `pkg/bounce` | `caps: []` | `pattern`, `synth`, `sequencer`, `flac` | Offline 16-bit 44.1 kHz stereo lossless FLAC renderer with sample-bank loading and send-FX decay tail (`bounce.to_flac`, `bounce.to_flac_with_samples`, `bounce.Error`). |
| `pkg/coreaudio` | `ffi` | `sequencer` | Isolated macOS FFI boundary (`coreaudio.Macos`, `coreaudio.Live`, `c/audio_macos.c` linked with `-framework AudioToolbox`). |
| `app/` (`takt`) | `tui`, `terminal`, `walk`, `coreaudio` | all workspace pkgs + `fuzzy`, `ui.tokens` | CLI entry (`main.blood`), scoped audio & disk I/O workers (`worker.blood`), and responsive `pkg/tui` retained-frame interface with FX/Bus tabs and fuzzy `.flac` sample picker (`ui.blood`). |

## Audio Engine & Threading

### Zero-Allocation Render Path

`synth.Mixer` and `sequencer.Engine` keep all 16 voice slots, ratchet queues, and oscilloscope buffers inline, while `FxBus` preallocates its fixed-length delay lines (`2 × 65,536` floats) and reverb comb/allpass buffers (`9,966 + 2,040` floats) once at startup. Loaded `.flac` one-shots are decoded off-thread and transferred as `synth.SampleData` via `AudioCmd.SetSample` / `AudioCmd.AuditionSample`. Both `synth.Mixer.render_interleaved_fx` and `sequencer.Engine.render_block` are verified allocation-free via `@budget(max_heap_allocs: 0)` in `pkg/synth/synth_tests.blood` and `pkg/sequencer/sequencer_tests.blood`.

### macOS CoreAudio Shim (`pkg/coreaudio/c/audio_macos.c`)

To avoid invoking Blood code from Apple-managed real-time CoreAudio pthreads, `c/audio_macos.c` runs a 100% C `AudioQueue` output callback (3 buffers × 256 stereo `f32` frames) fed by a lock-free C11 `<stdatomic.h>` SPSC ring buffer (8,192 frames).

On the Blood side, `app/worker.blood` runs `run_audio_worker` inside a scoped `std.tasks.PoolTasks` `fork`:

1. Drains `sequencer.AudioCmd` messages from `Channel<AudioCmd>` without blocking.
2. Renders 256-frame (`~5.8 ms`) interleaved stereo blocks whenever `sequencer.AudioOut.buffered_frames()` drops below 1,024 frames (`~23 ms`).
3. Writes packed transport state (`playing | global_step`) and L/R peak permilles into `Shared<Atomic<u64>>`, copies `ScopeSnapshot` via non-blocking `Shared.try_with_mutex`, and signals the TUI via `Sink<UiMsg>.try_send(UiMsg.AudioTick)` + `terminal.Waker.wake()`.

Because `sequencer.AudioOut` is a `shareable service`, `app/worker_tests.blood` swaps in `sequencer.AudioOut.Null` to test the full multi-threaded worker and wake channel without audio hardware.

### Asynchronous Disk I/O & Sample Browser

`tui.run` callbacks never touch the filesystem directly. TOML saves (`w`), 4-bar FLAC bounces (`b`), recursive `.flac` discovery (`pkg/walk`), live picker auditioning, and track sample decoding all run on `run_io_worker` in `app/worker.blood`, delivering results via `IoInbox` and `AudioCmd` without stalling the UI or audio thread.

## Synthesis, FX & Timing Notes

- **Swing without drift:** Each 8th-note pair (`pair = 30 * 44100 / bpm` samples) splits into `even = pair * swing / 100` and `odd = pair - even` (`swing` in `50..=75`), so every pair sums identically to the exact 8th-note duration.
- **Voices (`pkg/synth/synth.blood`):**
  - `BD` — exponential pitch-sweep sine + transient click + `tanh` drive.
  - `SD` — dual-frequency shell body + SVF band/highpass white noise.
  - `CP` — three staggered 10 ms bandpass noise bursts + room decay tail.
  - `CH` / `OH` — 6-oscillator 808 inharmonic square bank (`205.3..800 Hz`) + highpass SVF; triggering `CH` smoothly fades out any ringing `OH`.
  - `LT` — pitch-swept sine with 2nd harmonic warmth.
  - `RS` — dual modal sine resonators + short filtered transient knock.
  - `BS` — saw + sine sub through a resonant 2-pole SVF lowpass with decaying cutoff envelope and 303 portamento slide (`~48 ms`), tuned in semitones from `C2` (`65.41 Hz`).
  - `CB` — classic TR-808 dual-square metallic cowbell (`540 Hz` + `800 Hz`) through resonant bandpass SVF.
  - `CD` — 4-note minor-7th dub/house chord stab (`0, +3, +7, +10 st`) through resonant SVF lowpass with portamento slide.
  - **Samples** — linear-interpolated pitch-shifted playback of decoded `.flac` stereo buffers through track SVF `tone`, `decay`, `pan`, and FX sends.
- **Send & Master FX (`pkg/synth/fx.blood`):**
  - **Stereo Ping-Pong Delay:** BPM-synced (`1..=8` sixteenths) with warm 1-pole feedback damping and soft-clipped feedback loop.
  - **Stereo Room Reverb:** 4 damped parallel comb filters + 2 series allpass diffusers per channel with slight L/R prime-length decorrelation.
  - **Master DJ Filter:** slew-smoothed bipolar 2-pole SVF (`-64..=-1` resonant LPF `17.5 kHz → 111 Hz`, `0` click-free bypass, `+1..=+64` resonant HPF `28 Hz → 6.25 kHz`).
  - **Master Bitcrusher & Drive:** sample-and-hold decimation + 14-bit→3.5-bit quantization followed by `tanh` analog bus drive/limiter.

## Development & Verification

```fish
# Run all workspace unit, DSP zero-alloc, sample decode, FLAC, worker, and TUI audit tests
blood test

# Typecheck and lint all workspace packages (including dead-code analysis)
blood check
blood lint --dead --entry takt.main app/*.blood pkg/*/*.blood

# Build native release binary (links pkg/coreaudio/c/audio_macos.c + AudioToolbox)
blood build takt.main -o ./takt

# Inspect headless TUI layout at arbitrary dimensions
./takt --snapshot 80 24
./takt --snapshot 120 36

# Verify offline FLAC output with macOS CoreAudio tools
./takt render --bank A --bars 2 -o /tmp/takt-verify.flac; and afinfo /tmp/takt-verify.flac
```
