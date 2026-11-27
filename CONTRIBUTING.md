# Contributing to CineWind

Thank you for helping CineWind improve.

## Before opening an issue

- Use the newest official build.
- Check existing issues first.
- For a sound or routing issue, include the host, plug-in format, operating
  system, sample rate, buffer size and a concise way to reproduce it.
- Do not publish security-sensitive reports; follow [`SECURITY.md`](SECURITY.md).

## Pull requests

1. Create a focused branch from `main`.
2. Keep each pull request limited to one clear purpose.
3. Preserve the three-layer model, the twelve-capsule internal field and the
   existing public parameter compatibility unless the change explicitly
   documents a migration.
4. Run the applicable checks before proposing the change:

   ```sh
   ./script/check_engine.sh regressions
   ./script/build_and_run.sh --build-only
   ```

5. Explain the audible, routing or visual result in the pull request.

By contributing, you agree that your contribution is provided under the
project's AGPL-3.0-or-later license.
