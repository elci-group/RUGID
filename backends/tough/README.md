# RUGID Tough | RT-001 device probe

The first implementation ticket in RUGID-TOUGH-001: a standalone
true-3D GLES2 device probe and the first portable Rust/C mesh validation
interface. It does not link Teef, WGPU, SVG or the RUGID desktop runtime.
The `tough/` directory is ready to place at the root of the RUGID repository.
No existing game, save or default renderer was changed.

## Run on Linux

From the extracted archive root, run the included x86-64 Linux executable:

```sh
EGL_PLATFORM=surfaceless MESA_GLES_VERSION_OVERRIDE=2.0 ./bin/linux/tough-probe
EGL_PLATFORM=surfaceless MESA_GLES_VERSION_OVERRIDE=2.0 ./bin/linux/tough-probe --size 1920 1080 --capture tough.ppm
```

Requires a C++ runtime and EGL/GLESv2 runtime libraries. To rebuild with a
Rust 1.100.1-compatible compiler, C++17 and EGL/GLES2 development headers:
`make -C tough test`. The probe is bounded to 3600 frames, 20 lifecycle
cycles and 1920×1080. Readback is used for diagnostic calibration and the
optional still, not in the measured loop. Software Mesa uses the same shader,
indexed draws and depth path but is not evidence of PS4 performance.

## Reproduce the PS4 compile

In an authorized configured OpenOrbis v0.5.4 build environment, export
`OPENORBIS_ROOT`, `CLANGXX` (Clang 18), `LD_LLD` (LLD 18) and optionally
`RUSTC`. Then use `./tough/build-ps4-elf.sh ./tough-ps4-build`.
The evidence contains results from both this compile-only command and Paella
native compile/link S04/S05. The bundled Paella output under `bin/ps4/` is
an **unsigned development ELF**, not an installer. No signing or packaging
was performed.

The PS4 adapter resolves named EGL/GLES entry points from Piglet **already
loaded by the authorized title host**. If not present, it fails at startup
with `PLATFORM_UNAVAILABLE`. The adapter does not load private system paths
or modify console settings. The default GLSL path is gated on actual shader
compiler availability and active XYZ/UV/MVP/sampler bindings. If runtime
GLSL is unavailable, an authorized host may supply its own approved shader
binary pair and format using the probe's `--approved-shader-binaries`
option. Unknown formats and missing or unlinked shaders are rejected. Neither
compiler availability nor a valid binary pair has been verified on PS4.

## What the probe checks

- RGBA8, depth24, negotiated render-surface dimensions, expected current
  context, shader capabilities and limits.
- Two crossing opaque triangles rendered both ways: the same interior
  depth winners. With depth disabled, changing order changes those winners.
- A textured indexed cube, slanted near-plane checkerboard, calibrated UV
  and RGB samples, perspective-only depth change, alpha blending, motion
  outside the frame marker, and a withheld-cube negative control.
- Persistent mesh/index buffers and a checkerboard texture: 1,124 logical
  bytes uploaded once. Uniforms change every frame; no CPU world image or
  per-frame vertex/index data is uploaded. EGL surfaces and driver overhead
  are not counted in 1,124 bytes.
- Twenty create/draw/teardown cycles and injected missing symbol, unsupported
  surface, missing shader and failed allocation after partial setup.
- A visible 12-bit frame ID at bottom left: bit 0 is the first coloured cell
  after the left margin. Yellow cells are set, dark blue cells are clear.
  For physical qualification, independently capture and decode the display
  sequence. Swap calls are not proof of distinct displayed frames.

## Gate status

G0 is partial: the engine and source are pinned, but no same-revision
physical PS4 baseline or representative replay was captured.
G1 remains open pending a physical base PS4 run through an authorized
title environment, proof of the 3D shader path and depth-bearing surface,
and independent presentation evidence. The local test included 3,600
headless GLES2 iterations, not 3,600 externally observed frames.
G2 has only mesh-admission/ABI proof. Full device/resource API, replay,
residency, Teef adoption, second-title reuse and 1080p30 qualification
remain open. No changes were published to the RUGID remote.

API semantics: [Khronos OpenGL ES 2.0 specification](https://registry.khronos.org/OpenGL/specs/es/2.0/es_full_spec_2.0.pdf).
