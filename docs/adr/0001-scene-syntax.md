# ADR-0001: Scenes are written in `@ontology`, as Goya defines it

**Status:** Accepted. The maintainer decided on 2026-12-22 that `@ontology`
mirrors Goya. How RUGID does that, below, is proposed with this record.

## Context

RUGID's scene files were written in three unrelated syntaxes:

| Syntax | Used by | RUGID's parser |
|---|---|---|
| `widget:::id[a]::fill[red]` | `demo.rdf`, `template.rdf`, the book, the design guide | Yes |
| `@ontology x { @cell a { … } }` | All 16 demo scenes | None |
| `<scene><cell>…</cell></scene>` | `scenes/cornell_box_physics_demo.rdf` | None |

Because the parser skipped what it did not understand, the second and third
looked like empty scenes, not errors.

Goya has a complete parser for the second. Its language, GY-LANG/1, is specified
in Goya's `docs/contracts.md` and tested there. Goya calls the first syntax
"legacy RDF", but writes its 3D models in it.

## Decision

`@ontology` is the scene language, and Goya defines what it means. RUGID reads
the same scenes and puts every element in the same place. To do that:

- RUGID has its own parser, in `src/gscene`. It cannot use Goya's, because Goya
  depends on RUGID.
- New syntax is agreed in Goya first. RUGID does not extend the language.
- What RUGID does not act on is reported. If it would change the picture, it is an
  error.
- The `:::` syntax stays supported, for the models that `@spatial.model` refers to
  and for existing scenes. It gets fixes, but no new features.

## Consequences

- Two implementations can drift apart. `tools/goya-parity` compares them in CI,
  over Goya's own scenes and generated ones, at a pinned Goya revision.
- Adopting a newer GY-LANG means raising that revision and fixing whatever the
  comparison reports.
- Ten demos have been rewritten, because the originals used constructs that Goya
  refuses too. Six need features the language lacks, and are kept in
  `demos/rdf/proposed/`.
- The book and the design guide still teach the `:::` syntax (work item W2-7).
- `scenes/cornell_box_physics_demo.rdf`, and the program that loads it, need a
  rewrite or removal (work item W2-6).

## Alternatives

- **Keep only `:::`.** This was the first draft of this record. It would have left
  RUGID and Goya with different languages for the same scenes.
- **Move Goya's parser into a crate that both use.** This would remove the second
  implementation, and is the better end state. But `goya-lang` also covers
  interactions, state and platform policy, so splitting it is a decision for Goya.
