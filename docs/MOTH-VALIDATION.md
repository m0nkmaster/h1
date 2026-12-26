# MOTH development validation

MOTH is developed on branch `moth`, based on `memory-optimisations` at `786e7c5`. The original checkout is unchanged.

## macOS host prerequisites

Use Python 3.13 with Pillow supporting RAQM, rather than the system Python 3.9 Pillow. For an isolated environment:

```sh
uv venv --python /opt/homebrew/bin/python3.13 /tmp/h1-test-env
uv pip install --python /tmp/h1-test-env/bin/python Pillow
export PATH=/tmp/h1-test-env/bin:$PATH
unset PYTHONPATH
python3 -c 'from PIL import features; assert features.check("raqm")'
sh tools/build_host.sh
sh tests/run_tests.sh
sh tests/run_fuzz.sh
```

The host build also required two portability fixes included in this branch: POSIX 2008 declarations for `snprintf`, and excluding device `.pool` section attributes from `PLAT_HOST` builds. Neither changes device code placement.

## Checks performed

- Full host regression suite, including MOTH state migration, controls, release, and wing impulse/settling.
- Versions 4, 5, 6, 8 and 9 load into save version 10; independent version-9 byte-offset fixture preserves all sixteen original instrument slots.
- One-core/two-core output matched across 144 sections, including MOTH layered with another instrument.
- Four-seed address/undefined-behaviour fuzz run.
- Native 240x240 idle/active PNGs and a 72-frame silent GIF rendered from firmware code, under `build/moth-preview/`.
- Complete WebAssembly module built using Homebrew LLVM and `lld`; Node validated it, selected MOTH, and ran its audio/frame loop without a halt. This is not a browser UI or hardware test.

The host compiler still reports a pre-existing shadow warning in `core/synth.c`. LLVM's WebAssembly build additionally reports the existing unused `cur` variable.

## Change scope

Production/tooling: 201 lines added, 35 removed (net +166). Tests: 190 added, 17 removed (net +173). Documentation and generated listing metadata are excluded from those counts.

## Limits

The device package build stopped because the AC79 SDK was unavailable (`cpu/wl82/tools/uboot.boot` missing). Device flash/RAM fit, CPU timing, audible output on the FM-1 and physical controls remain unverified. No device was flashed and no release package was published.

Save version 10 is 3,404 bytes, versus 3,344 bytes for version 9. Older firmware cannot read the new snapshot: retain a backup before using this development branch on hardware.
