# Contributing

The [engineering directive](docs/engineering_directive.md) sets the rules and
the order of work. The short version: never report success you have not checked.

## Setup

Install [rustup](https://rustup.rs); it picks up the pinned compiler by itself.
On Debian or Ubuntu, also install:

```bash
sudo apt-get install pkg-config libwayland-dev libx11-dev libxkbcommon-dev
```

## Before you open a pull request

```bash
cargo fmt --all
cargo clippy --all-targets --all-features -- -D warnings
cargo clippy --all-targets --no-default-features -- -D warnings
cargo test --all-targets
cargo deny check     # cargo install cargo-deny
```

- A fix needs a test that fails without it.
- A change to drawing needs a before and after image.
- `@ontology` is defined by Goya, so changes to it start there. After any change to
  `src/gscene`, run `tools/goya-parity/run.sh`.
- Add a line to `CHANGELOG.md` if users will notice the change.

## Where things are tested

| File | Covers |
|---|---|
| `src/**` | Units, next to the code |
| `tests/rdf_parser.rs` | What RDF accepts and rejects |
| `tests/gscene.rs` | `@ontology` scenes, from source to picture |
| `tools/goya-parity` | That RUGID and Goya read `@ontology` alike |
| `tests/rendering.rs` | What a scene looks like as SVG |
| `tests/scenes.rs` | Every shipped scene and documented example |
| `tests/cli.rs` | `rdf_render` |
