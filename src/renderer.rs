use crate::cell::{CellId, Rotation3DState};
use crate::svg::{SvgAttribute, SvgNode};
use crate::temporal::DeltaFrame;
use std::collections::HashMap;

pub struct Renderer {
    // In a real system, this would hold references to DOM nodes or a virtual DOM.
    // Here we store the state of each cell as an SvgNode.
    pub cell_states: HashMap<CellId, SvgNode>,
    render_order: Vec<CellId>,
    // Parent-child relationships for containment enforcement
    parent_map: HashMap<CellId, CellId>,
    // Initial bounds (x, y, width, height) for each cell
    initial_bounds: HashMap<CellId, (f32, f32, f32, f32)>,
    // 3D shape metadata: (shape_type, size, center_x, center_y)
    shape_metadata: HashMap<CellId, (crate::shapes3d::ShapeType, f32, f32, f32)>,
    // 3D rotation states (mutable state for automatic updates)
    rotation_states: HashMap<CellId, Rotation3DState>,
    // 3D translation states
    translation_states: HashMap<CellId, crate::motion3d::Translation3DState>,
    // 3D orbit states
    orbit_states: HashMap<CellId, crate::motion3d::Orbit3DState>,
    // Light sources in the scene
    lights: Vec<crate::physics::light::LightSource>,
    // Post-processing stack
    pub post_process: crate::filters::FilterStack,
    // Canvas size in pixels
    viewport: (f32, f32),
    // Painted across the whole canvas, beneath every cell
    background: Option<String>,
}

struct SceneObject {
    id: CellId,
    shape_type: crate::shapes3d::ShapeType,
    size: f32,
    center_x: f32,
    center_y: f32,
    position: crate::geometry3d::Point3D,
    rotation: crate::geometry3d::Rotation3D,
    opacity: f32,
    component_angle: f32,
}

impl Default for Renderer {
    fn default() -> Self {
        Self::new()
    }
}

impl Renderer {
    pub fn new() -> Self {
        Self {
            cell_states: HashMap::new(),
            render_order: Vec::new(),
            parent_map: HashMap::new(),
            initial_bounds: HashMap::new(),
            shape_metadata: HashMap::new(),
            rotation_states: HashMap::new(),
            translation_states: HashMap::new(),
            orbit_states: HashMap::new(),
            lights: Vec::new(),
            post_process: crate::filters::FilterStack::default(),
            viewport: (800.0, 600.0),
            background: None,
        }
    }

    /// Set the canvas size in pixels. Sizes that are not positive and finite,
    /// such as those of a minimised window, are ignored.
    pub fn set_viewport(&mut self, width: f32, height: f32) {
        if width > 0.0 && height > 0.0 && width.is_finite() && height.is_finite() {
            self.viewport = (width, height);
        }
    }

    /// Set the color painted beneath every cell, or `None` for transparent.
    pub fn set_background(&mut self, color: Option<String>) {
        self.background = color;
    }

    /// Remove every cell. Lights, filters and the viewport are kept.
    pub fn clear_cells(&mut self) {
        self.cell_states.clear();
        self.render_order.clear();
        self.parent_map.clear();
        self.initial_bounds.clear();
        self.shape_metadata.clear();
        self.rotation_states.clear();
        self.translation_states.clear();
        self.orbit_states.clear();
    }

    pub fn register_cell(&mut self, id: CellId, parent: Option<CellId>, initial_node: SvgNode) {
        // Extract and store initial bounds
        let bounds = match &initial_node {
            SvgNode::Rect {
                x,
                y,
                width,
                height,
                ..
            } => (*x, *y, *width, *height),
            SvgNode::Group { children, .. } => {
                // For groups, use the first rect as bounds (usually the background)
                if let Some(SvgNode::Rect {
                    x,
                    y,
                    width,
                    height,
                    ..
                }) = children.first()
                {
                    (*x, *y, *width, *height)
                } else {
                    (0.0, 0.0, 0.0, 0.0)
                }
            }
            _ => (0.0, 0.0, 0.0, 0.0),
        };

        self.initial_bounds.insert(id, bounds);

        // Store parent relationship
        if let Some(parent_id) = parent {
            self.parent_map.insert(id, parent_id);
        }

        self.cell_states.insert(id, initial_node);
        self.render_order.push(id);
    }

    pub fn update_color(&mut self, id: CellId, color: String) {
        if let Some(node) = self.cell_states.get_mut(&id) {
            match node {
                SvgNode::Rect { .. } => node.set_fill(color),
                SvgNode::Group { children, .. } => {
                    // Find the background rect (usually the first child or any Rect)
                    for child in children {
                        if let SvgNode::Rect { .. } = child {
                            child.set_fill(color.clone());
                            // Assuming one background rect per cell
                            break;
                        }
                    }
                }
                _ => {}
            }
        }
    }

    pub fn update_text_content(&mut self, id: CellId, new_content: String) {
        if let Some(node) = self.cell_states.get_mut(&id) {
            // Helper to find and update text
            fn update_node(node: &mut SvgNode, content: &str) {
                match node {
                    SvgNode::Text { content: c, .. } => *c = content.to_string(),
                    SvgNode::Group { children, .. } => {
                        for child in children {
                            update_node(child, content);
                        }
                    }
                    _ => {}
                }
            }
            update_node(node, &new_content);
        }
    }

    pub fn update_translation(&mut self, id: CellId, offset: crate::geometry3d::Point3D) {
        if let Some(state) = self.translation_states.get_mut(&id) {
            state.current = offset;
        } else {
            // If not registered, register it?
            // Ideally physics bodies should be registered with motion.
            // But if not, we can insert it.
            self.translation_states.insert(
                id,
                crate::motion3d::Translation3DState {
                    current: offset,
                    velocity: crate::geometry3d::Point3D::new(0.0, 0.0, 0.0),
                },
            );
        }
    }

    /// Register a 3D shape cell
    #[allow(clippy::too_many_arguments)]
    pub fn register_shape_3d(
        &mut self,
        id: CellId,
        parent: Option<CellId>,
        shape_type: crate::shapes3d::ShapeType,
        x: f32,
        y: f32,
        width: f32,
        height: f32,
        size: f32,
        rotation_state: Rotation3DState,
    ) {
        // Calculate center of the cell for shape positioning
        let center_x = x + width / 2.0;
        let center_y = y + height / 2.0;

        // Store shape metadata
        self.shape_metadata
            .insert(id, (shape_type, size, center_x, center_y));
        self.rotation_states.insert(id, rotation_state);
        self.initial_bounds.insert(id, (x, y, width, height));

        if let Some(parent_id) = parent {
            self.parent_map.insert(id, parent_id);
        }

        // Create placeholder node (will be regenerated each frame)
        let placeholder = SvgNode::Group {
            attributes: vec![],
            transform: None,
            children: vec![],
        };

        self.cell_states.insert(id, placeholder);
        self.render_order.push(id);
    }

    pub fn register_motion_3d(
        &mut self,
        id: CellId,
        translation: Option<crate::motion3d::Translation3DState>,
        orbit: Option<crate::motion3d::Orbit3DState>,
    ) {
        if let Some(t) = translation {
            self.translation_states.insert(id, t);
        }
        if let Some(o) = orbit {
            self.orbit_states.insert(id, o);
        }
    }

    pub fn add_light(&mut self, light: crate::physics::light::LightSource) {
        self.lights.push(light);
    }

    /// Register a 3D pyramid cell (wrapper for register_shape_3d)
    #[allow(clippy::too_many_arguments)]
    pub fn register_pyramid_3d(
        &mut self,
        id: CellId,
        x: f32,
        y: f32,
        width: f32,
        height: f32,
        size: f32,
        rotation_state: Rotation3DState,
    ) {
        self.register_shape_3d(
            id,
            None,
            crate::shapes3d::ShapeType::Pyramid,
            x,
            y,
            width,
            height,
            size,
            rotation_state,
        );
    }

    /// Legacy support for register_cube_3d
    #[allow(clippy::too_many_arguments)]
    pub fn register_cube_3d(
        &mut self,
        id: CellId,
        parent: Option<CellId>,
        x: f32,
        y: f32,
        width: f32,
        height: f32,
        size: f32,
        rotation_state: Rotation3DState,
    ) {
        self.register_shape_3d(
            id,
            parent,
            crate::shapes3d::ShapeType::Cube,
            x,
            y,
            width,
            height,
            size,
            rotation_state,
        )
    }

    /// Get mutable access to a 3D shape's properties for animation
    /// Returns (parent, shape_metadata, shape_type, center_x, center_y, width, height, size, rotation_state)
    #[allow(clippy::type_complexity)]
    pub fn get_shape_3d_mut(
        &mut self,
        id: CellId,
    ) -> Option<(
        Option<CellId>,
        Option<&mut (crate::shapes3d::ShapeType, f32, f32, f32)>,
        crate::shapes3d::ShapeType,
        &mut f32, // center_x
        &mut f32, // center_y
        f32,      // width
        f32,      // height
        f32,      // size
        &mut Rotation3DState,
    )> {
        if let Some(meta) = self.shape_metadata.get_mut(&id)
            && let Some(rot) = self.rotation_states.get_mut(&id)
        {
            let parent = self.parent_map.get(&id).copied();
            let shape_type = meta.0;
            let size = meta.1;
            let bounds = self
                .initial_bounds
                .get(&id)
                .copied()
                .unwrap_or((0.0, 0.0, 100.0, 100.0));

            return Some((
                parent,
                None,
                shape_type,
                &mut meta.2, // center_x
                &mut meta.3, // center_y
                bounds.2,    // width
                bounds.3,    // height
                size,
                rot,
            ));
        }
        None
    }

    /// Update center position of a 3D shape
    pub fn update_shape_position(&mut self, id: CellId, center_x: f32, center_y: f32) {
        if let Some(meta) = self.shape_metadata.get_mut(&id) {
            meta.2 = center_x;
            meta.3 = center_y;
        }
    }

    /// Update rotation of a 3D shape (pitch, yaw, roll in degrees)
    pub fn update_shape_rotation(&mut self, id: CellId, pitch: f32, yaw: f32, roll: f32) {
        if let Some(rot) = self.rotation_states.get_mut(&id) {
            rot.current.pitch = pitch;
            rot.current.yaw = yaw;
            rot.current.roll = roll;
        }
    }

    /// Update all 3D rotation states (called each frame)
    pub fn update_3d_rotations(&mut self) {
        for rotation_state in self.rotation_states.values_mut() {
            rotation_state.update();
        }

        // Update translation states
        for translation_state in self.translation_states.values_mut() {
            translation_state.update();
        }

        // Update orbit states
        for orbit_state in self.orbit_states.values_mut() {
            orbit_state.update();
        }
    }

    pub fn render_tick(
        &mut self,
        deltas: HashMap<CellId, DeltaFrame>,
        fluid_particles: Option<&Vec<crate::physics::FluidParticle>>,
    ) -> String {
        let mut output = String::new();

        // PASS 1: Collect parent bounds for all cells that need clamping
        // This needs to happen *before* any deltas are applied to the parent,
        // so the parent's bounds are still in their pre-delta state.
        let mut cells_to_clamp: Vec<(CellId, (f32, f32, f32, f32))> = Vec::new();

        for cell_id in deltas.keys() {
            if let Some(parent_id) = self.parent_map.get(cell_id).copied()
                && let Some(parent_bounds) =
                    self.cell_states
                        .get(&parent_id)
                        .and_then(|parent_node| match parent_node {
                            SvgNode::Rect {
                                x,
                                y,
                                width,
                                height,
                                ..
                            } => Some((*x, *y, *width, *height)),
                            SvgNode::Group { children, .. } => {
                                if let Some(SvgNode::Rect {
                                    x,
                                    y,
                                    width,
                                    height,
                                    ..
                                }) = children.first()
                                {
                                    Some((*x, *y, *width, *height))
                                } else {
                                    None
                                }
                            }
                            _ => None,
                        })
            {
                cells_to_clamp.push((*cell_id, parent_bounds));
            }
        }

        // PASS 2: Apply deltas
        for (cell_id, delta) in deltas {
            if let Some(node) = self.cell_states.get_mut(&cell_id) {
                // Apply spatial deltas (scale by 100.0 as per Runtime convention)
                match node {
                    SvgNode::Rect {
                        x,
                        y,
                        width,
                        height,
                        ..
                    } => {
                        *x += delta.delta_origin_s * 100.0;
                        *y += delta.delta_origin_p * 100.0;
                        *width += delta.delta_extent_s * 100.0;
                        *height += delta.delta_extent_p * 100.0;
                    }
                    SvgNode::Path { .. } => {
                        // Paths don't have width/height, would need to scale path data
                        // TODO: Implement path scaling if needed
                    }
                    SvgNode::Group { children, .. } => {
                        // Iterate children and update them.
                        for child in children {
                            match child {
                                SvgNode::Rect {
                                    x,
                                    y,
                                    width,
                                    height,
                                    ..
                                } => {
                                    *x += delta.delta_origin_s * 100.0;
                                    *y += delta.delta_origin_p * 100.0;
                                    *width += delta.delta_extent_s * 100.0;
                                    *height += delta.delta_extent_p * 100.0;
                                }
                                SvgNode::Text { x, y, .. } => {
                                    *x += delta.delta_origin_s * 100.0;
                                    *y += delta.delta_origin_p * 100.0;
                                    // Text doesn't have width/height usually in this model
                                }
                                _ => {}
                            }
                        }
                    }
                    _ => {}
                }

                // Apply color/opacity deltas (simplified)
                if delta.delta_a != 0.0 {
                    node.add_attribute(SvgAttribute::Opacity(1.0 + delta.delta_a));
                }

                // Apply RGB color deltas
                if delta.delta_r != 0.0 || delta.delta_g != 0.0 || delta.delta_b != 0.0 {
                    // Helper to apply color delta to a node
                    let apply_color_delta = |node: &mut SvgNode, dr: f32, dg: f32, db: f32| {
                        // Find and update the fill attribute
                        let fill_attr_option = match node {
                            SvgNode::Rect { attributes, .. }
                            | SvgNode::Text { attributes, .. }
                            | SvgNode::Path { attributes, .. } => {
                                // Added Path variant
                                attributes
                                    .iter_mut()
                                    .find(|attr| matches!(attr, SvgAttribute::Fill(_)))
                            }
                            SvgNode::Group { children, .. } => {
                                // For groups, find fill attribute from the first child that has one
                                children.iter_mut().find_map(|child| {
                                    match child {
                                        SvgNode::Rect { attributes, .. }
                                        | SvgNode::Path { attributes, .. } => {
                                            // Added Path variant
                                            attributes
                                                .iter_mut()
                                                .find(|a| matches!(a, SvgAttribute::Fill(_)))
                                        }
                                        _ => None,
                                    }
                                })
                            }
                            SvgNode::Clip { .. } | SvgNode::RawSvg(_) => None,
                        };

                        if let Some(SvgAttribute::Fill(color_str)) = fill_attr_option
                            && let Some((r, g, b)) = crate::svg::parse_rgb_color(color_str)
                        {
                            let new_r = (r + dr).clamp(0.0, 1.0);
                            let new_g = (g + dg).clamp(0.0, 1.0);
                            let new_b = (b + db).clamp(0.0, 1.0);
                            *color_str = crate::svg::rgb_to_string(new_r, new_g, new_b);
                        }
                    };

                    // Apply to main node
                    apply_color_delta(node, delta.delta_r, delta.delta_g, delta.delta_b);

                    // For groups, also apply to children (especially the background rect)
                    if let SvgNode::Group { children, .. } = node {
                        for child in children.iter_mut() {
                            apply_color_delta(child, delta.delta_r, delta.delta_g, delta.delta_b);
                        }
                    }
                }
            }
        }

        // PASS 3: CONTAINMENT ENFORCEMENT - Clamp cells to parent bounds
        for (cell_id, (parent_x, parent_y, parent_width, parent_height)) in cells_to_clamp {
            if let Some(node) = self.cell_states.get_mut(&cell_id) {
                match node {
                    SvgNode::Rect {
                        x,
                        y,
                        width,
                        height,
                        ..
                    } => {
                        // First, clamp size to parent bounds (if box grew too large)
                        if *width > parent_width {
                            *width = parent_width;
                        }
                        if *height > parent_height {
                            *height = parent_height;
                        }

                        // Then clamp position to ensure entire box is within parent
                        *x = x.max(parent_x);
                        *y = y.max(parent_y);
                        *x = x.min(parent_x + parent_width - *width);
                        *y = y.min(parent_y + parent_height - *height);
                    }
                    SvgNode::Path { .. } => {
                        // Paths are already positioned, skip clamping for now
                        // TODO: Implement path bounding box clamping if needed
                    }
                    SvgNode::Group { children, .. } => {
                        // Assume the first rect is the background
                        if let Some(SvgNode::Rect {
                            x,
                            y,
                            width,
                            height,
                            ..
                        }) = children.get_mut(0)
                        {
                            // First, clamp size to parent bounds (if box grew too large)
                            *width = (*width).min(parent_width);
                            *height = (*height).min(parent_height);

                            // Then clamp position to ensure entire box is within parent
                            *x = (*x).max(parent_x);
                            *y = (*y).max(parent_y);
                            *x = (*x).min(parent_x + parent_width - *width);
                            *y = (*y).min(parent_y + parent_height - *height);
                        }

                        // Also update text positions if present
                        for child in children.iter_mut() {
                            if let SvgNode::Text { x, y, .. } = child {
                                // Clamp text X/Y (simplified - just ensure within parent)
                                if *x < parent_x {
                                    *x = parent_x;
                                } else if *x > parent_x + parent_width {
                                    *x = parent_x + parent_width;
                                }

                                if *y < parent_y {
                                    *y = parent_y;
                                } else if *y > parent_y + parent_height {
                                    *y = parent_y + parent_height;
                                }
                            }
                        }
                    }
                    _ => {}
                }
            }
        }

        // PASS 4: Render 3D shapes
        // Collect all objects first
        let mut scene_objects = Vec::new();

        for (cell_id, (shape_type, size, center_x, center_y)) in &self.shape_metadata {
            if let Some(rotation_state) = self.rotation_states.get(cell_id) {
                // Calculate total offset
                let mut offset = crate::geometry3d::Point3D::new(0.0, 0.0, 0.0);

                if let Some(t) = self.translation_states.get(cell_id) {
                    offset.x += t.current.x;
                    offset.y += t.current.y;
                    offset.z += t.current.z;
                }

                if let Some(o) = self.orbit_states.get(cell_id) {
                    let orbit_offset = o.get_offset();
                    offset.x += orbit_offset.x;
                    offset.y += orbit_offset.y;
                    offset.z += orbit_offset.z;
                }

                scene_objects.push(SceneObject {
                    id: *cell_id,
                    shape_type: *shape_type,
                    size: *size,
                    center_x: *center_x,
                    center_y: *center_y,
                    position: offset,
                    rotation: rotation_state.current,
                    opacity: rotation_state.opacity,
                    component_angle: rotation_state.component_angle,
                });
            }
        }

        // Construct Scene for lighting
        let mut scene = crate::physics::optics::Scene::new();
        for light in &self.lights {
            scene.add_light(light.clone());
        }
        if scene.lights.is_empty() {
            scene.add_light(crate::physics::light::LightSource::directional(
                crate::geometry3d::Point3D::new(1.0, 1.0, 2.0),
                (255, 255, 255),
                1.0,
            ));
        }

        // Each shape is its own cell, so it keeps its place in the paint order
        // among 2D cells. Shapes are therefore not depth-sorted against each
        // other, and reflections are not implemented.
        for obj in &scene_objects {
            let shape_svg = crate::shapes3d::render_shape_scoped(
                &format!("c{}_", obj.id.0),
                obj.shape_type,
                obj.center_x,
                obj.center_y,
                obj.size,
                obj.rotation,
                obj.opacity,
                obj.position,
                obj.component_angle,
                &scene,
            );
            self.cell_states.insert(obj.id, SvgNode::RawSvg(shape_svg));
        }

        // Generate full SVG output
        let (width, height) = self.viewport;
        output.push_str(&format!(
            r#"<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {width} {height}" width="{width}" height="{height}">"#
        ));

        // Add Definitions (Gradients, Filters)
        output.push_str("<defs>");

        // 1. Gooey Filter
        output.push_str(r#"
            <filter id="goo">
                <feGaussianBlur in="SourceGraphic" stdDeviation="10" result="blur" />
                <feColorMatrix in="blur" mode="matrix" values="1 0 0 0 0  0 1 0 0 0  0 0 1 0 0  0 0 0 19 -9" result="goo" />
                <feComposite in="SourceGraphic" in2="goo" operator="atop"/>
            </filter>
        "#);

        // 2. Fluid Particle Gradient
        output.push_str(
            r##"
            <radialGradient id="fluidGrad">
                <stop offset="0%" stop-color="#00aaff" stop-opacity="1" />
                <stop offset="100%" stop-color="#0055aa" stop-opacity="0" />
            </radialGradient>
        "##,
        );

        output.push_str("</defs>");

        if let Some(color) = &self.background {
            let background = SvgNode::Rect {
                attributes: vec![SvgAttribute::Fill(color.clone())],
                x: 0.0,
                y: 0.0,
                width,
                height,
            };
            output.push_str(&background.to_string());
        }

        // Render Cells
        for cell_id in &self.render_order {
            if let Some(node) = self.cell_states.get(cell_id) {
                output.push_str(&node.to_string());
            }
        }

        // Render Fluid Particles (Overlay)
        if let Some(particles) = fluid_particles {
            output.push_str(r#"<g filter="url(#goo)">"#);
            for p in particles {
                // Render each particle as a circle
                // Radius is roughly half smoothing radius for visual overlap
                let r = 15.0;
                output.push_str(&format!(
                    r#"<circle cx="{:.1}" cy="{:.1}" r="{:.1}" fill="url(#fluidGrad)" />"#,
                    p.x, p.y, r
                ));
            }
            output.push_str("</g>");
        }

        output.push_str("</svg>");

        output
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::cell::CellId;

    #[test]
    fn test_renderer_tick() {
        let mut renderer = Renderer::new();
        let cell_id = CellId::next();

        let initial_node = SvgNode::Rect {
            attributes: vec![],
            x: 0.0,
            y: 0.0,
            width: 10.0,
            height: 10.0,
        };

        renderer.register_cell(cell_id, None, initial_node);

        let mut deltas = HashMap::new();
        let mut delta = DeltaFrame::zero(0, 1);
        delta.delta_a = -0.5;
        deltas.insert(cell_id, delta);

        let output = renderer.render_tick(deltas, None);

        assert!(output.contains("<svg "));
        assert!(output.contains("<rect"));
        assert!(output.contains("opacity=\"0.5\"")); // 1.0 + (-0.5)
    }
}
