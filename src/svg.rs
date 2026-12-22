use std::borrow::Cow;
use std::fmt;

/// Escape text for use as XML content or inside a quoted attribute.
///
/// Characters XML 1.0 cannot represent at all, such as NUL, become U+FFFD.
pub fn escape_xml(text: &str) -> Cow<'_, str> {
    let is_illegal = |c: char| matches!(c, '\0'..='\u{8}' | '\u{b}' | '\u{c}' | '\u{e}'..='\u{1f}' | '\u{fffe}' | '\u{ffff}');
    if !text.contains(|c| matches!(c, '&' | '<' | '>' | '"' | '\'') || is_illegal(c)) {
        return Cow::Borrowed(text);
    }

    let mut escaped = String::with_capacity(text.len() + 16);
    for c in text.chars() {
        match c {
            '&' => escaped.push_str("&amp;"),
            '<' => escaped.push_str("&lt;"),
            '>' => escaped.push_str("&gt;"),
            '"' => escaped.push_str("&quot;"),
            '\'' => escaped.push_str("&apos;"),
            c if is_illegal(c) => escaped.push('\u{fffd}'),
            c => escaped.push(c),
        }
    }
    Cow::Owned(escaped)
}

/// Reverse [`escape_xml`], for backends that read the generated SVG back.
pub fn unescape_xml(text: &str) -> String {
    // `&amp;` last, or `&amp;lt;` would be unescaped twice.
    text.replace("&lt;", "<")
        .replace("&gt;", ">")
        .replace("&quot;", "\"")
        .replace("&apos;", "'")
        .replace("&amp;", "&")
}

#[derive(Debug, Clone, PartialEq)]
pub enum SvgAttribute {
    Fill(String),
    Stroke(String),
    Opacity(f32),
    Transform(String),
    /// Font size in pixels (resolved from relative sizing)
    FontSize(f32),
    /// Font family
    FontFamily(String),
    /// Font weight (100-900 or "bold", "normal")
    FontWeight(String),
    /// Text anchor for horizontal alignment: "start", "middle", "end"
    TextAnchor(String),
    /// Dominant baseline for vertical alignment: "auto", "middle", "hanging", "text-top"
    DominantBaseline(String),
    /// Letter spacing
    LetterSpacing(f32),
    /// Filter ID reference (e.g., "url(#goo)")
    Filter(String),
    /// Horizontal and vertical corner radii of a rect, in pixels
    CornerRadius(f32, f32),
    /// Keep runs of spaces in text
    PreserveSpace,
}

impl fmt::Display for SvgAttribute {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        match self {
            SvgAttribute::Fill(val) => write!(f, "fill=\"{}\"", escape_xml(val)),
            SvgAttribute::Stroke(val) => write!(f, "stroke=\"{}\"", escape_xml(val)),
            SvgAttribute::Opacity(val) => write!(f, "opacity=\"{}\"", val),
            SvgAttribute::Transform(val) => write!(f, "transform=\"{}\"", escape_xml(val)),
            SvgAttribute::FontSize(val) => write!(f, "font-size=\"{:.1}px\"", val),
            SvgAttribute::FontFamily(val) => write!(f, "font-family=\"{}\"", escape_xml(val)),
            SvgAttribute::FontWeight(val) => write!(f, "font-weight=\"{}\"", escape_xml(val)),
            SvgAttribute::TextAnchor(val) => write!(f, "text-anchor=\"{}\"", escape_xml(val)),
            SvgAttribute::DominantBaseline(val) => {
                write!(f, "dominant-baseline=\"{}\"", escape_xml(val))
            }
            SvgAttribute::LetterSpacing(val) => write!(f, "letter-spacing=\"{:.2}px\"", val),
            SvgAttribute::Filter(val) => write!(f, "filter=\"{}\"", escape_xml(val)),
            SvgAttribute::PreserveSpace => write!(f, "xml:space=\"preserve\""),
            SvgAttribute::CornerRadius(rx, ry) => write!(f, "rx=\"{}\" ry=\"{}\"", rx, ry),
        }
    }
}

/// Transform for ontological coordinate space composition
#[derive(Debug, Clone, PartialEq)]
pub struct SvgTransform {
    pub translate: (f32, f32),
    pub scale: (f32, f32),
    pub rotate: f32,
}

impl Default for SvgTransform {
    fn default() -> Self {
        Self {
            translate: (0.0, 0.0),
            scale: (1.0, 1.0),
            rotate: 0.0,
        }
    }
}

impl SvgTransform {
    pub fn new(x: f32, y: f32) -> Self {
        Self {
            translate: (x, y),
            ..Default::default()
        }
    }

    pub fn with_scale(mut self, sx: f32, sy: f32) -> Self {
        self.scale = (sx, sy);
        self
    }

    pub fn with_rotation(mut self, degrees: f32) -> Self {
        self.rotate = degrees;
        self
    }

    /// Generate SVG transform attribute value
    pub fn to_svg_string(&self) -> String {
        let mut parts = Vec::new();

        if self.translate != (0.0, 0.0) {
            parts.push(format!(
                "translate({:.2}, {:.2})",
                self.translate.0, self.translate.1
            ));
        }

        if self.scale != (1.0, 1.0) {
            parts.push(format!("scale({:.4}, {:.4})", self.scale.0, self.scale.1));
        }

        if self.rotate != 0.0 {
            parts.push(format!("rotate({:.2})", self.rotate));
        }

        parts.join(" ")
    }
}

#[derive(Debug, Clone, PartialEq)]
pub enum SvgNode {
    Group {
        attributes: Vec<SvgAttribute>,
        children: Vec<SvgNode>,
        /// Ontological transform - establishes local coordinate space
        transform: Option<SvgTransform>,
    },
    Rect {
        attributes: Vec<SvgAttribute>,
        x: f32,
        y: f32,
        width: f32,
        height: f32,
    },
    /// SVG path element for morphed shapes
    Path {
        attributes: Vec<SvgAttribute>,
        /// SVG path data string (e.g., "M 0 0 L 100 0 L 100 100 Z")
        d: String,
    },
    Text {
        attributes: Vec<SvgAttribute>,
        x: f32,
        y: f32,
        content: String,
    },
    /// Shows only what falls inside a rectangle. Coordinates are not affected.
    Clip {
        x: f32,
        y: f32,
        width: f32,
        height: f32,
        children: Vec<SvgNode>,
    },
    /// Raw SVG markup (for pre-rendered content like 3D objects).
    /// Emitted verbatim: never build one from untrusted text without
    /// [`escape_xml`].
    RawSvg(String),
    // Add more primitives as needed
}

impl SvgNode {
    /// Set an attribute, replacing any existing attribute of the same kind
    /// (e.g. a second `Opacity` replaces the first rather than duplicating
    /// it in the emitted SVG).
    pub fn add_attribute(&mut self, attr: SvgAttribute) {
        let attributes = match self {
            SvgNode::Group { attributes, .. } => attributes,
            SvgNode::Rect { attributes, .. } => attributes,
            SvgNode::Path { attributes, .. } => attributes,
            SvgNode::Text { attributes, .. } => attributes,
            SvgNode::Clip { .. } | SvgNode::RawSvg(_) => return, // These have no attributes
        };
        let incoming = std::mem::discriminant(&attr);
        attributes.retain(|existing| std::mem::discriminant(existing) != incoming);
        attributes.push(attr);
    }

    pub fn set_fill(&mut self, color: String) {
        let attributes = match self {
            SvgNode::Group { attributes, .. } => attributes,
            SvgNode::Rect { attributes, .. } => attributes,
            SvgNode::Path { attributes, .. } => attributes,
            SvgNode::Text { attributes, .. } => attributes,
            SvgNode::Clip { .. } | SvgNode::RawSvg(_) => return, // These have no attributes
        };
        attributes.retain(|attr| !matches!(attr, SvgAttribute::Fill(_)));
        attributes.push(SvgAttribute::Fill(color));
    }
}

impl fmt::Display for SvgNode {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        match self {
            SvgNode::Group {
                attributes,
                children,
                transform,
            } => {
                write!(f, "<g")?;
                // Emit ontological transform if present
                if let Some(xform) = transform {
                    let xform_str = xform.to_svg_string();
                    if !xform_str.is_empty() {
                        write!(f, " transform=\"{}\"", xform_str)?;
                    }
                }
                for attr in attributes {
                    write!(f, " {}", attr)?;
                }
                write!(f, ">")?;
                for child in children {
                    write!(f, "{}", child)?;
                }
                write!(f, "</g>")
            }
            SvgNode::Rect {
                attributes,
                x,
                y,
                width,
                height,
            } => {
                write!(
                    f,
                    "<rect x=\"{}\" y=\"{}\" width=\"{}\" height=\"{}\"",
                    x, y, width, height
                )?;
                for attr in attributes {
                    write!(f, " {}", attr)?;
                }
                write!(f, " />")
            }
            SvgNode::Path { attributes, d } => {
                write!(f, "<path d=\"{}\"", escape_xml(d))?;
                for attr in attributes {
                    write!(f, " {}", attr)?;
                }
                write!(f, " />")
            }
            SvgNode::Text {
                attributes,
                x,
                y,
                content,
            } => {
                write!(f, "<text x=\"{}\" y=\"{}\"", x, y)?;
                for attr in attributes {
                    write!(f, " {}", attr)?;
                }
                write!(f, ">{}</text>", escape_xml(content))
            }
            SvgNode::Clip {
                x,
                y,
                width,
                height,
                children,
            } => {
                write!(
                    f,
                    "<svg x=\"{x}\" y=\"{y}\" width=\"{width}\" height=\"{height}\" \
                     viewBox=\"{x} {y} {width} {height}\">"
                )?;
                for child in children {
                    write!(f, "{child}")?;
                }
                write!(f, "</svg>")
            }
            SvgNode::RawSvg(svg) => {
                // Output raw SVG as-is
                write!(f, "{}", svg)
            }
        }
    }
}

/// Parse RGB color from string format (supports "rgb(r,g,b)" and "#RRGGBB")
/// Returns (r, g, b) as floats in 0.0-1.0 range, or None if parsing fails
pub fn parse_rgb_color(color: &str) -> Option<(f32, f32, f32)> {
    let color = color.trim();

    // Parse rgb(r,g,b) format
    if color.starts_with("rgb(") && color.ends_with(")") {
        let inner = &color[4..color.len() - 1];
        let parts: Vec<&str> = inner.split(',').collect();
        if parts.len() == 3
            && let (Ok(r), Ok(g), Ok(b)) = (
                parts[0].trim().parse::<u8>(),
                parts[1].trim().parse::<u8>(),
                parts[2].trim().parse::<u8>(),
            )
        {
            return Some((r as f32 / 255.0, g as f32 / 255.0, b as f32 / 255.0));
        }
    }

    // Parse #RRGGBB format. The hex check also keeps the slicing on character
    // boundaries.
    if let Some(hex) = color.strip_prefix('#')
        && hex.len() == 6
        && hex.bytes().all(|b| b.is_ascii_hexdigit())
    {
        let channel = |i: usize| Some(u8::from_str_radix(&hex[i..i + 2], 16).ok()? as f32 / 255.0);
        return Some((channel(0)?, channel(2)?, channel(4)?));
    }

    None
}

/// Convert RGB floats (0.0-1.0) to "rgb(r,g,b)" string
pub fn rgb_to_string(r: f32, g: f32, b: f32) -> String {
    let r = (r.clamp(0.0, 1.0) * 255.0) as u8;
    let g = (g.clamp(0.0, 1.0) * 255.0) as u8;
    let b = (b.clamp(0.0, 1.0) * 255.0) as u8;
    format!("rgb({},{},{})", r, g, b)
}

/// Convert a NormalizedPath from morphism to SVG path data string
pub fn path_to_svg_d(points: &[(f32, f32)], closed: bool) -> String {
    if points.is_empty() {
        return String::new();
    }

    let mut d = String::new();

    // Start with moveto
    d.push_str(&format!("M {:.2} {:.2}", points[0].0, points[0].1));

    // Add lineto commands for remaining points
    for point in &points[1..] {
        d.push_str(&format!(" L {:.2} {:.2}", point.0, point.1));
    }

    // Close path if needed
    if closed {
        d.push_str(" Z");
    }

    d
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn test_escaping_round_trips() {
        for text in [
            "plain",
            "a & b",
            "<b>\"q\" 'q'</b>",
            "&lt;",
            "&amp;lt;",
            "é🏠",
        ] {
            let escaped = escape_xml(text);
            assert!(!escaped.contains(['<', '>', '"', '\'']), "{escaped}");
            assert_eq!(unescape_xml(&escaped), text);
        }
    }

    #[test]
    fn test_svg_generation() {
        let rect = SvgNode::Rect {
            attributes: vec![SvgAttribute::Fill("red".into()), SvgAttribute::Opacity(0.5)],
            x: 0.0,
            y: 0.0,
            width: 100.0,
            height: 100.0,
        };

        let output = rect.to_string();
        assert!(output.contains("<rect"));
        assert!(output.contains("fill=\"red\""));
        assert!(output.contains("opacity=\"0.5\""));
    }
}
