# Demos

Each scene here renders with no display or GPU. CI renders all of them on every
change (`tests/scenes.rs`), and checks with Goya's own parser that they are valid
(`tools/goya-parity`).

```bash
# One scene
cargo run --no-default-features --bin rdf_render -- demos/rdf/16_calculator.gscene --size 400x600

# All of them, to output/demos/
demos/run_quick_demo.sh
```

`rdf_render --help` lists the options. `--frames N` renders a later moment of a
moving scene. `--check` reports errors, and anything that has no effect in RUGID,
without writing a file.

The scenes are written in [`@ontology`](../../docs/ontology_scenes.md), the language
RUGID shares with Goya. The 3D shapes in `models/` are RDF, which is what
`@spatial.model` refers to. For a complete RDF scene, see
[`template.rdf`](../../template.rdf).

| Scene | Shows |
|---|---|
| `01_hello_world` | A cell with text |
| `02_nested_boxes` | Sizes relative to the parent, and strokes |
| `03_grid_layout` | Positions in points |
| `04_basic_cube` | A still 3D model |
| `05_platonic_solids` | Several models side by side |
| `06_complex_geometry` | A many-faced shape, turning |
| `07_rotating_cube` | Rotation speeds |
| `08_multi_rotation` | Rotation about different axes |
| `16_calculator` | A complete interface with buttons |
| `17_media_player` | Nested panels |

Numbers are kept from the original plan, so there are gaps.

## Proposed scenes

`proposed/` holds six scenes that need features neither RUGID nor Goya has, so they
do not load. They are kept as a record of what the language could grow into:

| Scene | Needs |
|---|---|
| `09_morphism` | Keyframes over shape type, size and color |
| `10_text_morphism` | Text reveal and keyframed text size |
| `11_collision` | Physics bodies and collision response |
| `12_cornell_box` | A camera, and planes placed in 3D |
| `15_filters` | Filter effects |
| `20_motion_3d` | A camera, cylinders, and keyframed position |

New syntax has to be agreed in Goya first, since Goya defines the language.
