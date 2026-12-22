//! RDF to Ontology Converter
//!
//! Converts parsed RDF AST into the RUGID OntologicalNode tree.

use super::RdfError;
use super::ast::{AttributeValue, ElementClass, RdfDocument, RdfNode};
use super::parser::{excerpt, parse_finite};
use crate::cell::CellId;
use crate::ontology::{
    OntologicalNode, RelativeSize, RelativeText, StackDirection, TextAlign, TextBaseline,
};
use std::collections::HashMap;

pub struct RdfConverter {
    /// Track generated IDs for parent lookups
    id_map: HashMap<String, CellId>,
}

impl RdfConverter {
    pub fn new() -> Self {
        Self {
            id_map: HashMap::new(),
        }
    }

    pub fn convert(&self, doc: RdfDocument) -> Result<OntologicalNode, RdfError> {
        let root = join_roots(doc.roots)?;
        let mut converter = RdfConverter::new();
        converter.convert_node(&root, None)
    }

    fn convert_node(
        &mut self,
        node: &RdfNode,
        parent_name: Option<&str>,
    ) -> Result<OntologicalNode, RdfError> {
        match node.element {
            ElementClass::Window => self.convert_window(node),
            ElementClass::Pane => self.convert_pane(node, parent_name),
            ElementClass::Widget => self.convert_widget(node, parent_name),
            ElementClass::Text => self.convert_text(node, parent_name),
            ElementClass::Shape3D => self.convert_shape3d(node, parent_name),
        }
    }

    fn convert_window(&mut self, node: &RdfNode) -> Result<OntologicalNode, RdfError> {
        let title = node.get_str("title").unwrap_or("Untitled");

        // Get stack direction
        let stack_dir = self.parse_stack_direction(node);

        let mut window = OntologicalNode::window(title, stack_dir);

        // Store ID for children to reference
        self.id_map.insert(title.to_string(), CellId::next());

        // Convert children
        for child in &node.children {
            let child_node = self.convert_node(child, Some(title))?;
            window = window.child(child_node);
        }

        Ok(window)
    }

    fn convert_pane(
        &mut self,
        node: &RdfNode,
        default_parent: Option<&str>,
    ) -> Result<OntologicalNode, RdfError> {
        let id = node.get_str("id").unwrap_or("unnamed_pane");
        let parent = node.get_str("parent").or(default_parent).unwrap_or("root");
        let stack_dir = self.parse_stack_direction(node);

        // Parse geometry
        let (extent_p, extent_s) = parse_extents(node)?;

        let mut pane = OntologicalNode::pane(id, parent, stack_dir, extent_p, extent_s);

        // Apply origin if specified
        if let Some((ox, oy)) = point(node, "origin")? {
            pane.local_space.origin_s = ox;
            pane.local_space.origin_p = oy;
            pane.position_mode = crate::ontology::PositionMode::Absolute;
        }

        // Store ID
        self.id_map.insert(id.to_string(), CellId::next());

        // Apply fill color via a background widget
        if let Some(fill) = color(node, "fill")? {
            let bg_id = CellId::next();
            let mut bg = OntologicalNode::widget(
                bg_id,
                id,
                RelativeSize::Percent(1.0),
                RelativeSize::Percent(1.0),
            );
            bg.local_space.fill = Some(fill.to_string());
            bg.position_mode = crate::ontology::PositionMode::Absolute;
            pane = pane.child(bg);
        }

        // Convert children
        for child in &node.children {
            let child_node = self.convert_node(child, Some(id))?;
            pane = pane.child(child_node);
        }

        Ok(pane)
    }

    fn convert_widget(
        &mut self,
        node: &RdfNode,
        default_parent: Option<&str>,
    ) -> Result<OntologicalNode, RdfError> {
        let id = node.get_str("id").unwrap_or("unnamed_widget");
        let parent = node.get_str("parent").or(default_parent).unwrap_or("root");

        // Generate cell ID
        let cell_id = CellId::next();
        self.id_map.insert(id.to_string(), cell_id);

        // Parse geometry
        let (extent_p, extent_s) = parse_extents(node)?;

        let mut widget = OntologicalNode::widget(cell_id, parent, extent_p, extent_s);

        // Apply origin if specified (for absolute positioning)
        if let Some((ox, oy)) = point(node, "origin")? {
            widget.local_space.origin_s = ox;
            widget.local_space.origin_p = oy;
            widget.position_mode = crate::ontology::PositionMode::Absolute;
        }

        // Apply fill color
        if let Some(fill) = color(node, "fill")? {
            widget.local_space.fill = Some(fill.to_string());
        }

        // Apply shape
        if let Some(shape_str) = node.get_str("shape") {
            widget.local_space.shape = parse_shape(node, shape_str)?;
        }

        // Apply corner radius
        if let Some(radius) = number(node, "radius")? {
            widget.local_space.shape =
                Some(crate::morphism::ShapeType::RoundedRectangle { radius });
        }

        // Apply opacity
        if let Some(opacity) = number(node, "opacity")? {
            widget.local_space.opacity = opacity;
        }

        // Convert children (typically text content)
        for child in &node.children {
            let child_node = self.convert_node(child, Some(id))?;
            widget = widget.child(child_node);
        }

        Ok(widget)
    }

    fn convert_text(
        &mut self,
        node: &RdfNode,
        default_parent: Option<&str>,
    ) -> Result<OntologicalNode, RdfError> {
        let parent = node.get_str("parent").or(default_parent).unwrap_or("root");
        let cell_id = CellId::next();

        // Build RelativeText
        // The book documents `content`, the design guide `value`; accept both.
        let content = node
            .get_str("value")
            .or_else(|| node.get_str("content"))
            .unwrap_or("");
        let mut text = RelativeText::new(content);

        // Font size (as percentage of parent height)
        if let Some(size) = number(node, "size")? {
            text = text.size(size);
        }

        // Font family
        if let Some(font) = node.get_str("font") {
            text = text.font(font);
        }

        // Color
        if let Some(value) = color(node, "color")? {
            text = text.color(value);
        }

        // Weight
        if let Some(weight) = node.get_str("weight") {
            if weight.eq_ignore_ascii_case("bold") {
                text = text.bold();
            } else {
                text = text.weight(weight);
            }
        }

        // Alignment
        if let Some(align) = node.get_str("align") {
            let (h_align, v_align) = self.parse_alignment(align, node.get_str("baseline"));
            text = text.align(h_align, v_align);
        }

        // Create text content node
        // Text typically fills its parent
        let (extent_p, extent_s) = parse_extents(node)?;

        Ok(OntologicalNode::text_content(
            cell_id, parent, text, extent_p, extent_s,
        ))
    }

    fn convert_shape3d(
        &mut self,
        node: &RdfNode,
        default_parent: Option<&str>,
    ) -> Result<OntologicalNode, RdfError> {
        let id = node.get_str("id").unwrap_or("unnamed_shape");
        let parent = node.get_str("parent").or(default_parent).unwrap_or("root");
        let cell_id = CellId::next();

        self.id_map.insert(id.to_string(), cell_id);

        // Parse shape type
        let shape_type = node
            .get_str("type")
            .map(|name| parse_3d_shape_type(node, name))
            .transpose()?
            .unwrap_or(crate::shapes3d::ShapeType::Cube);

        // Parse size
        let size = number(node, "size")?.unwrap_or(0.2);

        // Parse opacity
        let opacity = number(node, "opacity")?.unwrap_or(1.0);

        // Parse rotation speeds
        let rot_x = parse_rotation_speed(node, "rotatex")?;
        let rot_y = parse_rotation_speed(node, "rotatey")?;
        let rot_z = parse_rotation_speed(node, "rotatez")?;

        // Create the shape node
        let (extent_p, extent_s) = parse_extents(node)?;

        let mut shape_node = OntologicalNode::shape3d_rotating(
            cell_id, parent, shape_type, extent_p, extent_s, size, rot_x, rot_y, rot_z,
        );

        // Set opacity
        shape_node.local_space.opacity = opacity;

        // Unlike a pane's, a shape's origin is its center, as in Goya.
        if let Some((ox, oy)) = point(node, "origin")? {
            let half = |extent: &RelativeSize| match extent {
                RelativeSize::Percent(fraction) => fraction / 2.0,
                RelativeSize::Flex(_) | RelativeSize::Aspect(_) => 0.5,
            };
            shape_node.local_space.origin_s = ox - half(&shape_node.local_space.extent_s);
            shape_node.local_space.origin_p = oy - half(&shape_node.local_space.extent_p);
            shape_node.position_mode = crate::ontology::PositionMode::Absolute;
        }

        // Handle orbit animation
        if let Some(AttributeValue::Object(orbit_params)) = node.attributes.get("orbit") {
            let radius = orbit_params.get("radius").copied().unwrap_or(0.1);
            let speed = orbit_params.get("speed").copied().unwrap_or(0.01);
            // `axis` is not a number, so it is missing from `orbit_params`.
            let inline_axis = node.get_str("orbit").and_then(|orbit| {
                orbit
                    .split(',')
                    .filter_map(|pair| pair.split_once(':'))
                    .find(|(key, _)| key.trim() == "axis")
                    .map(|(_, axis)| axis.trim())
            });
            let axis_str = node.get_str("orbit_axis").or(inline_axis).unwrap_or("y");
            let axis = match axis_str {
                "x" => crate::motion3d::OrbitAxis::X,
                "z" => crate::motion3d::OrbitAxis::Z,
                _ => crate::motion3d::OrbitAxis::Y,
            };
            // RDF gives orbit speed in radians per frame; the engine uses degrees.
            shape_node = shape_node.with_orbit(radius, speed.to_degrees(), axis);
        }

        Ok(shape_node)
    }

    // Helper methods

    fn parse_stack_direction(&self, node: &RdfNode) -> StackDirection {
        match node.get_str("stack") {
            Some("s") | Some("secondary") | Some("horizontal") => StackDirection::Secondary,
            _ => StackDirection::Primary,
        }
    }

    fn parse_alignment(&self, align: &str, baseline: Option<&str>) -> (TextAlign, TextBaseline) {
        let h_align = match align.to_lowercase().as_str() {
            "start" | "left" => TextAlign::Start,
            "center" | "middle" => TextAlign::Center,
            "end" | "right" => TextAlign::End,
            _ => TextAlign::Start,
        };

        let v_align = match baseline.unwrap_or("middle").to_lowercase().as_str() {
            "top" | "hanging" => TextBaseline::Top,
            "middle" | "central" => TextBaseline::Middle,
            "bottom" | "text-bottom" => TextBaseline::Bottom,
            _ => TextBaseline::Middle,
        };

        (h_align, v_align)
    }
}

fn invalid(node: &RdfNode, key: &str, expected: &str) -> RdfError {
    let found = node.get_str(key).unwrap_or("an animation");
    RdfError::Validation(
        format!("`{key}` expects {expected}, found `{}`", excerpt(found)),
        node.line,
    )
}

/// A numeric attribute. Absent and animated values are `None`; anything else
/// that is not a number is an error rather than a silent default.
fn number(node: &RdfNode, key: &str) -> Result<Option<f32>, RdfError> {
    match node.attributes.get(key) {
        None | Some(AttributeValue::Animation(_)) => Ok(None),
        Some(AttributeValue::Float(value)) => Ok(Some(*value)),
        Some(_) => Err(invalid(node, key, "a number")),
    }
}

/// An `x,y` attribute, with the same rules as [`number`].
fn point(node: &RdfNode, key: &str) -> Result<Option<(f32, f32)>, RdfError> {
    match node.attributes.get(key) {
        None | Some(AttributeValue::Animation(_)) => Ok(None),
        Some(AttributeValue::Point2D(x, y)) => Ok(Some((*x, *y))),
        Some(_) => Err(invalid(node, key, "two numbers")),
    }
}

/// A colour: a name, `#hex`, or a function such as `rgb(0,122,204)`.
///
/// SVG paint also accepts `url(…)`, which would let a scene file make every
/// viewer of the output fetch an address of its choosing.
fn color<'a>(node: &'a RdfNode, key: &str) -> Result<Option<&'a str>, RdfError> {
    let Some(value) = node.get_str(key) else {
        return Ok(None);
    };
    let allowed = |c: char| c.is_ascii_alphanumeric() || "#(),.% -+/".contains(c);
    if value.is_empty() || !value.chars().all(allowed) || value.to_lowercase().contains("url") {
        return Err(invalid(node, key, "a colour"));
    }
    Ok(Some(value))
}

/// One axis of an extent: a fraction of the parent, or `flex`.
fn parse_extent(raw: &str) -> Option<RelativeSize> {
    if raw.trim().eq_ignore_ascii_case("flex") {
        return Some(RelativeSize::Flex(1.0));
    }
    parse_finite(raw).map(RelativeSize::Percent)
}

/// Resolve `extent[w,h]`, `extent[flex]`, `extent_s[w]` and `extent_p[h]` to
/// (primary, secondary) = (height, width). `extent` wins if both are given.
/// Scenes may be written flat, with each element naming its `parent`. Move every
/// root that names an element in the first one to where it belongs.
fn join_roots(roots: Vec<RdfNode>) -> Result<RdfNode, RdfError> {
    let mut roots = roots.into_iter();
    let mut first = roots
        .next()
        .ok_or_else(|| RdfError::Conversion("No root elements found".to_string()))?;
    if roots.len() == 0 {
        return Ok(first);
    }

    // The child indices that lead to each named element
    let mut paths = HashMap::new();
    record_paths(&first, &mut Vec::new(), &mut paths);
    for node in roots {
        let parent = node.get_str("parent").and_then(|name| paths.get(name));
        let Some(path) = parent.filter(|_| node.element != ElementClass::Window) else {
            log::warn!(
                "RDF: line {} is not part of the first window, so it is not used",
                node.line
            );
            continue;
        };
        if path.len() + 1 >= super::MAX_DEPTH {
            return Err(RdfError::Validation(
                format!("elements are nested more than {} deep", super::MAX_DEPTH),
                node.line,
            ));
        }

        let mut path = path.clone();
        let parent = path.iter().fold(&mut first, |at, i| &mut at.children[*i]);
        path.push(parent.children.len());
        record_paths(&node, &mut path, &mut paths);
        parent.children.push(node);
    }
    Ok(first)
}

fn record_paths(node: &RdfNode, path: &mut Vec<usize>, paths: &mut HashMap<String, Vec<usize>>) {
    let key = match node.element {
        ElementClass::Window => "title",
        _ => "id",
    };
    if let Some(name) = node.get_str(key) {
        paths
            .entry(name.to_string())
            .or_insert_with(|| path.clone());
    }
    for (i, child) in node.children.iter().enumerate() {
        path.push(i);
        record_paths(child, path, paths);
        path.pop();
    }
}

fn parse_extents(node: &RdfNode) -> Result<(RelativeSize, RelativeSize), RdfError> {
    let axis = |key: &str| match node.attributes.get(key) {
        None | Some(AttributeValue::Animation(_)) => Ok(RelativeSize::Percent(1.0)),
        Some(_) => node
            .get_str(key)
            .and_then(parse_extent)
            .ok_or_else(|| invalid(node, key, "a number or `flex`")),
    };

    match node.attributes.get("extent") {
        None | Some(AttributeValue::Animation(_)) => Ok((axis("extent_p")?, axis("extent_s")?)),
        Some(AttributeValue::Flex) => Ok((RelativeSize::Flex(1.0), RelativeSize::Flex(1.0))),
        Some(_) => node
            .get_str("extent")
            .and_then(|raw| raw.split_once(','))
            .and_then(|(width, height)| Some((parse_extent(height)?, parse_extent(width)?)))
            .ok_or_else(|| invalid(node, "extent", "`width,height`, each a number or `flex`")),
    }
}

fn parse_shape(node: &RdfNode, name: &str) -> Result<Option<crate::morphism::ShapeType>, RdfError> {
    use crate::morphism::ShapeType;
    match name.to_lowercase().as_str() {
        "circle" => Ok(Some(ShapeType::Circle)),
        "rounded" => Ok(Some(ShapeType::RoundedRectangle { radius: 0.1 })),
        "rectangle" | "rect" => Ok(None), // Default
        _ => Err(invalid(node, "shape", "circle, rounded or rectangle")),
    }
}

fn parse_3d_shape_type(node: &RdfNode, name: &str) -> Result<crate::shapes3d::ShapeType, RdfError> {
    use crate::shapes3d::ShapeType;
    Ok(match name.to_lowercase().as_str() {
        "cube" => ShapeType::Cube,
        "pyramid" => ShapeType::Pyramid,
        "tetrahedron" => ShapeType::Tetrahedron,
        "octahedron" => ShapeType::Octahedron,
        "torus" => ShapeType::Torus,
        "f1car" | "f1" => ShapeType::F1Car,
        "jabulani" | "ball" => ShapeType::Jabulani,
        "mercedes" | "w14" => ShapeType::MercedesW14,
        "cornellbox" | "cornell" => ShapeType::CornellBox,
        "sphere" => ShapeType::Sphere,
        // Approximated until these solids have geometry of their own.
        "icosahedron" | "dodecahedron" => ShapeType::Jabulani,
        _ => {
            return Err(invalid(
                node,
                "type",
                "cube, pyramid, tetrahedron, octahedron, icosahedron, dodecahedron, torus, \
                 sphere, jabulani, cornellbox, f1car or mercedes",
            ));
        }
    })
}

fn parse_rotation_speed(node: &RdfNode, key: &str) -> Result<f32, RdfError> {
    match node.attributes.get(key) {
        // For continuous rotation, use the 'to' value as speed
        Some(AttributeValue::Animation(anim)) => Ok(anim.to.first().copied().unwrap_or(0.0)),
        _ => Ok(number(node, key)?.unwrap_or(0.0)),
    }
}

impl Default for RdfConverter {
    fn default() -> Self {
        Self::new()
    }
}

#[cfg(test)]
mod tests {
    use super::super::{Lexer, Parser};
    use super::*;

    fn parse_and_convert(input: &str) -> Result<OntologicalNode, RdfError> {
        let lexer = Lexer::new(input);
        let tokens: Vec<_> = lexer.collect();
        let mut parser = Parser::new(tokens);
        let doc = parser.parse()?;
        let converter = RdfConverter::new();
        converter.convert(doc)
    }

    #[test]
    fn test_window_conversion() {
        let rdf = "window:::title[Test App]::sdims[100,100]";
        let result = parse_and_convert(rdf);
        assert!(result.is_ok());
    }

    #[test]
    fn test_nested_conversion() {
        let rdf = r#"
window:::title[App]::sdims[100,100]
	pane:::id[main]::parent[App]::extent[1.0,1.0]::stack[p]
		widget:::id[btn]::parent[main]::extent[0.1,0.05]::fill[#007acc]
"#;
        let result = parse_and_convert(rdf);
        assert!(result.is_ok(), "Conversion failed: {:?}", result.err());

        let root = result.unwrap();
        assert!(!root.children.is_empty(), "Window should have children");
    }
}
