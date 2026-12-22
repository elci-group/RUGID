# RDF demos

Each scene here renders with no display or GPU. CI loads and renders all of
them on every change (`tests/scenes.rs`).

```bash
# One scene
cargo run --no-default-features --bin rdf_render -- demos/rdf/16_calculator.rdf --size 400x600

# All of them, to output/demos/
demos/run_quick_demo.sh
```

`rdf_render --help` lists the options. `--frames N` renders a later moment of a
moving scene, and `--check` reports errors without writing a file.

| Scene | Shows |
|---|---|
| `01_hello_world` | Window, pane, widget and text |
| `02_nested_boxes` | Sizes relative to the parent |
| `03_grid_layout` | Nested stacks and `flex` |
| `04_basic_cube` | A still 3D shape |
| `05_platonic_solids` | Several shapes side by side |
| `06_complex_geometry` | A many-faced shape, turning |
| `07_rotating_cube` | Rotation speeds |
| `08_multi_rotation` | Rotation about different axes |
| `16_calculator` | A complete interface with `origin` |
| `17_media_player` | Nested panes |

Numbers are kept from the original plan, so there are gaps.

## Proposed scenes

`proposed/` holds six scenes written for features RDF does not have yet, in an
earlier draft of its syntax. They do not load. They are kept as a record of
what the language is meant to grow into:

| Scene | Needs |
|---|---|
| `09_morphism` | Keyframes over shape type, size and color |
| `10_text_morphism` | Text reveal and keyframed text size |
| `11_collision` | Physics bodies and collision response |
| `12_cornell_box` | A camera, and planes placed in 3D |
| `15_filters` | Filter effects |
| `20_motion_3d` | A camera, cylinders, and keyframed position |

To promote one, rewrite it in the syntax of [`template.rdf`](../../template.rdf)
once the feature exists, and move it up a directory.
