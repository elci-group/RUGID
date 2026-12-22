//! Every scene and every complete example the project ships must work. The
//! demos were once all written in a syntax that RUGID could not read, and
//! nothing noticed.

use rugid::gscene::BACKGROUND;
use rugid::ontology::ResolvedTransform;
use rugid::platform::HeadlessPlatform;
use rugid::rdf::{LoadedScene, RdfError, RdfLoader, parse_string};
use rugid::runtime::Runtime;
use std::path::{Path, PathBuf};

fn root() -> &'static Path {
    Path::new(env!("CARGO_MANIFEST_DIR"))
}

fn files(dir: &str, extension: &str) -> Vec<PathBuf> {
    let mut files: Vec<PathBuf> = std::fs::read_dir(root().join(dir))
        .unwrap()
        .map(|entry| entry.unwrap().path())
        .filter(|path| path.extension().is_some_and(|e| e == extension))
        .collect();
    files.sort();
    files
}

fn load(scene: &Path) -> Result<LoadedScene, RdfError> {
    RdfLoader::new().load(scene, ResolvedTransform::new(0.0, 0.0, 800.0, 600.0))
}

/// Render a scene and check that something is visible within the canvas.
fn check_scene(name: &str, load: impl FnOnce(&mut Runtime) -> Result<(), RdfError>) {
    let mut runtime = Runtime::new(1, Box::new(HeadlessPlatform::new()));
    load(&mut runtime).unwrap_or_else(|e| panic!("{name}: {e}"));
    let svg = runtime.tick();
    let doc = roxmltree::Document::parse(&svg).unwrap_or_else(|e| panic!("{name}: {e}"));

    let number = |node: roxmltree::Node, attribute: &str| -> f32 {
        node.attribute(attribute).unwrap().parse().unwrap()
    };
    let visible = doc.descendants().any(|node| match node.tag_name().name() {
        "polygon" => true,
        "text" => node.text().is_some_and(|text| !text.trim().is_empty()),
        "rect" => {
            node.attribute("fill") != Some("none")
                && node.attribute("fill") != Some(BACKGROUND)
                && node.attribute("x").is_some()
                && number(node, "x") < 800.0
                && number(node, "y") < 600.0
                && number(node, "width") > 0.0
                && number(node, "height") > 0.0
        }
        _ => false,
    });
    assert!(visible, "{name}: nothing to see");
    assert!(!svg.contains("NaN") && !svg.contains("inf"), "{name}");
}

#[test]
fn shipped_scenes_render() {
    let mut scenes = files("demos/rdf", "gscene");
    assert!(scenes.len() >= 10, "demos went missing");
    scenes.push(root().join("demo.rdf"));

    for scene in scenes {
        check_scene(&scene.display().to_string(), |runtime| {
            runtime.load_rdf(&scene)
        });
        assert_eq!(load(&scene).unwrap().metadata.ignored, [], "{scene:?}");
    }
}

#[test]
fn every_model_is_used() {
    let scenes: String = files("demos/rdf", "gscene")
        .iter()
        .map(|scene| std::fs::read_to_string(scene).unwrap())
        .collect();
    for model in files("demos/rdf/models", "rdf") {
        let name = model.file_name().unwrap().to_str().unwrap();
        assert!(scenes.contains(&format!("models/{name}")), "{name}");
    }
}

#[test]
fn every_window_in_the_template_renders() {
    let source = std::fs::read_to_string(root().join("template.rdf")).unwrap();
    let starts: Vec<usize> = source
        .match_indices("\nwindow:::")
        .map(|(at, _)| at + 1)
        .collect();
    assert_eq!(starts.len(), 3);
    for (i, &start) in starts.iter().enumerate() {
        let end = starts.get(i + 1).copied().unwrap_or(source.len());
        check_scene(&format!("template.rdf window {i}"), |runtime| {
            runtime.load_rdf_string(&source[start..end])
        });
    }
}

#[test]
fn documented_examples_load() {
    let mut examples = 0;
    let guides = files("docs", "md")
        .into_iter()
        .chain(files("docs/book", "md"));
    for guide in guides {
        let text = std::fs::read_to_string(&guide).unwrap();
        for (i, block) in text.split("```rdf\n").skip(1).enumerate() {
            let example = block.split("```").next().unwrap();
            // Fragments without a window illustrate a point, not a scene.
            if !example.lines().any(|line| line.starts_with("window:::")) {
                continue;
            }
            examples += 1;
            if let Err(e) = parse_string(example) {
                panic!("{} example {}: {e}\n{example}", guide.display(), i + 1);
            }
        }
    }
    assert!(examples >= 10, "found only {examples} examples");
}

/// These need features the language does not have. When one starts to load, it
/// belongs with the working demos.
#[test]
fn proposed_scenes_are_refused_cleanly() {
    let scenes = files("demos/rdf/proposed", "gscene");
    assert!(!scenes.is_empty());
    for scene in scenes {
        assert!(load(&scene).is_err(), "{}", scene.display());
    }
}
