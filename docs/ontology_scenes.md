# `@ontology` scenes

`@ontology` is the scene language RUGID shares with Goya. Goya defines it as
GY-LANG/1 in [`docs/contracts.md`](https://github.com/elci-group/goya/blob/main/docs/contracts.md);
this page covers what RUGID does with it. The older `element:::attr[value]` RDF
syntax still works, and a file is read as `@ontology` if that is how it starts.

```ontology
@ontology hello {
    @cell root {
        fill: #1a1a1a
        @cell greeting {
            position_p: (0.1, 0.4) extent_p: (0.8, 0.2)
            text: "Hello, RUGID!" text-size: 48
        }
        @button start { position_p: (0.1, 0.7) extent: (160, 48) fill: #3a7ac8 text: "Start" }
    }
}
```

## Elements

A scene is made of `@cell`, `@button` and `@input` elements, each inside its
parent. One point is one pixel.

| Property | Meaning |
|---|---|
| `position`, `extent` | Points, from the parent's top left. Without an `extent`, an element fills its parent. |
| `position_p`, `extent_p` | The same as fractions of the parent. These win over points. |
| `fill` | Background colour: `#rgb`, `#rrggbb` or `#rrggbbaa`. Alpha is ignored. |
| `stroke`, `stroke-width`, `stroke-width-p` | Border, drawn inside the element and above its children |
| `text`, `text-size`, `text-size-p` | Text, and its size in points or as a fraction of the element's height |
| `wrap` | Break text after this many characters |
| `placeholder` | Shown in an `@input` that has no `text` |
| `scroll: true` | Children may extend past the element, and are clipped to it |

An element is kept inside its parent, so one that is too big is cut down to fit.

`fill` never colours text. Text is in the host's colour, which is a light grey on
a dark background here, as in Goya's reference host. It starts at the top left of
a cell and in the middle of a button.

## 3D models

A cell can show a model from an RDF file in the scene's own directory:

```ontology
@ontology viewer {
    @cell stage {
        fill: #101018
        @spatial.model {
            source: "models/cube.rdf"
            observation { domain: spherical; interaction: orbit }
            rendering { strategy: hybrid; fallback: live }
        }
    }
}
```

## Differences from Goya

RUGID draws scenes and does not run them.

- **Accepted without effect:** `@interaction`, `@state`, `@iden` and other
  application behaviour, `text-anchor`, and properties the language does not
  define. They are listed in `LoadedScene::metadata.ignored`. RUGID does not check
  what is inside these blocks, so check applications with Goya.
- **Not clipped:** a 3D model that is larger than its cell shows outside it.
- **Refused:** whatever would change the picture but is not supported. That is
  `@graphic`, `@draw`, `@link`, `@desktop`, `@platform`, `@spatial.viewport`,
  `present-when`, `fill-to`, `appear-s` and per-device text.

`tools/goya-parity/run.sh` checks RUGID against Goya's own parser and layout, and
runs in CI.
