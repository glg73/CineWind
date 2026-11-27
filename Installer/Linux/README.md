# CineWind for Linux

This package contains the CineWind standalone application and its VST3 plug-in
bundle for 64-bit Linux.

The release is built on Ubuntu 22.04 and tested on Ubuntu 22.04 and 24.04.
It needs a desktop session with X11 or XWayland, ALSA, FreeType, Fontconfig,
libcurl and the standard C/C++ runtime libraries. Other distributions need
compatible versions of these libraries. An audio device and a VST3 host are
required for their respective playback modes.

## Install

Open a terminal in the extracted package folder and run:

```sh
./install/install.sh
```

Default destinations do not need administrator rights:

- App: `~/.local/opt/CineWind/CineWind`
- VST3: `~/.vst3/CineWind.vst3`

To install just one item or choose different locations:

```sh
./install/install.sh --app-only --app-dir /your/app/path
./install/install.sh --vst3-only --vst3-dir /your/vst3/path
```

The VST3 bundle may also be copied manually to any VST3 search path used by
your audio host.
