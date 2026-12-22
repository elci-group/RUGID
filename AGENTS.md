# RUGID Codebase Guide for Agents

## Project Overview
RUGID is a Rust-based GUI framework and rendering engine. It features a custom scene description language called **RDF** (RUGID Definition File) and supports multiple backends (Headless, WGPU).

## Essential Commands

### Build & Run
- **Build**: `cargo build`
- **Test**: `cargo test`
- **Run Main Demo**: `cargo run` (Runs `src/main.rs`, which generates SVG frames in `output/`)
- **Benchmarks**: `cargo bench`

### Known Issues / Gotchas
- **rgpum_test Binary**: `src/bin/rgpum_test.rs` requires the `rgpum` feature; its `[[bin]]` entry in Cargo.toml sets `required-features = ["rgpum"]`, so plain `cargo build` skips it. Build it with `cargo build --features rgpum` (see `docs/technical_directive.md`, P0-1).
- **Headless Environment**: By default, `src/main.rs` uses a headless platform and outputs SVG frames. Real-time rendering requires a display server and `wgpu` backend (see `RUNNING.md`).

## Code Structure

### Core (`src/`)
- `lib.rs`: Main library entry point, exports all modules.
- `main.rs`: The default executable. Currently runs a hardcoded programmatic demo.

### Key Modules
- **`src/rdf/`**: **RUGID Definition File** parser and loader.
  - Architecture: Lexer → Parser → AST → Converter → OntologicalNode.
  - `.rdf` files use a custom syntax (e.g., `element:::attr[val]`).
- **`src/ironbeam/`**: The IDE/Tooling layer (Editor, Viewer, Widgets).
- **`src/physics/`**: Physics engine (Aero, Fluid, Optics, Relativity).
- **`src/ocrs/`**: Observer-Centric Reality Solver.
- **`src/platforms/`**: Backend implementations (`headless`, `wgpu`, `tui`).
- **`src/widgets/`**: UI widget implementations.

### Demos
- `demos/rdf/`: Working `.gscene` scenes, all rendered by `tests/scenes.rs`, and the RDF models they show.
- `demos/rdf/proposed/`: Scenes for features the language lacks. They do not load, by design.
- `demos/run_quick_demo.sh`: Renders every working demo to `output/demos/`.

## Conventions
- **Scene syntax**: Write scenes in `@ontology { … }`, in `.gscene` files. Goya defines the language, so RUGID must read it exactly as Goya does (`docs/ontology_scenes.md`; checked by `tools/goya-parity/run.sh`). The older RDF syntax, `type:::key[value]::key2[value]` with indentation for hierarchy, stays supported: Goya's 3D models are written in it.
- **Error Handling**: Custom error types (e.g., `RdfError` in `src/rdf/mod.rs`).
- **Testing**: Unit tests are co-located in modules (e.g., `#[cfg(test)] mod tests`). Behaviour users rely on is covered in `tests/`: `rdf_parser`, `gscene`, `rendering`, `scenes` and `cli`.

## Agent Instructions
0. **Read [`docs/engineering_directive.md`](docs/engineering_directive.md) first.** Its rules (section 3) and merge gates (section 4) apply to every change. Open pull requests; leave merging to a person.
1. **Running Demos**: To render a scene headlessly, use `cargo run --bin rdf_render -- SCENE -o OUT.svg` (defaults: `demo.rdf` → `rdf_output.svg`; see `--help`) or `demos/run_quick_demo.sh`. For new simulations, modify `src/main.rs`. On display-less systems, use the headless binaries and `HeadlessPlatform` — do not expect wgpu windowed apps to open.
2. **Visual Verification**: The system outputs SVGs to `output/`. Use `ls -l output/` to verify generation.
3. **Dependencies**: `wgpu` is optional but default. For headless environments, ensure code falls back gracefully or explicitly uses `HeadlessPlatform`.
