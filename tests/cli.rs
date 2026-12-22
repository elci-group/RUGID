//! `rdf_render` must render what it is asked to, and say so when it cannot.

use std::path::Path;
use std::process::{Command, Output};

fn rdf_render(dir: &Path, args: &[&str]) -> Output {
    Command::new(env!("CARGO_BIN_EXE_rdf_render"))
        .current_dir(dir)
        .args(args)
        .output()
        .unwrap()
}

/// A directory holding `scene.rdf`, a spinning cube.
fn workspace() -> tempfile::TempDir {
    let dir = tempfile::tempdir().unwrap();
    let scene = "window:::title[t]::fill[#123456]\n\
                 \tpane:::id[p]\n\
                 \t\tshape3d:::type[cube]::rotatey[2]\n";
    std::fs::write(dir.path().join("scene.rdf"), scene).unwrap();
    dir
}

#[test]
fn renders_the_scene_it_is_given() {
    let dir = workspace();
    let args = ["scene.rdf", "-o", "out.svg", "--size", "320x200"];
    let output = rdf_render(dir.path(), &args);
    assert!(output.status.success(), "{output:?}");
    let svg = std::fs::read_to_string(dir.path().join("out.svg")).unwrap();
    assert!(svg.contains("#123456"));
    assert!(svg.contains(r#"width="320" height="200""#));
}

#[test]
fn defaults_match_the_readme() {
    let dir = workspace();
    std::fs::rename(dir.path().join("scene.rdf"), dir.path().join("demo.rdf")).unwrap();
    assert!(rdf_render(dir.path(), &[]).status.success());
    assert!(dir.path().join("rdf_output.svg").exists());
}

#[test]
fn frames_advance_the_scene() {
    let dir = workspace();
    let frame = |n: &str| {
        assert!(
            rdf_render(dir.path(), &["scene.rdf", "--frames", n])
                .status
                .success()
        );
        std::fs::read_to_string(dir.path().join("rdf_output.svg")).unwrap()
    };
    assert_eq!(frame("1"), frame("1"), "output is not reproducible");
    assert_ne!(frame("1"), frame("30"));
}

#[test]
fn failures_are_reported_in_the_exit_status() {
    let dir = workspace();
    std::fs::write(dir.path().join("bad.rdf"), "window:::title[t]\noops\n").unwrap();

    for args in [&["missing.rdf"][..], &["bad.rdf"], &["bad.rdf", "--check"]] {
        let output = rdf_render(dir.path(), args);
        assert_eq!(output.status.code(), Some(1), "{args:?}");
        assert!(!dir.path().join("rdf_output.svg").exists(), "{args:?}");
    }
    let output = rdf_render(dir.path(), &["bad.rdf"]);
    let message = String::from_utf8(output.stderr).unwrap();
    assert!(
        message.contains("bad.rdf") && message.contains("line 2"),
        "{message}"
    );
}

#[test]
fn check_lists_what_has_no_effect() {
    let dir = workspace();
    let scene = "@ontology s {\n  @interaction go { }\n  @cell c { fill: #fff }\n}\n";
    std::fs::write(dir.path().join("s.gscene"), scene).unwrap();
    let output = rdf_render(dir.path(), &["s.gscene", "--check"]);
    assert!(output.status.success());
    let message = String::from_utf8(output.stdout).unwrap();
    assert!(message.contains("s.gscene:2: @interaction go"), "{message}");
}

#[test]
fn check_writes_nothing() {
    let dir = workspace();
    let output = rdf_render(dir.path(), &["scene.rdf", "--check"]);
    assert!(output.status.success());
    assert!(!dir.path().join("rdf_output.svg").exists());
}

#[test]
fn bad_arguments_exit_with_2() {
    let dir = workspace();
    for args in [
        &["--nope"][..],
        &["a.rdf", "b.rdf"],
        &["--size"],
        &["--size", "0x100"],
        &["--size", "big"],
        &["--frames", "0"],
        &["--frames", "-1"],
    ] {
        assert_eq!(
            rdf_render(dir.path(), args).status.code(),
            Some(2),
            "{args:?}"
        );
    }
    assert!(rdf_render(dir.path(), &["--help"]).status.success());
}
