//! `@ontology` scenes, the language RUGID shares with Goya.
//!
//! Goya defines the language as GY-LANG/1 (`docs/contracts.md` in
//! `elci-group/goya`), and this module mirrors it: every scene that
//! `goya_lang::parse` accepts, [`parse`] accepts, and [`layout`] gives it the
//! same rectangles, to the millipoint. RUGID cannot depend on `goya-lang`,
//! because Goya depends on RUGID, so `tools/goya-parity` compares the two.
//!
//! RUGID draws scenes; it does not run them. Declarations that only matter to a
//! running application, such as `@interaction`, are accepted but not checked,
//! and are listed in [`Scene::ignored`]. Constructs that would change the
//! picture, but are not supported, are errors.
//!
//! ```
//! use rugid::gscene::{layout, parse};
//!
//! let scene = parse(r#"@ontology demo {
//!     @cell root { extent: (200, 100) @button go { position_p: (0.5, 0) text: "Go" } }
//! }"#)?;
//! let frame = layout(&scene, 800.0, 600.0);
//! assert_eq!(frame.nodes[1].rect.x, 100_000); // millipoints
//! # Ok::<(), rugid::gscene::ParseError>(())
//! ```

mod layout;
mod lexer;
mod load;
mod parser;

pub use layout::{DrawNode, Frame, MP, RectMp, layout};
pub(crate) use load::load;
pub use load::{BACKGROUND, FOREGROUND};
pub use parser::{MAX_DEPTH, parse};

/// Whether `source` is an `@ontology` scene rather than RDF.
pub fn is_ontology(source: &str) -> bool {
    // A byte order mark is not allowed, but the scene parser says so best.
    let mut rest = source.trim_start_matches('\u{feff}').trim_start();
    while let Some(comment) = rest.strip_prefix("//") {
        rest = comment
            .split_once('\n')
            .map_or("", |(_, after)| after)
            .trim_start();
    }
    rest.starts_with('@')
}

/// A parsed scene.
#[derive(Debug, Clone, PartialEq)]
pub struct Scene {
    /// The name after `@ontology`
    pub name: String,
    pub root: Element,
    /// What was accepted but has no effect in RUGID, in source order
    pub ignored: Vec<Ignored>,
}

/// Something in a scene that RUGID accepts but does not act on.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Ignored {
    /// As written, for example `@interaction increment` or `text-anchor`
    pub what: String,
    pub line: usize,
}

/// A scene that could not be parsed.
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct ParseError {
    pub message: String,
    pub line: usize,
}

impl std::fmt::Display for ParseError {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        write!(f, "line {}: {}", self.line, self.message)
    }
}

impl std::error::Error for ParseError {}

#[derive(Debug, Clone, Copy, PartialEq, Default)]
pub struct Vec3 {
    pub x: f64,
    pub y: f64,
    /// Kept, but not used by layout
    pub z: f64,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Default)]
pub enum Kind {
    #[default]
    Cell,
    Button,
    Input,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Default)]
pub enum Anchor {
    #[default]
    Start,
    Middle,
    End,
}

/// A `@cell`, `@button` or `@input`. Lengths are in points; those ending in `_p`
/// are fractions, usually of the parent.
#[derive(Debug, Clone, PartialEq, Default)]
pub struct Element {
    pub name: String,
    /// The authored `id:`
    pub id: Option<String>,
    pub kind: Kind,
    pub position: Option<Vec3>,
    pub extent: Option<Vec3>,
    pub position_p: Option<Vec3>,
    pub extent_p: Option<Vec3>,
    /// `0xRRGGBB`; an alpha component is accepted and dropped, as in Goya
    pub fill: Option<u32>,
    pub stroke: Option<u32>,
    pub stroke_width: Option<f64>,
    /// Fraction of the element's shorter side
    pub stroke_width_p: Option<f64>,
    pub text: Option<String>,
    pub text_size: Option<f64>,
    /// Fraction of the element's height
    pub text_size_p: Option<f64>,
    pub anchor: Option<Anchor>,
    /// Columns to wrap text at
    pub wrap: Option<u32>,
    /// Children may extend past this element, and are clipped to it
    pub scroll: bool,
    pub placeholder: Option<String>,
    pub spatial: Option<Spatial>,
    pub children: Vec<Element>,
    pub line: usize,
}

/// 3D content hosted by an element.
#[derive(Debug, Clone, PartialEq, Eq)]
pub enum Spatial {
    /// `@spatial.model`: the path of an RDF model, relative to the scene file
    Model { source: String },
    /// `@spatial.viewport`: a camera in a separate environment
    Viewport,
}
