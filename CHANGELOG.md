# Changelog

Notable changes, newest first. Versions follow
[semantic versioning](https://semver.org).

## Unreleased

### Security
- An unclosed bracket in an RDF file no longer exhausts memory. Junk characters
  and deep nesting no longer overflow the stack.
- Text and attributes are escaped in SVG output. RDF colors cannot contain
  `url(…)`.
- Updated dependencies with 7 known vulnerabilities.

### Changed
- **RDF mistakes are errors.** Unknown characters, stray text, misaligned
  indentation and values of the wrong type used to be skipped.
- **3D shapes are lit from the front**, so every 3D scene looks different.
- **RDF widgets without a `fill` are transparent**, not an arbitrary color.
- `origin` positions panes as well as widgets. For a `shape3d` it is the center.
- `LoadedScene::root` is an `Option`. It is `None` for an `@ontology` scene.
- RDF orbit speed is in radians per frame, as the template specifies.
- Asset hashes have new values, and are the same on every run.
- Corrupt STL files are rejected instead of loading in part.
- RGD, glTF and Blender functions that are not implemented return errors.
- The minimum Rust version is 1.88. The documented 1.85 never worked.

### Added
- **`@ontology` scenes**, read and laid out exactly as in Goya. See
  [the guide](docs/ontology_scenes.md).
- `rdf_render` takes a scene, `--output`, `--size`, `--frames` and `--check`.
- RDF: `::` continuation lines, `[~]` animations, `extent[flex,1]`, hyphenated
  attribute names, and `content` as another name for `value`.

### Fixed
- RDF scenes that list their elements flat, each with a `parent`, are drawn in
  full.
- Binary STL files load.
- Cells are painted in document order, the same way every time.
- Cells deferred by the update budget catch up instead of losing motion.
- Opacity, rounded shapes, fonts and window background are drawn.
- `load_rdf` replaces the current scene, and keeps it if loading fails.
