# CineWind

[Official website](https://gianluigiantonelli.eu/cinewind.html) · [Downloads](https://gianluigiantonelli.eu/downloads.html) · [Support the project](https://gianluigiantonelli.eu/buymeacappuccino.html)

**CineWind** is a three-dimensional wind instrument by Gianluigi Antonelli.
It creates a continuously evolving spatial wind field through three independently
mixable depth layers: **Near**, **Mid**, and **Far**.

## Sound engine

- 3 independent depth layers.
- 12 Perlin-based generators per layer (36 generators in total).
- 12 virtual microphone capsules arranged on a sphere.
- Independent local and shared fields for each depth layer, so adjacent virtual
  capsules become more correlated as the sound moves from Near to Far.
- A routing matrix for 1 to 24 output channels, with configurable satellite and
  full-range subwoofer outputs.
- Click-free START/STOP and layer ON/OFF fades.

The current builds support stereo through 24-channel output layouts. The internal
12-capsule field is kept independent from the final speaker configuration.

## Spatial output presets

The MAIN page adds an Output Preset selector between Subwoofers and START/STOP.
All existing controls retain their positions. Available presets are Stereo,
2.1, LCR, Quad, 4.1, 5.0, 5.1, 7.0, 7.1, 5.1.2, 5.1.4, 7.1.2, 7.1.4,
7.1.6, 9.1.4, 9.1.6 and Custom. Satellites counts include upper speakers.
Selecting a preset sets its counts and enables automatic host-channel mapping;
editing a count switches to Custom. Editing an output preserves the preset's
geometry and freezes the other current assignments for manual routing.

The reference geometry uses azimuth positive to the left, x forward, y left
and z up. Front L/R are at ±30°, centre at 0°, five-channel surrounds at
±110°, seven/nine-channel sides at ±100°, rears at ±145° and wides at ±60°.
Quad/4.1 use front ±45° and rear ±135°. Upper front/rear pairs use azimuths
±45°/±135° and elevation 45°; upper middle pairs use ±90°/45°. These are
fixed reference choices within the applicable guidance, not room calibration
or a certification. References: [ITU-R BS.2051-3](https://www.itu.int/rec/R-REC-BS.2051-3-202205-I/en),
[Dolby installation guidance](https://www.dolby.com/siteassets/technologies/dolby-atmos/atmos-installation-guidelines-121318_r3.1.pdf),
and [Dolby mix room design](https://professionalsupport.dolby.com/s/article/How-to-Design-a-Dolby-Atmos-Mix-Room).

The native capsule field is rendered directly. For capsule direction `d[c]`
and available main speaker direction `s[j]`, the directional kernel is
`w[j,c] = exp(10 * (dot(s[j],d[c]) - 1))`. Weights sharing a physical main
output are combined, then each capsule column is normalized as
`g[o,c] = w[o,c] / (12 * sqrt(sum_o(w[o,c]^2)))`. Thus each isolated capsule
has total main-output energy `1/144`, independent of the number of speakers;
coherent unit-amplitude capsules cannot produce a main-output peak above one.
This does not assert energy preservation for every correlated input field:
a two-channel layout cannot preserve all independent dimensions of 12 channels.
The energy statement assumes separate main/LFE destinations; assigning both
to one physical output uses bounded averaging.

A normalized spherical kernel was chosen over strict 3D VBAP: the horizontal
and upper-only layouts cannot enclose the lower hemisphere with nonnegative
VBAP triplets. The kernel continuously projects those directions onto the
available speakers without moving any capsule. No conventional bed upmix,
filters or new sound generators are introduced. Custom retains the original
circular geometry, row normalization and assignment-collision averaging.
LFE remains a separate, full-range mean of the 12 capsules, without directional
panning or bass management; missing LFE never removes content from the mains.

JUCE channel identities determine automatic mapping for named host buses.
Discrete buses use the corresponding JUCE canonical channel order. Nonexistent
outputs are disconnected and unavailable in the menus. If the host exposes
fewer channels than the preset, the directional field is normalized over the
available main speakers; the preset tooltip reports both channel counts.
An immersive preset requires a host bus with the corresponding outputs for
full playback. These are discrete PCM outputs, not an Atmos bitstream encoder,
object metadata or an automatic Dolby Renderer connection.
Standalone Audio/MIDI Settings permits up to 24 device outputs. The initial
active bus is stereo; routing choices follow the outputs enabled in that panel.

Matrices rebuild only on routing changes and crossfade over 10 ms, including
edits arriving during a fade. The audio callback uses fixed-size arrays and
atomic routing controls. Dependent parameter notifications run on the message
thread. Sessions save preset, routing mode, counts and assignments; legacy
sessions lacking the new parameters restore Custom/manual routing.

Additional checks:

```sh
./script/check_engine.sh spatial
./script/check_engine.sh spatial-gui
./script/check_engine.sh standalone-outputs
./script/check_engine.sh au # macOS: load the exact fresh AU binary, bypassing cached copies
```

## Formats

- macOS standalone application
- Audio Unit (AU)
- VST3
- Linux standalone and VST3 builds
- Windows standalone and VST3 builds

Windows builds link the C++ runtime statically, so the app and VST3 do not
require a separate Visual C++ runtime installation.
The Windows installer defaults to installation for the current user, without
requesting administrator privileges. It also offers installation for all users.
The default app and VST3 folders follow the selected mode; both folders remain
independently selectable. Per-user VST3 installation uses the standard
`%LOCALAPPDATA%\Programs\Common\VST3` location.

## Platform compatibility

Currently tested on macOS only. Compatibility with Windows and Linux has not been verified.

Community testing, feedback and contributions are welcome.

## macOS build

Install JUCE 9.0.1 in `/Applications/JUCE` and Xcode, then build through the
project script. Local builds use ad-hoc signing and require no paid certificate:

```sh
./script/build_and_run.sh --build-only
```

The canonical macOS output location is:

```text
Builds/MacOSX/build/Debug/
```

Run the engine regression checks with:

```sh
./script/check_engine.sh regressions
```

Build the selectable macOS installer with:

```sh
./script/build_macos_installer.sh
```

It creates an installer app containing the standalone app, AU and VST3. The user
can select each product independently and choose its installation folder.

## Releases and downloads

Official precompiled packages are published exclusively from the
[CineWind website](https://gianluigiantonelli.eu). This GitHub repository
contains source code and development materials only. Each official download
identifies its version and links back to the matching source tag here.
Always prefer official packages and their accompanying build notes.
See [`docs/DISTRIBUTION.md`](docs/DISTRIBUTION.md) for the release policy.

## Support

CineWind is made available so it can be explored, used and improved. If it is
useful in your work, you can [offer Gianluigi Antonelli a cappuccino](https://www.paypal.com/ncp/payment/6MXKL776A3N6U).

## Contributing

Bug reports, ideas and focused pull requests are welcome. Read
[`CONTRIBUTING.md`](CONTRIBUTING.md) and [`SECURITY.md`](SECURITY.md) first.

## License

Copyright (C) 2026 Gianluigi Antonelli.

CineWind is free software: you can redistribute it and/or modify it under the
terms of the GNU Affero General Public License as published by the Free Software
Foundation, either version 3 of the License, or, at your option, any later
version. See [`LICENSE`](LICENSE) for the complete license text.

CineWind is built with JUCE 9.0.1 under its AGPLv3 option. See
[`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md) for attribution and source
information.

## Name and artwork

The CineWind name, icon and logo identify the official project. See
[`TRADEMARKS.md`](TRADEMARKS.md) for the policy governing their use with forks,
modified builds and public distribution.

## Author

Created by **Gianluigi Antonelli**.
