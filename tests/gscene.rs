//! `@ontology` scenes, from source to picture. `tools/goya-parity` checks that
//! they are read and laid out as in Goya; these cover the rest.

use rugid::gscene::{self, Ignored};
use rugid::ontology::ResolvedTransform;
use rugid::platform::HeadlessPlatform;
use rugid::rdf::{LoadedScene, RdfError, RdfLoader, parse_string};
use rugid::runtime::Runtime;
use std::path::Path;

/// Written flat, like the models Goya ships.
const MODEL: &str = "window:::title[Model]::sdims[956,608,100]\n\
    pane:::id[stage]::parent[Model]::origin[0,0]::extent[1.0,1.0]\n\
    shape3d:::id[solid]::parent[stage]::type[octahedron]::origin[0.5,0.5]::size[0.65]\n";

/// The picture of `source` in a window of 800 by 600.
fn render(source: &str) -> String {
    let mut runtime = Runtime::new(1, Box::new(HeadlessPlatform::new()));
    runtime.load_rdf_string(source).unwrap();
    runtime.tick()
}

fn load(source: &str) -> Result<LoadedScene, RdfError> {
    RdfLoader::new().load_string(source, ResolvedTransform::new(0.0, 0.0, 800.0, 600.0))
}

fn load_file(path: &Path) -> Result<LoadedScene, RdfError> {
    RdfLoader::new().load(path, ResolvedTransform::new(0.0, 0.0, 800.0, 600.0))
}

fn model(source: &str) -> String {
    format!(
        "@ontology s {{ @cell view {{ position: (100, 50) extent: (200, 200)
            @spatial.model {{
                source: \"{source}\"
                observation {{ domain: spherical; interaction: orbit }}
                rendering {{ strategy: hybrid; fallback: live }}
            }}
        }} }}"
    )
}

/// `(x, y, width, height, fill)` of every rectangle, in painting order.
fn rects(svg: &str) -> Vec<(f32, f32, f32, f32, String)> {
    let doc = roxmltree::Document::parse(svg).unwrap();
    doc.descendants()
        .filter(|node| node.has_tag_name("rect"))
        .map(|node| {
            let number = |name| node.attribute(name).unwrap().parse().unwrap();
            let fill = node.attribute("fill").unwrap().to_string();
            (
                number("x"),
                number("y"),
                number("width"),
                number("height"),
                fill,
            )
        })
        .collect()
}

#[test]
fn a_scene_is_painted_in_order_on_the_hosts_background() {
    let svg = render(
        "// a comment first\n@ontology s {
            @cell back { position: (10, 20) extent: (300, 200) fill: #aabbcc
                @cell front { position_p: (0.5, 0.5) extent_p: (0.5, 0.25) fill: #123 } } }",
    );
    let rects = rects(&svg);
    assert_eq!(
        rects,
        [
            (0.0, 0.0, 800.0, 600.0, gscene::BACKGROUND.to_string()),
            (10.0, 20.0, 300.0, 200.0, "#aabbcc".to_string()),
            (160.0, 120.0, 150.0, 50.0, "#112233".to_string()),
        ]
    );
}

#[test]
fn fill_is_the_background_and_never_the_colour_of_text() {
    let svg = render(r#"@ontology s { @cell c { text: "Hi" fill: #00ff88 text-size: 48 } }"#);
    let doc = roxmltree::Document::parse(&svg).unwrap();
    let text = doc.descendants().find(|n| n.has_tag_name("text")).unwrap();
    assert_eq!(text.text(), Some("Hi"));
    assert_eq!(text.attribute("fill"), Some(gscene::FOREGROUND));
    assert_eq!(text.attribute("font-size"), Some("48.0px"));
    assert_eq!(rects(&svg)[1].4, "#00ff88");
}

#[test]
fn text_starts_top_left_in_a_cell_and_is_centred_in_a_button() {
    let position = |scene: &str| {
        let svg = render(scene);
        let doc = roxmltree::Document::parse(&svg).unwrap();
        let text = doc.descendants().find(|n| n.has_tag_name("text")).unwrap();
        let number = |name| text.attribute(name).unwrap().parse::<f32>().unwrap();
        let anchor = text.attribute("text-anchor").unwrap().to_string();
        (number("x"), number("y"), anchor)
    };
    let area = "position: (100, 100) extent: (200, 100) text-size: 20";

    let (x, y, anchor) = position(&format!(
        "@ontology s {{ @cell c {{ {area} text: \"x\" }} }}"
    ));
    assert_eq!((x, anchor.as_str()), (100.0, "start"));
    assert!((115.0..122.0).contains(&y), "{y}");

    // A button without text shows its name.
    let (x, y, anchor) = position(&format!("@ontology s {{ @button b {{ {area} }} }}"));
    assert_eq!((x, anchor.as_str()), (200.0, "middle"));
    assert!((153.0..160.0).contains(&y), "{y}");
}

#[test]
fn text_breaks_where_it_wraps_and_is_clipped() {
    let svg = render(
        r#"@ontology s { @cell c { extent: (90, 40) text-size: 10 wrap: 5
            text: "one  two
<&> four five six seven" } }"#,
    );
    let doc = roxmltree::Document::parse(&svg).unwrap();
    let lines: Vec<_> = doc
        .descendants()
        .filter(|n| n.has_tag_name("text"))
        .map(|n| n.text().unwrap())
        .collect();
    assert_eq!(lines, ["one", "two", "<&>", "four"], "the rest is outside");

    let clip = doc
        .descendants()
        .find(|n| n.has_tag_name("text"))
        .and_then(|n| n.parent())
        .unwrap();
    assert!(clip.has_tag_name("svg"));
    assert_eq!(clip.attribute("viewBox"), Some("0 0 90 40"));
}

#[test]
fn a_stroke_is_inside_its_element_and_above_its_children() {
    let svg = render(
        "@ontology s { @cell a { extent: (100, 80) fill: #111111 stroke: #ffffff stroke-width: 4
            @cell b { fill: #222222 } } @cell c { fill: #333333 } }",
    );
    let rects = rects(&svg);
    let fills: Vec<&str> = rects.iter().map(|r| r.4.as_str()).collect();
    assert_eq!(
        fills[2..],
        [
            "#111111", "#222222", "#ffffff", "#ffffff", "#ffffff", "#ffffff", "#333333"
        ]
    );
    let sides: Vec<_> = rects[4..8].iter().map(|r| (r.0, r.1, r.2, r.3)).collect();
    assert_eq!(
        sides,
        [
            (0.0, 0.0, 100.0, 4.0),
            (0.0, 76.0, 100.0, 4.0),
            (0.0, 4.0, 4.0, 72.0),
            (96.0, 4.0, 4.0, 72.0),
        ]
    );
}

#[test]
fn a_scrolling_element_clips_what_extends_past_it() {
    let svg = render(
        "@ontology s { @cell list { extent: (100, 100) scroll: true
            @cell long { position: (0, 50) extent: (100, 500) fill: #ff0000 }
            @cell below { position: (0, 700) extent: (100, 50) fill: #00ff00 } } }",
    );
    let rects = rects(&svg);
    assert_eq!(rects[2], (0.0, 50.0, 100.0, 50.0, "#ff0000".to_string()));
    assert_eq!(rects[3].3, 0.0, "scrolled out of view");
}

#[test]
fn errors_say_what_is_wrong_and_where() {
    for (source, line, message) in [
        ("@cell c { }", 1, "starts with `@ontology`"),
        ("@ontology s {\n  @shape c { } }", 2, "there is no `@shape`"),
        ("@ontology s {\n\n  fill: red }", 3, "not `red`"),
        ("@ontology s { fill: #12 }", 1, "3, 6 or 8 digits"),
        ("@ontology s {\n  wrap: 0 }", 2, "from 1"),
        ("@ontology s {\n  extent: (50%, 1) }", 2, "`%`"),
        ("@ontology s {\n  text: \"oops }\n", 2, "no closing quote"),
        ("@ontology s {\n  @cell c {\n", 2, "the file ends"),
        ("@ontology s { }\n@ontology t { }", 2, "one `@ontology`"),
    ] {
        match load(source) {
            Err(RdfError::Parser(text, at)) => {
                assert!(text.contains(message), "{source}: {text}");
                assert_eq!(at, line, "{source}: {text}");
            }
            other => panic!("{source}: {other:?}"),
        }
    }
}

#[test]
fn what_would_change_the_picture_is_refused() {
    for body in [
        "@graphic g { }",
        "@cell c { @draw g { } }",
        "@cell c { present-when: state.on is true }",
        "@cell c { fill-to: #ffffff }",
        "@cell c { text: @universal \"Hi\" }",
        "@cell c { @spatial.viewport {
            environment: \"e\" camera: \"c\"
            observation { domain: navigation_graph; movement: constrained }
            rendering { strategy: anticipatory }
            lifecycle { simulation: bound; rendering: continuous } } }",
    ] {
        assert!(
            load(&format!("@ontology s {{ {body} }}")).is_err(),
            "{body}"
        );
    }
}

#[test]
fn what_has_no_effect_is_reported() {
    let scene = load(
        "@ontology s {
            @state { count: int = 0 session }
            @cell c { text-anchor: middle glow: 3
                @interaction add { trigger: c; set state.count = state.count + 1; } } }",
    )
    .unwrap();
    let ignored: Vec<_> = scene
        .metadata
        .ignored
        .iter()
        .map(|Ignored { what, line }| (what.as_str(), *line))
        .collect();
    assert_eq!(
        ignored,
        [
            ("@state", 2),
            ("text-anchor", 3),
            ("glow", 3),
            ("@interaction add", 4)
        ]
    );
}

#[test]
fn nesting_is_bounded() {
    let nested = |depth: usize| {
        let (open, close) = ("@cell c { ".repeat(depth), "} ".repeat(depth));
        format!("@ontology s {{ {open}{close} }}")
    };
    assert!(load(&nested(gscene::MAX_DEPTH - 1)).is_ok());
    let error = load(&nested(gscene::MAX_DEPTH)).unwrap_err();
    assert!(error.to_string().contains("nested more than"), "{error}");
    assert!(load(&nested(1_000_000 / 10)).is_err());
}

#[test]
fn error_messages_do_not_echo_huge_values() {
    let huge = "x".repeat(1_000_000);
    for body in [
        format!("@{huge}"),
        format!("fill: {huge}"),
        format!("scroll: {huge}"),
        format!("fill: #{}", "1".repeat(1_000_000)),
        format!("stroke-width: {}", "1".repeat(1_000_000)),
        format!("@spatial.model {{ {huge}"),
    ] {
        let error = load(&format!("@ontology s {{ {body} }}")).unwrap_err();
        assert!(error.to_string().len() < 400);
    }
}

#[test]
fn extreme_values_are_drawn_without_trouble() {
    let start = std::time::Instant::now();
    let word = "x".repeat(200_000);
    for properties in [
        format!("text: \"{word}\" wrap: 1"),
        format!("text: \"{word}\" text-size: 99999999999999999999"),
        format!("text: \"{}\" text-size: 0.0001", "a\n".repeat(100_000)),
        "extent: (99999999999999999999, 99999999999999999999) fill: #fff stroke: #000".into(),
        "position: (-99999999999999999999, 1) text: \"a\"".into(),
        "text: \"a\" text-size: -4 stroke: #000 stroke-width: -4".into(),
        "text: \"a\u{0}\u{1b}\" id: \"\"".into(),
    ] {
        let svg = render(&format!(
            "@ontology s {{ @cell a {{ scroll: true @cell b {{ {properties} }} }} }}"
        ));
        roxmltree::Document::parse(&svg).unwrap();
        assert!(!svg.contains("NaN") && !svg.contains("inf"), "{properties}");
    }
    assert!(start.elapsed().as_secs() < 20, "{:?}", start.elapsed());
}

#[test]
fn a_model_is_drawn_inside_its_element() {
    let directory = tempfile::tempdir().unwrap();
    let scene = directory.path().join("scene.rdf");
    std::fs::write(directory.path().join("cube.rdf"), MODEL).unwrap();
    std::fs::write(&scene, model("cube.rdf")).unwrap();

    let mut runtime = Runtime::from_rdf(&scene, Box::new(HeadlessPlatform::new())).unwrap();
    runtime.tick();
    let svg = runtime.tick();
    let doc = roxmltree::Document::parse(&svg).unwrap();
    let points: Vec<(f32, f32)> = doc
        .descendants()
        .filter_map(|n| n.attribute("points"))
        .flat_map(str::split_whitespace)
        .map(|point| {
            let (x, y) = point.split_once(',').unwrap();
            (x.parse().unwrap(), y.parse().unwrap())
        })
        .collect();
    assert!(!points.is_empty());
    for (x, y) in points {
        assert!((100.0..=300.0).contains(&x) && (50.0..=250.0).contains(&y));
    }
}

#[test]
fn a_model_must_be_an_rdf_file_beside_the_scene() {
    let outside = tempfile::tempdir().unwrap();
    std::fs::write(outside.path().join("cube.rdf"), MODEL).unwrap();
    let directory = outside.path().join("scenes");
    std::fs::create_dir(&directory).unwrap();
    let scene = directory.join("scene.rdf");
    let absolute = outside.path().join("cube.rdf").display().to_string();

    std::fs::write(directory.join("large.rdf"), " ".repeat(200_000)).unwrap();
    let mut sources = vec![
        ("missing.rdf", "No such file"),
        ("../cube.rdf", "in the scene's directory"),
        (&absolute, "in the scene's directory"),
        ("scene.rdf", "not `@ontology`"),
        ("large.rdf", "at most"),
    ];
    if cfg!(unix) {
        #[cfg(unix)]
        std::os::unix::fs::symlink(&absolute, directory.join("link.rdf")).unwrap();
        sources.push(("link.rdf", "in the scene's directory"));
    }
    for (source, message) in sources {
        std::fs::write(&scene, model(source)).unwrap();
        let error = load_file(&scene).unwrap_err().to_string();
        assert!(error.contains(message), "{source}: {error}");
    }

    let error = load(&model("cube.rdf")).unwrap_err().to_string();
    assert!(error.contains("this scene has none"), "{error}");
}

#[test]
fn a_failed_load_keeps_the_scene_on_screen() {
    let mut runtime = Runtime::new(1, Box::new(HeadlessPlatform::new()));
    runtime
        .load_rdf_string("@ontology s { @cell c { fill: #abcdef } }")
        .unwrap();
    let before = runtime.tick();
    assert!(runtime.load_rdf_string("@ontology s { @oops }").is_err());
    assert_eq!(runtime.tick(), before);
}

#[test]
fn the_rdf_functions_point_to_the_right_place() {
    let error = parse_string("@ontology s { }").unwrap_err().to_string();
    assert!(error.contains("RdfLoader"), "{error}");
}

#[test]
fn documented_examples_are_valid() {
    let guide = include_str!("../docs/ontology_scenes.md");
    let examples: Vec<_> = guide.split("```ontology\n").skip(1).collect();
    assert!(!examples.is_empty());
    for example in examples {
        let example = example.split("```").next().unwrap();
        let scene = gscene::parse(example).unwrap_or_else(|e| panic!("{e}\n{example}"));
        assert_eq!(scene.ignored, [], "{example}");
    }
}
