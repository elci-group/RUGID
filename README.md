# RUGID

RUGID is a Rust vector physics engine and GUI framework. It has an RDF
scene language (RUGID Definition File), a headless SVG path and a WGPU windowed
backend. The repository also contains research modules for observer-centric
physics (OCRS), aerodynamics, fluids, optics and relativity. These are not
claims of validated simulation accuracy.

## Render a scene without a window

From the repository root, run:

```sh
cargo run --no-default-features --bin rdf_render
```

The renderer loads [`demo.rdf`](demo.rdf) and writes `rdf_output.svg` in the
working directory. It does not require a display or GPU. For the separate
headless UI demo, use `cargo run --bin rugid`; its SVG frames go to `output/`.

## Build and test

Use a recent stable Rust toolchain with Edition 2024 support (Rust 1.85 or
later; dependencies may require newer Rust). Install it with
[rustup](https://rustup.rs). On Debian and Ubuntu the documented development
packages are `libx11-dev`, `libwayland-dev` and `libxkbcommon-dev`. On Windows
and macOS, start with the platform's standard build tools.

```sh
cargo build
cargo test
```

| Configuration | Purpose |
| --- | --- |
| Default (`wgpu`) | Builds the WGPU backend and windowed demos. Running them requires a display session and a compatible graphics adapter. |
| `--no-default-features` | Disables the WGPU backend for headless work. |
| `cargo build --features rgpum` | Enables experimental dynamic Vulkan loading and makes the `rgpum_test` binary available. Running that path requires a compatible Vulkan runtime and device. |

For windowed demos and graphics adapter troubleshooting, see
[RUNNING.md](RUNNING.md). The [documentation book](docs/book/) covers the
engine and RDF.

## Licence

[MIT](LICENSE).
