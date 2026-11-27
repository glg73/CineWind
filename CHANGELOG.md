# Changelog

All notable changes to CineWind are documented in this file.

## 1.0.0 — 2026-11-25

- Official baseline release of the completed CineWind source tree.
- Includes the final two-page interface, three independent wind layers,
  Manrope typography and supplied CineWind artwork.
- Adds 16 standard spatial output presets plus Custom, including layouts
  with upper speakers through 9.1.6. Presets render the native 12-capsule
  field directly, independently of the 36 Perlin generators.
- Preserves the original circular matrix in Custom and restores old sessions
  in Custom/manual mode. Standard presets support host-aware mapping,
  manual output assignments, normalized capsule energy and 10 ms transitions.
- Keeps the GUI geometry and adds only Output Preset between Subwoofers and
  START/STOP. Manual count changes switch to Custom.
- Fixes standalone selection and negotiation of active device outputs through
  the JUCE player, including changes between 2, 6 and 24 channels.
- Builds are prepared for macOS, Windows and Linux; downloadable packages are
  distributed from the CineWind website, while GitHub remains source-only.
- Includes the JUCE, FastNoiseLite and Manrope licence notices.
- Adds the author's notice to CineWind source files and installer/build scripts.
- Removes unused local startup code and shares the existing link geometry
  between painting and click handling.
- Preserves the audio generators, capsule geometry and existing parameter IDs;
  Custom output matches 6,193,152 reference audio samples exactly.
- Verifies all presets, isolated capsule energy, upper-channel rendering,
  legacy state, zero C++ allocations in tested audio blocks, GUI hit targets
  and the fresh AU binary with all 16 outputs of a 9.1.6 bus.
- Packages the macOS installer with all three formats and their licence notices.
- Uses ad-hoc macOS signing by default and corrects the Windows installer paths.
