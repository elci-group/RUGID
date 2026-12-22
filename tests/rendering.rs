//! What a loaded scene must look like once rendered. The SVG is parsed with a
//! real XML parser, so malformed output fails here rather than in a browser.

use roxmltree::{Document, Node};
use rugid::platform::{HeadlessPlatform, PlatformEvent};
use rugid::runtime::Runtime;
use std::collections::HashSet;

fn runtime(source: &str) -> Runtime {
    let mut runtime = Runtime::new(100, Box::new(HeadlessPlatform::new()));
    runtime
        .load_rdf_string(source)
        .unwrap_or_else(|e| panic!("{source:?} should load: {e}"));
    runtime
}

fn render(source: &str) -> String {
    runtime(source).tick()
}

fn parse(svg: &str) -> Document<'_> {
    Document::parse(svg).unwrap_or_else(|e| panic!("not well-formed: {e}\n{svg}"))
}

fn elements<'a, 'i>(doc: &'a Document<'i>, tag: &'static str) -> Vec<Node<'a, 'i>> {
    doc.descendants().filter(|n| n.has_tag_name(tag)).collect()
}

/// A scene with one pane, whose contents are `lines`.
fn in_pane(lines: &[&str]) -> String {
    let mut source = String::from("window:::title[t]\n\tpane:::id[p]\n");
    for line in lines {
        source += &format!("\t\t{line}\n");
    }
    source
}

fn rect<'a, 'i>(doc: &'a Document<'i>, fill: &str) -> Node<'a, 'i> {
    elements(doc, "rect")
        .into_iter()
        .find(|n| n.attribute("fill") == Some(fill))
        .unwrap_or_else(|| panic!("no rect filled {fill}"))
}

fn bounds(node: Node) -> [f32; 4] {
    ["x", "y", "width", "height"].map(|name| node.attribute(name).unwrap().parse().unwrap())
}

// --------------------------------------------------------------- safe output

#[test]
fn text_cannot_inject_markup() {
    let hostile = r#"A & B </text><script>alert("1")</script> 'q'"#;
    let svg = render(&in_pane(&[
        "widget:::id[w]",
        &format!("\ttext:::value[{hostile}]"),
    ]));
    let doc = parse(&svg);
    assert!(elements(&doc, "script").is_empty());
    assert_eq!(elements(&doc, "text")[0].text(), Some(hostile));
}

#[test]
fn text_attributes_cannot_inject_markup() {
    let svg = render(&in_pane(&[
        "widget:::id[w]",
        "\ttext:::value[x]::font[a\" onload=\"alert(1)]::weight[\"><script/>]",
    ]));
    let doc = parse(&svg);
    assert!(elements(&doc, "script").is_empty());
    let text = elements(&doc, "text")[0];
    assert_eq!(text.attribute("onload"), None);
    assert_eq!(text.attribute("font-family"), Some("a\" onload=\"alert(1)"));
}

#[test]
fn characters_xml_forbids_are_replaced() {
    let svg = render(&in_pane(&["widget:::id[w]", "\ttext:::value[a\0b\u{1b}c]"]));
    assert_eq!(
        elements(&parse(&svg), "text")[0].text(),
        Some("a\u{fffd}b\u{fffd}c")
    );
}

#[test]
fn colours_are_only_colours() {
    let load = |fill: &str| {
        Runtime::new(1, Box::new(HeadlessPlatform::new()))
            .load_rdf_string(&in_pane(&[&format!("widget:::fill[{fill}]")]))
    };
    for good in [
        "red",
        "#fff",
        "#007acc",
        "rgb(0, 122, 204)",
        "rgba(0,0,0,0.5)",
        "hsl(120 50% 50%)",
    ] {
        assert!(load(good).is_ok(), "{good}");
    }
    for bad in [
        "url(https://example.com/x.svg#a)",
        "URL(#goo)",
        "red\"/>",
        "a;b",
        "",
    ] {
        assert!(load(bad).is_err(), "{bad}");
    }
}

#[test]
fn malformed_colours_do_not_panic() {
    for colour in ["#aéabc", "#é", "#12345", "#gggggg", "#+1+1+1", "rgb(é)", ""] {
        assert_eq!(rugid::svg::parse_rgb_color(colour), None, "{colour}");
    }
    assert_eq!(
        rugid::svg::parse_rgb_color("#ff0000"),
        Some((1.0, 0.0, 0.0))
    );
}

// ------------------------------------------------------------- deterministic

#[test]
fn cells_are_painted_in_document_order_every_time() {
    let source = "window:::title[t]\n\
                  \tpane:::id[p]::fill[#000001]\n\
                  \t\twidget:::id[a]::origin[0,0]::fill[#000002]\n\
                  \t\t\ttext:::value[over a]\n\
                  \t\twidget:::id[b]::fill[#000003]\n\
                  \t\twidget:::id[c]::origin[0,0]::fill[#000004]\n";
    let first = render(source);
    let positions = ["#000001", "#000002", "over a", "#000003", "#000004"]
        .map(|needle| first.find(needle).unwrap());
    assert!(positions.is_sorted(), "{positions:?}");

    for _ in 0..50 {
        assert_eq!(render(source), first);
    }
}

// ---------------------------------------------------------------- appearance

#[test]
fn stacked_and_positioned_widgets_keep_their_appearance() {
    for origin in ["", "::origin[0,0]"] {
        let svg = render(&in_pane(&[
            &format!("widget:::fill[#000001]::opacity[0.5]::extent[0.5,0.5]{origin}"),
            &format!("widget:::fill[#000002]::shape[circle]::extent[0.5,0.5]{origin}"),
            &format!("widget:::fill[#000003]::radius[0.1]::extent[0.5,0.5]{origin}"),
        ]));
        let doc = parse(&svg);
        assert_eq!(rect(&doc, "#000001").attribute("opacity"), Some("0.5"));
        assert_eq!(rect(&doc, "#000002").attribute("rx"), Some("200"));
        assert_eq!(rect(&doc, "#000002").attribute("ry"), Some("150"));
        assert_eq!(rect(&doc, "#000003").attribute("rx"), Some("30"));
    }
}

#[test]
fn origin_positions_panes_as_well_as_widgets() {
    let svg = render(
        "window:::title[t]\n\
         \tpane:::id[a]::origin[0,0]::extent[0.25,1]::fill[#000001]\n\
         \tpane:::id[b]::origin[0.25,0.5]::extent[0.75,0.5]::fill[#000002]\n",
    );
    let doc = parse(&svg);
    assert_eq!(bounds(rect(&doc, "#000001")), [0.0, 0.0, 200.0, 600.0]);
    assert_eq!(bounds(rect(&doc, "#000002")), [200.0, 300.0, 600.0, 300.0]);
}

#[test]
fn text_does_not_cover_its_widget() {
    let svg = render(&in_pane(&[
        "widget:::id[button]::fill[#007acc]",
        "\ttext:::value[Go]::font[inter]::weight[700]",
    ]));
    let doc = parse(&svg);
    let painted: Vec<_> = elements(&doc, "rect")
        .iter()
        .filter_map(|n| n.attribute("fill"))
        .filter(|fill| *fill != "none")
        .map(str::to_string)
        .collect();
    assert_eq!(painted, ["#007acc"]);

    let text = elements(&doc, "text")[0];
    assert_eq!(text.attribute("font-family"), Some("inter"));
    assert_eq!(text.attribute("font-weight"), Some("700"));
}

#[test]
fn canvas_matches_the_platform_and_window_fill_covers_it() {
    let platform = HeadlessPlatform::with_dimensions(1920.0, 1080.0);
    let mut runtime = Runtime::new(1, Box::new(platform));
    runtime
        .load_rdf_string("window:::title[t]::fill[#123456]\n")
        .unwrap();
    let svg = runtime.tick();
    let doc = parse(&svg);
    assert_eq!(
        doc.root_element().attribute("viewBox"),
        Some("0 0 1920 1080")
    );
    assert_eq!(bounds(rect(&doc, "#123456")), [0.0, 0.0, 1920.0, 1080.0]);
}

#[test]
fn canvas_follows_resizes_but_not_to_nothing() {
    let mut platform = HeadlessPlatform::new();
    platform.inject_event(PlatformEvent::Resize(1024.0, 768.0));
    platform.inject_event(PlatformEvent::Resize(0.0, 0.0)); // minimised
    let mut runtime = Runtime::new(1, Box::new(platform));
    let svg = runtime.tick();
    assert_eq!(
        parse(&svg).root_element().attribute("viewBox"),
        Some("0 0 1024 768")
    );
}

// ---------------------------------------------------------------------- 3D

const TWO_SOLIDS: &str = "window:::title[t]\n\
    \tpane:::id[row]::stack[s]\n\
    \t\tpane:::id[left]::extent[0.5,1]\n\
    \t\t\tshape3d:::type[cube]::size[0.5]\n\
    \t\tpane:::id[right]::extent[0.5,1]\n\
    \t\t\tshape3d:::type[octahedron]::size[0.5]::opacity[0.5]\n";

#[test]
fn shapes_are_drawn_as_solids_that_do_not_share_colours() {
    let svg = render(TWO_SOLIDS);
    let doc = parse(&svg);
    assert!(elements(&doc, "polygon").len() > 6);
    assert!(elements(&doc, "rect").is_empty(), "drawn as a flat box");

    let ids: Vec<&str> = doc
        .descendants()
        .filter_map(|n| n.attribute("id"))
        .collect();
    let unique: HashSet<&str> = ids.iter().copied().collect();
    assert_eq!(ids.len(), unique.len(), "duplicate ids");

    for polygon in elements(&doc, "polygon") {
        let fill = polygon.attribute("fill").unwrap();
        if let Some(id) = fill.strip_prefix("url(#").and_then(|f| f.strip_suffix(')')) {
            assert!(unique.contains(id), "dangling {id}");
        }
    }
    assert!(svg.contains(r#" opacity="0.5""#));
}

#[test]
fn the_side_facing_the_camera_is_lit() {
    let svg = render(&in_pane(&["shape3d:::type[cube]::size[0.5]"]));
    let brightest = elements(&parse(&svg), "stop")
        .iter()
        .filter_map(|n| n.attribute("stop-color"))
        .filter_map(rugid::svg::parse_rgb_color)
        .map(|(r, g, b)| r.max(g).max(b))
        .fold(0.0, f32::max);
    assert!(brightest > 0.3, "front face is black: {brightest}");
}

#[test]
fn spinning_shapes_change_between_frames() {
    let mut runtime = runtime(&in_pane(&["shape3d:::type[cube]::size[0.5]::rotatey[2]"]));
    assert_ne!(runtime.tick(), runtime.tick());
}

// ------------------------------------------------------------------ reloading

#[test]
fn loading_a_scene_replaces_the_previous_one() {
    let mut runtime = runtime(TWO_SOLIDS);
    let single = in_pane(&["widget:::fill[#000001]"]);
    for _ in 0..3 {
        runtime.load_rdf_string(&single).unwrap();
        assert_eq!(runtime.renderer.cell_states.len(), 1);
    }
    let svg = runtime.tick();
    assert!(elements(&parse(&svg), "polygon").is_empty());
}

#[test]
fn a_failed_load_keeps_the_current_scene() {
    let mut runtime = runtime(&in_pane(&["widget:::fill[#000001]"]));
    let before = runtime.tick();
    assert!(runtime.load_rdf_string("window:::title[broken").is_err());
    assert_eq!(runtime.tick(), before);
}

#[test]
fn a_flat_scene_is_joined_by_parent() {
    let flat = "window:::title[W]\n\
        pane:::id[p]::parent[W]::origin[0,0]::extent[1.0,1.0]::fill[#0a101d]\n\
        widget:::id[w]::parent[p]::origin[0.25,0.5]::extent[0.5,0.25]::fill[#ff0000]\n\
        widget:::id[lost]::parent[nobody]::fill[#00ff00]\n\
        window:::title[Other]::parent[W]::fill[#0000ff]\n";
    let svg = render(flat);
    let doc = parse(&svg);
    assert_eq!(bounds(rect(&doc, "#0a101d")), [0.0, 0.0, 800.0, 600.0]);
    assert_eq!(bounds(rect(&doc, "#ff0000")), [200.0, 300.0, 400.0, 150.0]);
    assert!(!svg.contains("#00ff00") && !svg.contains("#0000ff"));
}

#[test]
fn a_flat_scene_cannot_nest_without_limit() {
    let mut source = String::from("window:::title[0]\n");
    for i in 1..50_000 {
        source += &format!("pane:::id[{i}]::parent[{}]\n", i - 1);
    }
    let mut runtime = Runtime::new(1, Box::new(HeadlessPlatform::new()));
    let error = runtime.load_rdf_string(&source).unwrap_err().to_string();
    assert!(error.contains("nested more than"), "{error}");
}

#[test]
fn the_origin_of_a_3d_shape_is_its_center() {
    let center = |attributes: &str| {
        let svg = render(&in_pane(&[&format!(
            "shape3d:::type[octahedron]::size[0.3]{attributes}"
        )]));
        let points: Vec<(f32, f32)> = elements(&parse(&svg), "polygon")
            .iter()
            .flat_map(|polygon| polygon.attribute("points").unwrap().split_whitespace())
            .map(|point| {
                let (x, y) = point.split_once(',').unwrap();
                (x.parse().unwrap(), y.parse().unwrap())
            })
            .collect();
        let middle = |values: Vec<f32>| {
            (values.iter().copied().fold(f32::MAX, f32::min)
                + values.iter().copied().fold(f32::MIN, f32::max))
                / 2.0
        };
        (
            middle(points.iter().map(|p| p.0).collect()).round(),
            middle(points.iter().map(|p| p.1).collect()).round(),
        )
    };
    assert_eq!(center(""), (400.0, 300.0));
    assert_eq!(center("::origin[0.5,0.5]"), (400.0, 300.0));
    assert_eq!(center("::origin[0.25,0.75]"), (200.0, 450.0));
    assert_eq!(
        center("::origin[0.25,0.5]::extent[0.5,0.5]"),
        (200.0, 300.0)
    );
}
