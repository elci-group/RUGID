# RUGID Tough Display 1.03 • RGDT00004

This independent VideoOut test uses CPU-generated immutable A/B patterns, two 8 MiB direct-memory slots and a confirmed flip identifier for each frame. It makes no Piglet, EGL or GLES calls. It tests display acquisition and presentation only. There is no hardware 3D qualification here.

Expect a V0 notification, then alternating teal A and amber B about once a second. V8 means 30 matching display flip IDs were observed. Verify the image by eye as well. The last frame stays for ten seconds. Errors include the stage and a return value. A negative status or timeout pauses for 30 seconds. V1 opens display, V2 allocates, V3 maps, V4 registers, V5 sets flip rate, V6 submits, V7 observes and V9 closes. Each run replaces /data/RGDT00004.log if writable. Nothing is needed from previous packages.

## Paella build audit

This build uses the native Paella runner from Teef-E20-Workshop-Source.zip. The application adapter main.rs changes the title, payload, object inventory and output file. The compiler, linker, converter, package, toolchain admission, independent reader and verification modules are unchanged. See adapter.diff, paella.log and verification.json. The probe runs through the same packaging stages. Its executable does not run on a physical PS4 as part of package verification. Paella validates files and tools and cannot prove EGL acquires a display at runtime. Teef also has an SDL software output fallback, so its successful launch alone cannot prove Piglet worked there.

Build on Linux with Rust, the pinned OpenOrbis v0.5.4 SDK, LLVM 18 and OpenSSL 1.1 for PkgTool. Supply a profile matching profile.example.toml. Tools must run in a clean environment. From this directory run

    cargo build --manifest-path paella/Cargo.toml --locked --release
    paella/target/release/paella-teef "$PWD/profile.toml"

For host panel checks run

    g++ -std=c++17 -Wall -Wextra -Werror -fsanitize=undefined,bounds game.cpp -o host
    ./host

A.bgra and B.bgra are 1920 by 1080. labels.h is included. To regenerate it in a clean folder run bash labels.sh followed by python3 make-labels.py with ImageMagick and DejaVu Sans Bold available.

Paella source from elci-group/goya via the Workshop kit under MIT OR Apache-2.0. OpenOrbis toolchain and sample modules from https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain/releases/tag/v0.5.4 . See the toolchain notice and module source in notices.
