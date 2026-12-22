//! Geometry, matching `goya_lang::layout` to the millipoint.

use super::{Element, Scene, Vec3};
use unicode_segmentation::UnicodeSegmentation;

/// Millipoints in a point.
pub const MP: f64 = 1000.0;

/// A rectangle in millipoints from the top left of the viewport.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Default)]
pub struct RectMp {
    pub x: i64,
    pub y: i64,
    pub width: i64,
    pub height: i64,
}

impl RectMp {
    fn right(self) -> i64 {
        self.x.saturating_add(self.width)
    }

    fn bottom(self) -> i64 {
        self.y.saturating_add(self.height)
    }

    /// The part of this rectangle inside `other`, which may be empty.
    pub fn intersect(self, other: Self) -> Self {
        let (x, y) = (self.x.max(other.x), self.y.max(other.y));
        let right = self.right().min(other.right());
        let bottom = self.bottom().min(other.bottom());
        Self {
            x,
            y,
            width: right.saturating_sub(x).max(0),
            height: bottom.saturating_sub(y).max(0),
        }
    }
}

/// An element with its place in the viewport.
#[derive(Debug, Clone, PartialEq)]
pub struct DrawNode<'a> {
    pub element: &'a Element,
    /// Index of the parent in [`Frame::nodes`]
    pub parent: Option<usize>,
    pub rect: RectMp,
    /// What scrolling ancestors leave visible
    pub clip: Option<RectMp>,
    /// The element's text, with a line break wherever it wraps
    pub text: Option<String>,
    /// Millipoints
    pub text_size: Option<i64>,
    /// Millipoints
    pub stroke_width: Option<i64>,
}

/// A scene laid out in a viewport.
#[derive(Debug, Clone, PartialEq, Default)]
pub struct Frame<'a> {
    /// In drawing order: parents, then their children as written
    pub nodes: Vec<DrawNode<'a>>,
}

/// Lay `scene` out in a viewport of `width` by `height` points.
pub fn layout(scene: &Scene, width: f64, height: f64) -> Frame<'_> {
    let mut frame = Frame::default();
    let viewport = RectMp {
        x: 0,
        y: 0,
        width: to_mp(width * MP),
        height: to_mp(height * MP),
    };
    place(&scene.root, None, viewport, &mut frame);
    frame
}

fn place<'a>(element: &'a Element, parent: Option<usize>, viewport: RectMp, frame: &mut Frame<'a>) {
    let (within, scrolls, clip) = match parent.map(|parent| &frame.nodes[parent]) {
        Some(node) if node.element.scroll => (
            node.rect,
            true,
            Some(
                node.clip
                    .map_or(node.rect, |clip| node.rect.intersect(clip)),
            ),
        ),
        Some(node) => (node.rect, false, node.clip),
        None => (viewport, false, None),
    };
    let rect = resolve_rect(element, within, scrolls);

    let index = frame.nodes.len();
    frame.nodes.push(DrawNode {
        element,
        parent,
        rect,
        clip,
        text: match (&element.text, element.wrap) {
            (Some(text), Some(columns)) => Some(wrap(text, columns as usize)),
            (text, _) => text.clone(),
        },
        text_size: element
            .text_size_p
            .map(|fraction| fraction.max(0.0) * rect.height as f64)
            .or(element.text_size.map(|points| points * MP))
            .map(to_mp),
        stroke_width: element
            .stroke_width_p
            .map(|fraction| fraction.clamp(0.0, 0.5) * rect.width.min(rect.height) as f64)
            .or(element.stroke_width.map(|points| points * MP))
            .map(to_mp),
    });
    for child in &element.children {
        place(child, Some(index), viewport, frame);
    }
}

/// Children stay inside their parent, unless it `scrolls`; then they only stay
/// below and to the right of its origin.
fn resolve_rect(element: &Element, parent: RectMp, scrolls: bool) -> RectMp {
    let limit = if scrolls { f64::INFINITY } else { 1.0 };
    let resolve = |fraction: Option<Vec3>, points: Option<Vec3>| {
        fraction
            .map(|f| {
                (
                    to_mp(f.x.clamp(0.0, limit) * parent.width as f64),
                    to_mp(f.y.clamp(0.0, limit) * parent.height as f64),
                )
            })
            .or(points.map(|p| (to_mp(p.x * MP), to_mp(p.y * MP))))
    };

    let (width, height) =
        resolve(element.extent_p, element.extent).unwrap_or((parent.width, parent.height));
    let (dx, dy) = resolve(element.position_p, element.position).unwrap_or((0, 0));
    let (width, height) = (width.max(0), height.max(0));
    let x = parent.x.saturating_add(dx).max(parent.x);
    let y = parent.y.saturating_add(dy).max(parent.y);
    if scrolls {
        return RectMp {
            x,
            y,
            width,
            height,
        };
    }

    let (x, y) = (x.min(parent.right()), y.min(parent.bottom()));
    RectMp {
        x,
        y,
        width: width.min(parent.right().saturating_sub(x)).max(0),
        height: height.min(parent.bottom().saturating_sub(y)).max(0),
    }
}

/// Truncates towards zero, and saturates.
fn to_mp(value: f64) -> i64 {
    value as i64
}

/// Break `text` into lines of at most `columns` characters: at spaces if
/// possible, and inside a word only if it does not fit on a line of its own.
fn wrap(text: &str, columns: usize) -> String {
    let columns = columns.max(1);
    let mut out = String::with_capacity(text.len());
    for (i, line) in text.split('\n').enumerate() {
        if i > 0 {
            out.push('\n');
        }
        let mut used = 0;
        for word in line.split(' ').filter(|word| !word.is_empty()) {
            let width = word.graphemes(true).count();
            if used > 0 && used + 1 + width <= columns {
                out.push(' ');
                used += 1;
            } else if used > 0 {
                out.push('\n');
                used = 0;
            }
            let mut start = 0;
            for (i, (at, _)) in word.grapheme_indices(true).enumerate().skip(1) {
                if i % columns == 0 {
                    out.push_str(&word[start..at]);
                    out.push('\n');
                    start = at;
                }
            }
            out.push_str(&word[start..]);
            used += (width - 1) % columns + 1;
        }
    }
    out
}
