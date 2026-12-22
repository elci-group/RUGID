# ADR-0001: One syntax for RDF

**Status:** Proposed. **Date:** 2026-12-22.

## Context

Files with the `.rdf` extension were written in three unrelated syntaxes:

| Syntax | Used by | Parser |
|---|---|---|
| `widget:::id[a]::fill[red]` | `demo.rdf`, `template.rdf`, the book, the design guide | Yes |
| `@ontology x { @cell a { … } }` | All 16 demo scenes | None |
| `<scene><cell>…</cell></scene>` | `scenes/cornell_box_physics_demo.rdf` | None |

Because the parser skipped what it did not understand, the second and third
looked like empty scenes, not errors.

## Decision

RDF is the `element:::attribute[value]` syntax. A file in any other form is
rejected at its first unrecognised character. New features extend this syntax.

## Consequences

- Ten demos have been rewritten. Six need features RDF lacks, and are kept in
  `demos/rdf/proposed/` as a record of intent.
- `scenes/cornell_box_physics_demo.rdf`, and the program that loads it, need a
  rewrite or removal (work item W2-6).
- Keyframes, cameras and filters have no syntax yet. Each needs a proposal that
  fits this form.

## Alternatives

- **Adopt the `@` syntax.** It handles nested structures such as keyframes
  better. But it has no parser and no specification, and all the documentation
  would have to be rewritten.
- **Support several.** Each feature would have to be specified, implemented and
  tested once per syntax.
