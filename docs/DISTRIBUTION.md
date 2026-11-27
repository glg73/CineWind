# Distribution

CineWind source code is published under AGPL-3.0-or-later in the official
repository. Official precompiled packages are distributed exclusively from the
[CineWind website](https://gianluigiantonelli.eu). GitHub contains source code
and development materials only: no release assets or public binary downloads.
An explicitly requested manual build in the private repository may create
one-day private Actions artifacts solely for transfer to the maintainer's
disk. Delete those artifacts after downloading and verifying the packages.
The workflow disables this collection on public repositories and ordinary tag builds.

## What users should download

Publish user-facing packages on the CineWind website as versioned download
files. GitHub Actions may build and verify the source; temporary private
transfer artifacts must never become user-facing downloads.

| Platform | User-facing package |
| --- | --- |
| macOS | Installer containing the app, AU and VST3; not Developer ID-signed or notarized |
| Windows | Installer containing the standalone app and VST3; unsigned |
| Linux | Versioned archive or AppImage plus the VST3 bundle |

Each package page must state the CineWind version, supported OS, included
formats, checksum and the link to this source repository.

## Before publishing a release

1. Confirm the source tag and `CineWind.jucer` version match.
2. Build and test the intended platform package.
3. Verify the package contents and the platform-specific installation steps.
4. Publish release notes and SHA-256 checksums alongside the packages.
5. Keep the matching source tag permanently available in this repository.

## macOS distribution without a paid Apple account

The project does not use a paid Apple Developer Program membership. Therefore
the macOS installer, app, AU and VST3 are not Developer ID-signed or
notarized. The default build uses an ad-hoc signature for local build integrity;
this is not recognised by Gatekeeper as a public distribution signature.
Gatekeeper may ask the user to explicitly approve the application
at first launch. The website’s installation instructions must state this
clearly and provide the required manual approval steps.

For the no-cost package, run `./script/export_release.sh` with no arguments;
it exports using an ad-hoc signature without requiring a certificate. The
`--distribution` option is reserved for a future paid Developer ID identity.
`CINEWIND_SIGNING_IDENTITY` can select a certificate when one is available.

## Windows distribution without a paid code-signing certificate

The Windows workflow builds an installer with separately selectable CineWind
App and VST3 components. The default VST3 location is the Windows common VST3
folder, and both destinations can be changed by the person installing it.

The Windows installer is intentionally unsigned. Windows may show a reputation
or publisher warning on first installation; the website’s installation
instructions must state this clearly.

The project accepts voluntary cappuccino support at
[gianluigiantonelli.eu/buy-me-a-cappuccino](https://gianluigiantonelli.eu/buy-me-a-cappuccino).

## Linux package

The Linux build produces `CineWind-<version>-linux-x86_64.tar.gz`. It contains
the standalone application, VST3 bundle, AGPL license and an installer script.
The installer defaults to `~/.local/opt/CineWind` for the app and `~/.vst3` for
the VST3 bundle, but supports custom paths without administrator rights.
