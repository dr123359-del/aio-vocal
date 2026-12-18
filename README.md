# AIO Vocal: auto vocal mix & master for FL Studio

An all-in-one VST3 vocal plugin. Put it on your vocal mixer track, click **AUTO** and play the vocal.
The plugin listens to about 12 s of singing, analyzes the recording and **sets up the whole chain by itself**:

| Stage | What it does | How AUTO sets it |
|---|---|---|
| Input | gain staging | brings the average vocal level to about -20 dBFS |
| Low Cut | 24 dB/oct filter | raised when rumble below 80 Hz is detected |
| Gate | removes noise between phrases | only on when the background noise is less than 40 dB below the vocal |
| Auto-Tune | PSOLA engine (formants preserved, no chipmunk effect): speed from smooth to hard robotic, Humanize, Flex-Tune, Formant, Vibrato, MIDI note input | key and scale detected from your vocal, the rest from the preset |
| Corrective EQ | mud 300 Hz, box 800 Hz, harshness 3.5 kHz | only cuts bands that stick out above a reference vocal |
| Compressor | evens out dynamics | ratio from the recording's dynamic range, threshold and makeup from the style |
| De-esser | split-band, only reduces the top end on S/SH/CH | threshold and range from the sibilance level |
| Tone | saturation, low 150 Hz, presence 5 kHz, air 12 kHz | adds brightness when the vocal is dull |
| Character | distortion (up to fuzz / hard clip), stereo doubler, pitch shifter (±12 st with mix), OTT multiband compression, tempo-synced glitch / stutter | from the preset |
| Lo-fi | telephone filter, bitcrusher (bits + sample rate), tape wobble, tape hiss and vinyl crackle | from the preset |
| Space | delay synced to FL tempo and reverb | from the style |
| Output | peak limiter | ceiling -1 dB |

Styles: **Rap / Trap, Pop, R&B / Soul, Rock, Drill, Speech / Podcast**.

Artist-inspired presets (interpretations based on how critics and listeners describe each artist's
vocal sound, not the artists' actual settings):

| Preset | Sound |
|---|---|
| che (rage) | screamed hard-tuned rage, constant blown-out distortion, pitched up, lo-fi |
| bleood (rage) | layered, garbled, blown-out vocal inside a blurry rage mix |
| slayr (digicore) | slick, heavy auto-tune drenched in reverb, clear syllables, light grit |
| matt proxy (experimental) | fuzzy auto-tuned lead, tin-can band-limited, buzzing crackle, digitised |
| disoc8 (suicidal love) | emotional hard-tuned melody washed in reverb and delay, light grit (a guess: no descriptions of this track's sound were found) |
| rebzyyx (hyperpop) | nightcore-high hard-tuned voice, bitcrushed, stuttering, glossy OTT |
| Lucy Bedroque (cyborg) | ultra-processed cyborg voice, robotic tune, octave-up layer, rough crush |

Picking a preset sets the knobs right away. Clicking AUTO then fits the preset to your voice.
The **A/B** button compares the result with the original. Every knob can still be adjusted by hand,
and the report explains what was detected and why each setting was chosen.

![AIO Vocal](docs/screenshot.png)

## Install (Windows)

**Easiest: the installer.** Download [AIO-Setup.exe](https://github.com/dr123359-del/aio-vocal/releases/download/latest/AIO-Setup.exe), run it, pick what you want (all 5 plugins + AIO Reference by default) and click Install. It puts the plugins in `C:\Program Files\Common Files\VST3`, adds Start-menu shortcuts and an uninstaller. Then in FL Studio: Options > Manage plugins > Find installed plugins. Windows may show "Windows protected your PC" because the installer is not code-signed: click "More info" > "Run anyway".

Manual install:
1. Download `AIO-Vocal-Windows.zip` from **Releases** (latest) and unzip it.
2. Copy the `AIO Vocal.vst3` folder to `C:\Program Files\Common Files\VST3\`.
3. In FL Studio: **Options → Manage plugins → Find installed plugins**.
4. On your vocal mixer track: empty slot → **AIO Vocal**.

## Usage
1. Pick a style or preset.
2. Click **AUTO** and press play. The bar shows progress, and the plugin finishes by itself after about
   12 s of singing. You can also click **STOP / APPLY** earlier.
3. Done. Fine-tune the knobs by ear if you like.

Tips:
- **MIDI mode:** route MIDI to the plugin (in the plugin wrapper: settings → MIDI input port, and the same port on a MIDI Out channel). While notes are held, the vocal is tuned exactly to them.
- The plugin reports about 45 ms of latency to FL Studio, which compensates for it automatically.
- Check the Auto-Tune **Key** and **Scale** match your beat. AUTO guesses them from the vocal, but the beat's key is what counts.
- Put AIO Vocal **first** on the vocal track. Pitch correction (Pitcher, NewTone, Auto-Tune) goes **before** it.
- Analyze the dry vocal, without other effects.
- The plugin mixes and "masters" the vocal. Your full beat still benefits from a limiter on the master
  (e.g. Fruity Limiter, Maximus).

## AIO Tune (separate auto-tune plugin)

![AIO Tune](docs/aio-tune.png)

The same PSOLA engine as in AIO Vocal, as a stand-alone pitch-correction plugin. Use it on ad-libs and doubles, before another chain, or while recording.

- **Live pitch graph:** your voice (thin line) and the tuned result (bright line) over the notes of the key. The tonic is marked in rose.
- **Key & Scale:** Major, Minor, Chromatic, Harmonic Minor, Minor/Major Pentatonic. **DETECT KEY** listens for 8 s of singing and sets them for you.
- **LOW LATENCY (recording):** about 25 ms instead of 45 ms, for monitoring while you record. Voices below ~110 Hz pass through untouched in this mode.
- **Correction:** Retune Speed (shown as the time to reach the note), Amount, Humanize, Flex-Tune.
- **Voice:** Formant, Transpose (±12 st, formants kept), Vibrato, Vib Rate.
- **MIDI:** send notes to the plugin and the vocal is tuned exactly to them.
- **Presets:** Natural, Pop polish, Hard tune (trap), Rage robot, Digicore, Hyperpop chipmunk, Octave up (angel), Octave down (demon), Singer vibrato, Subtle (50% blend).

Install it like AIO Vocal: copy the `AIO Tune.vst3` folder from `AIO-Tune-Windows.zip` to `C:\Program Files\Common Files\VST3\`.
Download: https://github.com/dr123359-del/aio-vocal/releases/download/latest/AIO-Tune-Windows.zip

## AIO Harmony (vocal harmonizer)

![AIO Harmony](docs/aio-harmony.png)

Instant backing vocals from your lead, using the same PSOLA engine (formants stay natural).

- **4 voices:** each has an interval in the key (Octave down, 6th/5th/4th/3rd down, Double, 3rd/4th/5th/6th up, Octave up), Level, Pan and Formant.
- **Key & Scale + DETECT KEY:** the harmonies follow the scale, so a "3rd up" is always the right third for that note.
- **MIDI chords:** play a chord to the plugin and voices 1–4 sing its notes.
- **Global:** Lead (dry vocal level), Harmonies (bus level), Width, Humanize (timing and pitch drift per voice, like a real choir), Retune Speed, Darken.
- **Notes keyboard:** shows what you sing (L) and what each voice sings (1–4) live.
- **Presets:** Thirds (pop), Triad stack, Wide double, Octaves, Angel choir, Digicore stack, Hyperpop chipmunk, Demon layer, Rage ad-lib, Power fifths.

Use it on an insert (Lead at 100%) or on a send/duplicate track (Lead at 0%, harmonies only).
Download: https://github.com/dr123359-del/aio-vocal/releases/download/latest/AIO-Harmony-Windows.zip

## AIO Chop (vocal glitch)

![AIO Chop](docs/aio-chop.png)

Tempo-synced glitch effects for vocals, locked to FL Studio's tempo. Zero latency (it works on audio that has already played).

- **Grid:** Rate (1/4, 1/8, 1/8 T, 1/16, 1/16 T, 1/32) and Repeat (slice size for stutters: 1x–16x per step).
- **Effects:** Stutter, Octave stutter, Reverse (the previous step backwards), Tape Stop, Half Speed (octave down drag), Gate. Each knob sets how often that effect is picked.
- **Chaos:** how many steps get an effect. **Pitch Ramp** makes stutters rise or fall. **Smooth** sets the click-free fades. **Mix** blends with the dry vocal.
- **Pattern:** Random (new every bar) or Loop 1/2/4 bars (repeats, so the chorus glitches the same way every time). **NEW PATTERN** rolls a new one.
- **Pattern view:** shows which effect lands on each step of the current bar.
- **MIDI trigger:** C3 stutter, D3 octave, E3 reverse, F3 tape stop, G3 half speed, A3 gate. Program glitches on the piano roll exactly where you want them (set Chaos to 0).
- **Presets:** Subtle stutter, Hyperpop glitch, Chaos (1/32), Tape stop ends, Reverse fx, Trap triplets, Robot gate, Digicore skip, Rising stutter.

Download: https://github.com/dr123359-del/aio-vocal/releases/download/latest/AIO-Chop-Windows.zip

## AIO Shape (time & volume shaper)

![AIO Shape](docs/aio-shape.png)

Draw tempo-synced curves on four lanes. Each lane has its own on/off, Rate (1/16 to 4 bars) and Depth.

- **TIME:** how far behind real time the audio plays. A rising line slows it down (half-time), steps make stutters, a steep rise plays backwards, and a slowing curve gives a tape stop. Jumps are crossfaded, so there are no clicks.
- **VOLUME:** sidechain pump, gates, trance gate, fades.
- **FILTER:** low-pass, high-pass or band-pass with resonance. Sweeps and wobbles.
- **PAN:** ping-pong and auto-pan.
- **Editing:** click to add a point, drag to move, double-click to delete. SNAP locks to a 1/16 grid, and points on the same position make hard steps. Each lane has ready shapes to start from.
- **Presets:** Half-time, Half-time last beat, Tape stop (end of bar), Scratch, Reverse half, Stutter, Sidechain pump, Trance gate, Wobble filter, Filter sweep up, Ping-pong gate, Lo-fi half-time.
- Curves are saved with the FL project. Zero latency.

Download: https://github.com/dr123359-del/aio-vocal/releases/download/latest/AIO-Shape-Windows.zip

## AIO Reference (app: your mix vs a reference track)

![AIO Reference](docs/aio-reference.png)

A stand-alone Windows app (no install, just run `AIO Reference.exe`). Drop a reference track on the left and your mix on the right (WAV, MP3, FLAC, OGG, AIFF). Two files dropped at once are loaded as reference + mix.

- **Measures:** loudness (integrated LUFS, ITU-R BS.1770), loudest 3 s, true peak, punch (PLR), tempo, key, stereo width, length.
- **Spectrum:** both tracks overlaid, level-matched, so you only see the tonal difference.
- **Your mix vs reference:** six bands (Sub, Bass, Low-mid, Mid, Presence, Air) measured against the vocal range, with the difference in dB.
- **What to change:** concrete advice, for example "Low-mid +2.3 dB: cut a bell around 400 Hz by about 1.8 dB", loudness and limiter, dynamics, mono low end, stereo width. **COPY** puts it on the clipboard.
- **Match score:** 0–100% similarity to the reference.

Download: https://github.com/dr123359-del/aio-vocal/releases/download/latest/AIO-Reference-Windows.zip

## Building
```
cmake -B build
cmake --build build --config Release
```
JUCE is downloaded automatically. Offline test: `cmake -B build -DAIO_BUILD_TESTS=ON`, then run `AIOVocalTest`.

JUCE license: AGPLv3 / commercial.
