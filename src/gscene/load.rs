//! Draws a laid-out scene the way Goya's targets do.
//!
//! One point is one pixel. `fill` is always a background; text is in the
//! host's [`FOREGROUND`]. It starts at the top left of a `@cell` and in the
//! middle of a `@button`, breaks only where the scene says, and is clipped.
//! A stroke is a border inside its element, above everything in it.

use super::{DrawNode, Ignored, Kind, RectMp, Spatial, layout, parse};
use crate::cell::CellId;
use crate::ontology::{ResolvedCell, ResolvedTransform};
use crate::rdf::{LoadedScene, RdfError, RdfLoader, SceneMetadata, read_source};
use crate::svg::{SvgAttribute, SvgNode};
use std::collections::HashMap;
use std::path::Path;

/// Colour of all text, from Goya's reference host
pub const FOREGROUND: &str = "#ebebf0";
/// Colour behind the scene, from Goya's reference host
pub const BACKGROUND: &str = "#14141c";

/// Size of text without a `text-size`, in points
const TEXT_SIZE: f32 = 16.0;
/// Baseline below the top of a line, and distance between lines, as fractions of
/// the text size. These are typical for a sans-serif font.
const ASCENT: f32 = 0.93;
const LINE_HEIGHT: f32 = 1.17;
/// Width of a stroke without a `stroke-width`, in millipoints
const STROKE_WIDTH: i64 = 1000;

/// Most `@spatial.model` elements in a scene, since each one reads a file.
const MAX_MODELS: usize = 256;
/// Largest model file, in bytes. Goya's limit.
const MAX_MODEL_BYTES: usize = 128 * 1024;

/// Load an `@ontology` scene to fill `screen`. Models are looked up in
/// `directory`, the one the scene came from.
pub(crate) fn load(
    source: &str,
    screen: ResolvedTransform,
    directory: Option<&Path>,
) -> Result<LoadedScene, RdfError> {
    let scene = parse(source).map_err(|e| RdfError::Parser(e.message, e.line))?;
    let frame = layout(&scene, screen.width.into(), screen.height.into());

    let mut painter = Painter {
        origin: (screen.x, screen.y),
        cells: HashMap::new(),
        paint_order: Vec::new(),
    };
    let mut ignored = scene.ignored.clone();
    let mut models = 0;
    // Elements whose children are still being drawn
    let mut open: Vec<usize> = Vec::new();

    for (index, node) in frame.nodes.iter().enumerate() {
        while open.last().copied() != node.parent {
            let Some(done) = open.pop() else { break };
            painter.stroke(&frame.nodes[done]);
        }
        open.push(index);
        painter.element(node);

        let refuse = |message: String| RdfError::Validation(message, node.element.line);
        match &node.element.spatial {
            None => {}
            Some(Spatial::Viewport) => {
                return Err(refuse("RUGID does not support `@spatial.viewport`".into()));
            }
            Some(Spatial::Model { source }) => {
                models += 1;
                if models > MAX_MODELS {
                    return Err(refuse(format!("a scene can hold {MAX_MODELS} models")));
                }
                let model = load_model(source, directory, painter.transform(node.rect))
                    .map_err(|e| refuse(format!("{source}: {e}")))?;
                if model.metadata.background.is_some() {
                    ignored.push(Ignored {
                        what: format!("window fill in {source}"),
                        line: node.element.line,
                    });
                }
                painter.cells.extend(model.cells);
                painter.paint_order.extend(model.paint_order);
            }
        }
    }
    while let Some(done) = open.pop() {
        painter.stroke(&frame.nodes[done]);
    }

    Ok(LoadedScene {
        root: None,
        cells: painter.cells,
        paint_order: painter.paint_order,
        animations: Vec::new(),
        metadata: SceneMetadata {
            title: Some(scene.name),
            dimensions: None,
            background: Some(BACKGROUND.to_string()),
            ignored,
        },
    })
}

/// Load the RDF model `source`, which must be inside `directory`.
fn load_model(
    source: &str,
    directory: Option<&Path>,
    area: ResolvedTransform,
) -> Result<LoadedScene, RdfError> {
    let refuse = |message: &str| RdfError::Io(message.to_string());
    let directory = directory.ok_or_else(|| {
        refuse("models are found relative to the scene's file, and this scene has none")
    })?;
    // `Path::parent` of a bare file name is empty.
    let directory = if directory.as_os_str().is_empty() {
        Path::new(".")
    } else {
        directory
    };
    let directory = directory
        .canonicalize()
        .map_err(|e| refuse(&e.to_string()))?;
    let path = directory
        .join(source)
        .canonicalize()
        .map_err(|e| refuse(&e.to_string()))?;
    if !path.starts_with(&directory) {
        return Err(refuse("a model must be in the scene's directory"));
    }

    let text = read_source(&path)?;
    if text.len() > MAX_MODEL_BYTES {
        return Err(refuse(&format!(
            "a model can be at most {MAX_MODEL_BYTES} bytes"
        )));
    }
    if super::is_ontology(&text) {
        return Err(refuse("a model is written in RDF, not `@ontology`"));
    }
    RdfLoader::new().load_string(&text, area)
}

struct Painter {
    /// Where the scene's top left is, in pixels
    origin: (f32, f32),
    cells: HashMap<CellId, ResolvedCell>,
    paint_order: Vec<CellId>,
}

impl Painter {
    /// Draw everything in an element that belongs below its children.
    fn element(&mut self, node: &DrawNode) {
        let visible = visible(node, node.rect);
        let fill = match node.element.fill {
            Some(fill) => color(fill),
            None => "none".to_string(),
        };
        // The rect stays even when unfilled: it is what gives the cell bounds.
        let background = self.rect(visible, fill);
        let text = self.text(node);

        let drawing = if text.is_empty() {
            background
        } else {
            let area = self.transform(visible);
            SvgNode::Group {
                attributes: vec![],
                transform: None,
                children: vec![
                    background,
                    SvgNode::Clip {
                        x: area.x,
                        y: area.y,
                        width: area.width,
                        height: area.height,
                        children: text,
                    },
                ],
            }
        };
        self.push(visible, drawing);
    }

    /// The visible lines of an element's text.
    fn text(&self, node: &DrawNode) -> Vec<SvgNode> {
        let element = node.element;
        let (text, opacity) = match (&node.text, element.kind) {
            (Some(text), _) => (text, 1.0),
            (None, Kind::Button) => (&element.name, 1.0),
            (None, Kind::Input) => match &element.placeholder {
                Some(placeholder) => (placeholder, 0.5),
                None => return Vec::new(),
            },
            (None, Kind::Cell) => return Vec::new(),
        };
        let size = node.text_size.map_or(TEXT_SIZE, px);
        if size <= 0.0 {
            return Vec::new();
        }

        let area = self.transform(node.rect);
        let shown = self.transform(visible(node, node.rect));
        let line_height = LINE_HEIGHT * size;
        let mut top = area.y;
        if element.kind != Kind::Cell {
            let lines = text.split('\n').count();
            top += (area.height - lines as f32 * line_height) / 2.0;
        }
        let (x, anchor) = match element.kind {
            Kind::Button => (area.x + area.width / 2.0, "middle"),
            Kind::Cell | Kind::Input => (area.x, "start"),
        };

        text.split('\n')
            .enumerate()
            .map(|(i, line)| (top + i as f32 * line_height, line))
            .skip_while(|(top, _)| top + line_height <= shown.y)
            .take_while(|(top, _)| *top < shown.y + shown.height)
            .filter(|(_, line)| shown.width > 0.0 && !line.trim().is_empty())
            .map(|(top, line)| {
                let mut attributes = vec![
                    SvgAttribute::Fill(FOREGROUND.to_string()),
                    SvgAttribute::FontSize(size),
                    SvgAttribute::FontFamily("system-ui, sans-serif".to_string()),
                    SvgAttribute::TextAnchor(anchor.to_string()),
                    SvgAttribute::PreserveSpace,
                ];
                if opacity < 1.0 {
                    attributes.push(SvgAttribute::Opacity(opacity));
                }
                SvgNode::Text {
                    attributes,
                    x,
                    y: top + ASCENT * size,
                    content: line.to_string(),
                }
            })
            .collect()
    }

    /// Draw an element's border, once everything in the element is drawn.
    fn stroke(&mut self, node: &DrawNode) {
        let Some(stroke) = node.element.stroke else {
            return;
        };
        let RectMp {
            x,
            y,
            width,
            height,
        } = node.rect;
        let thickness = node
            .stroke_width
            .unwrap_or(STROKE_WIDTH)
            .min(width.min(height) / 2);
        if thickness <= 0 {
            return;
        }

        let side = |x, y, width, height| {
            let side = RectMp {
                x,
                y,
                width,
                height,
            };
            self.rect(visible(node, side), color(stroke))
        };
        let sides = height - 2 * thickness;
        let drawing = SvgNode::Group {
            attributes: vec![],
            transform: None,
            children: vec![
                side(x, y, width, thickness),
                side(x, y + height - thickness, width, thickness),
                side(x, y + thickness, thickness, sides),
                side(x + width - thickness, y + thickness, thickness, sides),
            ],
        };
        self.push(visible(node, node.rect), drawing);
    }

    fn push(&mut self, bounds: RectMp, drawing: SvgNode) {
        let id = CellId::next();
        let mut cell = ResolvedCell::from_transform(self.transform(bounds));
        cell.drawing = Some(drawing);
        self.cells.insert(id, cell);
        self.paint_order.push(id);
    }

    fn rect(&self, rect: RectMp, fill: String) -> SvgNode {
        let ResolvedTransform {
            x,
            y,
            width,
            height,
            ..
        } = self.transform(rect);
        SvgNode::Rect {
            attributes: vec![SvgAttribute::Fill(fill)],
            x,
            y,
            width,
            height,
        }
    }

    fn transform(&self, rect: RectMp) -> ResolvedTransform {
        ResolvedTransform::new(
            self.origin.0 + px(rect.x),
            self.origin.1 + px(rect.y),
            px(rect.width),
            px(rect.height),
        )
    }
}

/// The part of `rect` that the scrolling elements around `node` let through.
fn visible(node: &DrawNode, rect: RectMp) -> RectMp {
    node.clip.map_or(rect, |clip| rect.intersect(clip))
}

fn px(millipoints: i64) -> f32 {
    (millipoints as f64 / super::MP) as f32
}

fn color(rgb: u32) -> String {
    format!("#{rgb:06x}")
}
