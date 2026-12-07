# Jay Morph v1.0.0

Chord-glide instrument. Press one key and you get a full chord. Press the next key and every note slides there.

## Build (Codemagic)
1. Push this folder to a new GitHub repo (for example `JayMorph`).
2. Add the repo in Codemagic. It picks up `codemagic.yaml` (workflow: *Jay Morph macOS*).
3. Download `JayMorph-macOS.zip` → `Jay Morph.component` (AU), `Jay Morph.vst3`, `Jay Morph.app` (standalone).
4. Install: copy the .component to `~/Library/Audio/Plug-Ins/Components` and the .vst3 to `~/Library/Audio/Plug-Ins/VST3`.

## Sections
1. **Set the glide.** Glide time runs from instant to 2 s. Double-click the knob for 250 ms. Slide Path: **Parallel** (voices move together) or **Nearest** (each voice takes the shortest route). Tone, Release and Level are the small knobs.
2. **Pick a sound.** Keys, Pad, Pluck or Bell, all velocity sensitive.
3. **Play one key = one chord.** Set Key and Scale, then the chord type: Triad, 7th, 9th, Sus2, Sus4, Custom or Learned. For Custom, type steps like `3434` and it becomes `3-4-3-4` (semitones stacked from the root, digits 1–9, up to 5 steps). With **Lock** on, chords always sit in the chosen octave, whatever key you hit. **Retrig** re-strikes the sound on each chord change (good for Pluck and Bell).
4. **Learn chords.** There are 12 pads, one per key (C to B). Click a pad, play any chord on your MIDI keyboard (or the on-screen keys), then let go. The chord is saved and Chord switches to **Learned**, so any C key plays pad C, any D key plays pad D, and so on. Right-click or Shift-click a pad to clear it. CLEAR wipes all 12. With Lock on, a learned chord plays where you recorded it (Octave shifts it). With Lock off, it follows the octave you trigger it from. A key with an empty pad plays the in-key 7th.

Learned chords and custom steps are saved with your Ableton project and inside saved presets (`~/Documents/Jay Morph/Presets`). The star marks a preset as a favorite.

## macOS High Sierra (10.13) install
Built for macOS 10.13+ (universal: Intel + Apple Silicon).
1. Copy `Jay Morph.component` to `~/Library/Audio/Plug-Ins/Components`
2. Copy `Jay Morph.vst3` to `~/Library/Audio/Plug-Ins/VST3`
3. Terminal: `xattr -cr ~/Library/Audio/Plug-Ins` (clears the download block)
4. Live 10: Preferences → Plug-Ins → rescan (turn on Use Audio Units for the AU)
