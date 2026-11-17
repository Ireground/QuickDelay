# QuickDelay

A simple 8-tap delay (VST3) for REAPER, modelled on ReaDelay but without the clunkiness.

- **Taps:** 8 tabs. Click a tab (or its marker on the timeline) to edit it; click the dot on a tab to turn it on/off. The timeline shows every tap on a beat grid, with faint marks for its feedback repeats.
- **Time:** NORMAL / DOTTED / TRIPLET / MS buttons. In the synced modes, drag the top or bottom number of the fraction up/down (1-32 over 1-64, so 3/16, 8/4, 3/24...). **MENU** has the common divisions. In MS mode, drag the value (1 ms to 10 s).
- **Per tap:** feedback, lowpass, hipass, resolution (bits), stereo width, volume, pan.
- **LINK:** each control has a LINK switch. When it's on, changing that control on any tap sets the same value on all 8 taps (time links mode, fraction and ms together). **LINK ALL** switches every link at once.
- **ENABLED**, **SOLO ACTIVE** (hear only the selected tap), **RESET TAP**, plus global **WET** and **DRY**.
- **SIZE:** 100-200% presets in the header, or drag the bottom-right corner. The size is saved with the project.
- Every tap parameter can be automated in REAPER (T1 Feedback, T2 Lowpass, ...).

## Mouse

| Where | Action | What it does |
|---|---|---|
| Slider | Drag, mouse wheel | Change (Shift = fine) |
| Slider | Double-click | Reset |
| Fraction numbers / ms value | Drag up/down, mouse wheel | Change (Shift = fine) |
| Fraction numbers / ms value | Double-click | Reset |

## Building on GitHub

Every push builds the plugin automatically (Actions tab, about 10 minutes).

1. Open the latest green run in the **Actions** tab and download **QuickDelay-VST3-Windows**.
2. Unzip it and copy the `QuickDelay.vst3` folder to `C:\Program Files\Common Files\VST3`.
3. In REAPER: Options > Preferences > Plug-ins > VST > **Re-scan**.

The `jsfx` folder holds the JSFX version.
