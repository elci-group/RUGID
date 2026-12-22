# RUGID Engineering Directive

| | |
|---|---|
| **Document** | RGD-DIR-002 |
| **Date** | 2026-12-22 |
| **Status** | Proposed; takes effect when the maintainer merges it |
| **Baseline** | `master` at `1660da7` |
| **Relation to RGD-DIR-001** | That document is the feature roadmap. This one sets the standard features must meet. It replaces RGD-DIR-001's Phase 0, and Phases 1–5 resume when wave W2 below is complete. |

## 1. Summary

RUGID has a real core: a layout model where every size is relative, a compact
scene language, and a renderer that needs no GPU. Its algorithms are mostly
sound. **What it lacks is any check on whether it works.** The same failure
appears at every level: something reports success that nobody verified.

- All 16 demo scenes were written in `@ontology`, which RUGID had no parser for.
  The demo script printed "Complete" for each of them.
- The CI job called "beta" compiled with stable.
- The parser dropped 32 of the 59 elements in the project's own template, and
  returned success.
- Saving a mesh to RGD discarded it, and returned success.
- RGD-DIR-001 records the demo script as working.

Adding features on top of this multiplies the problem. So this directive puts
one rule above the rest, **never report success you have not checked**, and
orders the work so that existing claims become true before new ones are made.

Wave W1 is done, in pull requests #2 to #6 and #8. Section 7 lists the decisions
only the maintainer can make.

## 2. Findings

Each finding was reproduced by running the code, unless marked *read*, which
means it comes from reading the source alone.

Severity: **S1** crash, code injection or data loss from ordinary input;
**S2** wrong results; **S3** erodes trust or slows work.

### Fixed in W1

| Finding | Severity | Fixed in |
|---|---|---|
| A 17-byte RDF file exhausts memory; junk, deep nesting and stray indentation overflow the stack | S1 | #3 |
| Scene text is written into SVG unescaped, so it can inject script | S1 | #4 |
| `RgdDocument::load` always panics; `save` discards meshes | S1 | #5 |
| Null function pointers and uninitialised memory in the experimental Vulkan loader (*read*) | S1 | #2 |
| RDF content is dropped without an error; numeric text renders blank | S2 | #3 |
| Stacking order changes from run to run | S2 | #4 |
| 3D shapes are lit from behind and appear black; RDF draws them as flat boxes | S2 | #4 |
| Deferred cells lose up to 80% of their motion | S2 | #4 |
| One document hashes to a different address on nearly every parse | S2 | #5 |
| Binary STL almost never loads; corrupt ASCII STL loads as zeros | S2 | #5 |
| RUGID cannot read `@ontology`, the language its demos are written in | S2 | #8 |
| A scene that lists its elements flat, as Goya's model does, renders empty; 3D shapes with an `origin` are off centre | S2 | #8 |
| No demo scene loads; `rdf_render` ignores its arguments and exits 0 on failure | S3 | #6 |
| CI is red on current stable, tests only `--lib`, and never runs beta | S3 | #2 |
| 7 known vulnerabilities in the lockfile, none reachable from RUGID's own input as far as we can tell (*read*) | S3 | #2 |

### Open

| ID | Finding | Severity | Work item |
|---|---|---|---|
| O-1 | RDF animations (`move`, `fade`) are parsed but never played | S2 | W2-1 |
| O-2 | Fades do not accumulate: ten steps of −0.05 leave opacity at 0.95, not 0.5 | S2 | W2-1 |
| O-3 | Misspelled RDF attributes are ignored | S2 | W2-2 |
| O-4 | Collision detection exists, but nothing calls it; bodies pass through each other (*read*) | S2 | W2-3 |
| O-5 | The WGPU backend re-parses the SVG text every frame, loses gradients, and draws every rectangle over every polygon (*read*) | S2 | W3-3 |
| O-6 | `WgpuPlatform::new` panics on a machine with no usable GPU (*read*) | S2 | W3-2 |
| O-15 | The WGPU backend reads text positions as percentages of the window, so text from any scene file is misplaced (*read*) | S2 | W3-3 |
| O-7 | The Gemini client returns placeholder text as a successful answer (*read*) | S2 | W2-6 |
| O-8 | `FluidSystem::register` adds 100 test particles to every fluid (*read*) | S2 | W2-6 |
| O-9 | `cornell_box_physics` cannot start: its scene file is XML | S3 | W2-6 |
| O-10 | The library prints to the terminal, and the telemetry module has no callers | S3 | W2-4 |
| O-11 | `shapes3d`, `optics`, `fluid`, `relativity`, `spacetime`, `thermodynamics` and `filters` have no unit tests of their own | S3 | W2-5 |
| O-12 | None of the 39 `unsafe` blocks says why it is sound | S3 | W3-5 |
| O-13 | The headless build still compiles a windowing library | S3 | W3-4 |
| O-14 | Six unmaintained or unsound dependencies, all through the wgpu 0.19 stack | S3 | W3-1 |

## 3. Engineering rules

"Must" is a condition of merging. A rule nobody checks is a wish, so each one
names what enforces it.

| | Rule | Enforced by |
|---|---|---|
| **R1** | **Never report success you have not checked.** Unfinished code must return an error or sit behind a feature flag. It must not return `Ok` with a placeholder. Programs must exit non-zero on failure. | Review; `tests/cli.rs` |
| **R2** | **Input that is not understood is an error**, with a file and line. No skipping, and no silent defaults for a value of the wrong type. | `tests/rdf_parser.rs`, `tests/gscene.rs` |
| **R3** | **Untrusted input has limits** on size, depth and time. Lengths and counts in a file must be checked before they are used to allocate. Scenes, meshes and assets are untrusted. | Random-input test; W4-3 |
| **R4** | **Text is escaped where it leaves the program.** Only `RawSvg` skips this, and never with text from a file. | `tests/rendering.rs` |
| **R5** | **The same input gives the same output.** `HashMap` order must not reach output, hashes or scheduling. | Repeat-render tests |
| **R6** | **Library code must not panic on bad input.** `unwrap` is for tests. `expect` must state why failure is impossible. | Review; lint after W2 |
| **R7** | **`unsafe` stays inside `src/platforms/`**, and each block has a `// SAFETY:` comment. | Review; lint after W3-5 |
| **R8** | **Shipped scenes and documented examples are tests.** | `tests/scenes.rs` |
| **R9** | **Every fix comes with a test that fails without it.** | Review |
| **R10** | **Every dependency earns its place.** The PR must say why it is needed and what it replaces. | `cargo deny`; review |

## 4. Quality gates

### Before a change merges

1. These CI jobs pass: lint and docs on all three feature sets, tests on the
   pinned toolchain, headless and all-feature builds, parity with Goya, minimum
   Rust version, and supply chain. Beta is advisory.
2. A person has read it and chosen to merge it. Automated review does not count.
3. Changes to behaviour are described in the PR and in `CHANGELOG.md`.
4. Changes to drawing include a before and after image.
5. `@ontology` changes in Goya first. RUGID then raises the revision that
   `tools/goya-parity` is pinned to, and matches it. See
   [ADR-0001](adr/0001-scene-syntax.md).
6. A decision that would be expensive to reverse has a record in `docs/adr/`.

### Before a release

1. No open S1 findings, and every open S2 is listed in the release notes.
2. The weekly latest-stable job is green.
3. Windowed demos have been run by hand on at least one real GPU, and the
   release notes say which.
4. The version follows semantic versioning. Before 1.0, a breaking change raises
   the minor version.

### Toolchain policy

The compiler is pinned in `rust-toolchain.toml` and raised on purpose, in a PR
of its own. The minimum supported version is in `Cargo.toml`. It may rise in a
minor release, with a changelog entry.

## 5. Work plan

Sizes are relative: **S** is one small PR, **M** is a few, **L** needs a design
first. They are not time estimates.

### W1: Stop the bleeding (done, #2 to #6 and #8)

**Exit test:** CI is green, no known S1 findings remain, and every shipped scene
renders.

### W2: Make existing claims true

| ID | Work | Done when | Size |
|---|---|---|---|
| W2-1 | Play RDF animations | Tests show `move` and `fade` reaching their target on time, for all three modifiers. Opacity accumulates. | M |
| W2-2 | Declare RDF attributes in one table | An unknown attribute is an error that suggests the nearest name. The book's reference is generated from the table. | M |
| W2-3 | Connect collision detection to the physics step | A dropped ball rests on a plane and does not tunnel at high speed. Builds on `feat/anti-parallelism`, which changes the same code, so land that first. | L |
| W2-4 | Log through `log` | No `println!` in library code. Telemetry is either connected or deleted. | S |
| W2-5 | Test the untested physics | Each module is checked against known results, such as time dilation at a given speed or momentum before and after. | M |
| W2-6 | Remove false fronts | O-7, O-8 and O-9 are fixed, and empty `ironbeam` modules are deleted. | S |
| W2-7 | Teach `@ontology` | The book and the design guide use it, and cover `:::` only for 3D models. | M |

**Exit test:** no open S2 findings except those assigned to W3. RGD-DIR-001's
Phase 1 may then begin.

### W3: A platform worth building on

| ID | Work | Done when | Size |
|---|---|---|---|
| W3-1 | Upgrade wgpu, glyphon and winit | The `ignore` list in `deny.toml` is empty. | L |
| W3-2 | Return errors from `WgpuPlatform::new` | A machine without a GPU gets a clear message. | S |
| W3-3 | Give backends a typed display list | SVG and WGPU both draw from it, and a test compares them on the shipped scenes. Needs an ADR. | L |
| W3-4 | Make winit optional | The headless build does not compile it. Breaks the `Platform` trait. | M |
| W3-5 | Decide the future of `rgpum` | It is either documented, block by block, or removed. | S |
| W3-6 | Test on Windows and macOS | Both are in the CI matrix, as the README claims to support them. | M |
| W3-7 | Move demo programs to `examples/` | Installing the crate no longer builds about 40 binaries. | S |

Do W3-3 before adding any drawing feature. Each one added to the current design
has to be written twice, once as SVG and once as code that parses that SVG.

### W4: Ready for other people to depend on

| ID | Work | Done when | Size |
|---|---|---|---|
| W4-1 | Define the public API | Internals are private, public items are documented, and CI detects breaking changes. | L |
| W4-2 | Release 0.2.0 | It is tagged, with release notes, and passes the release gate. | S |
| W4-3 | Fuzz continuously | Scheduled jobs fuzz the scene and STL readers and keep what they find as test cases. | M |
| W4-4 | Set performance budgets | CI fails when a benchmark regresses beyond an agreed margin. | M |
| W4-5 | Measure coverage | There is a baseline, and it may not fall. | S |

## 6. Security

- **What is untrusted:** scene files in either syntax, STL and RGD files, and `.blend` files.
- **What an attacker could want:** to crash or hang a program that loads a scene,
  or to run script in the browser of whoever views the SVG.
- **Report problems** as described in [`SECURITY.md`](../SECURITY.md).
- **Dependencies** are checked on every PR and every week. A vulnerability with a
  compatible fix is patched at once. One without needs a dated reason in
  `deny.toml`.

## 7. Decisions needed from the maintainer

| | Decision | Recommendation |
|---|---|---|
| **D1** | Which scene syntax is RUGID's? Three were in use. | **Decided 2026-12-22:** `@ontology`, as Goya defines it. See [ADR-0001](adr/0001-scene-syntax.md). |
| **D2** | Protect `master`? Anyone with write access can push to it today, and CI does not block merging. | Yes. Require the CI jobs now. Require an approval only once there is a second reviewer, because GitHub does not let authors approve their own pull requests. |
| **D3** | Turn on private vulnerability reporting? It is off, and `SECURITY.md` relies on it. | Yes, before merging this document. |
| **D4** | What is the core product? The repository holds a UI framework, a physics engine, a CAD importer, an IDE and a Vulkan driver layer. | The scene language, layout and headless renderer. Put `ironbeam`, `rgpum`, `imbm` and `ocrs` behind an `experimental` feature. |
| **D5** | May agents write to this repository? `.elci/project.toml` says `agent_write_authority = false`, but this work was prepared by an agent at the maintainer's request. | **Partly decided 2026-12-22:** the maintainer allowed this agent to open PRs wherever they fit. Still open: keep merging for people, and record both in the manifest. |
| **D6** | Which manifest is right? `.elci/project.toml` says *experiment* and *prototype*. `ELCI.toml` says *research* and *M1*, and that there is no library. | Reconcile them. |

## 8. Risks

| Risk | Response |
|---|---|
| Strict parsing rejects scenes that used to load in part | Errors give the line, and `rdf_render --check` finds them in advance. |
| Feature work resumes before W2 is done | The W2 exit test is a condition of RGD-DIR-001's Phase 1. |
| One maintainer reviews everything | Small PRs, and rules that CI checks where possible. |
| wgpu falls further behind while W2 is under way | W3-1 does not depend on W2, and can start early. |
| WGPU output is not tested in CI | The release gate requires a run on a real GPU until W3-3 adds a comparison test. |

## 9. Keeping this document honest

Update the findings table in the PR that closes a finding. At the end of each
wave, re-run every claim in section 2 and record the date here.

| Date | Checked |
|---|---|
| 2026-12-22 | All findings, against `1660da7` and the W1 branches |
| 2026-12-22 | `@ontology` parity, against Goya `25beda9` |
