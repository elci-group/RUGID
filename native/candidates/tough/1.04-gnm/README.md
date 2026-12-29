# RUGID Tough GNM 1.04 • RGDT00005

This diagnostic preserves the VideoOut path reported working in 1.03. The user reported a crash after that test. This build stays open on either result. Use the PS menu to close the application after G7 or an error. No automatic teardown is attempted. This isolates the exit symptom. It does not establish a root cause or fix the earlier exit path.

The first two panels are CPU controls. The next 24 frames use OpenGNM to issue six GPU command processor fills directly into the inactive display buffer. Each frame must produce a unique end-of-pipe value, pass three pixel samples in each of the six bands and receive a matching VideoOut flip ID before continuing. Colour bands advance roughly once per second. A G7 message confirms these checks. Check the picture too. No shader-based rasterisation or GPU utilisation measurement is included. A status code confirms only the checks that preceded it. If there is an error, read /data/RGDT00005.log before relaunch. V1–V7 track the VideoOut path. G1 means command encoding, G2 submission, G3 submit done, G4 completion timeout, G5 pixel mismatch and G6 verified pixels. No console test has been performed by the builder.

Host tests run via bash check.sh with GCC and G++. They check both control frames and simulate application of the six encoded fills across 24 phases with negative controls. They do not execute GNM on a PS4.

To rebuild, use OpenOrbis 0.5.4 with OO_PS4_TOOLCHAIN set, LLVM 18, Rust and a local Paella profile matching profile.example.toml. The OpenGNM build uses the OpenOrbis target triple. The application adapter links the resulting archive and libSceGnmDriver. The sample profile needs local paths. Each Paella tool must run with a clean environment.

    make -C opengnm CC=clang lib
    cargo build --release --locked --manifest-path paella/Cargo.toml
    paella/target/release/paella-teef "$PWD/profile.toml"

Paella is from the Teef Workshop kit, elci-group/goya, MIT OR Apache-2.0. The original OpenGNM source is at https://github.com/PS4-OpenGNM/opengnm (MIT). See opengnm/LICENSE and notices for credits. OpenOrbis 0.5.4 release https://github.com/OpenOrbis/OpenOrbis-PS4-Toolchain/releases/tag/v0.5.4 .
