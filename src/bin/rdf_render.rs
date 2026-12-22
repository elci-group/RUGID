//! Render a scene to an SVG file. Needs no display or GPU.

use rugid::ontology::ResolvedTransform;
use rugid::platform::HeadlessPlatform;
use rugid::rdf::RdfLoader;
use rugid::runtime::Runtime;
use std::ffi::OsString;
use std::path::PathBuf;
use std::process::ExitCode;

const USAGE: &str = "\
Render a scene to SVG.

Usage: rdf_render [OPTIONS] [SCENE]

  SCENE                `@ontology` or RDF file to render [default: demo.rdf]
  -o, --output FILE    Where to write the SVG [default: rdf_output.svg]
      --size WxH       Canvas size in pixels [default: 800x600]
      --frames N       Advance the scene to frame N first [default: 1]
      --check          Report errors, and anything in the scene that has no
                       effect in RUGID, without writing a file
  -h, --help           Print this help

Exit status: 0 on success, 1 if the scene could not be rendered, 2 if the
arguments are wrong.";

#[derive(Debug, PartialEq)]
struct Options {
    scene: PathBuf,
    output: PathBuf,
    size: (f32, f32),
    frames: u32,
    check: bool,
}

#[derive(Debug, PartialEq)]
enum Command {
    Render(Options),
    Help,
}

fn parse_args(args: impl IntoIterator<Item = OsString>) -> Result<Command, String> {
    let mut scene = None;
    let mut options = Options {
        scene: "demo.rdf".into(),
        output: "rdf_output.svg".into(),
        size: (800.0, 600.0),
        frames: 1,
        check: false,
    };

    let mut args = args.into_iter();
    while let Some(arg) = args.next() {
        let mut value = |name: &str| args.next().ok_or_else(|| format!("{name} needs a value"));
        match arg.to_str() {
            Some("-h" | "--help") => return Ok(Command::Help),
            Some("--check") => options.check = true,
            Some("-o" | "--output") => options.output = value("--output")?.into(),
            Some("--size") => {
                options.size = parse_size(&value("--size")?.to_string_lossy())
                    .ok_or("--size must look like 800x600")?;
            }
            Some("--frames") => {
                options.frames = value("--frames")?
                    .to_string_lossy()
                    .parse()
                    .ok()
                    .filter(|frames| *frames > 0)
                    .ok_or("--frames must be a whole number from 1")?;
            }
            Some(flag) if flag.starts_with('-') => return Err(format!("unknown option {flag}")),
            _ if scene.is_some() => return Err("only one scene can be rendered at a time".into()),
            _ => scene = Some(PathBuf::from(arg)),
        }
    }

    if let Some(scene) = scene {
        options.scene = scene;
    }
    Ok(Command::Render(options))
}

fn parse_size(text: &str) -> Option<(f32, f32)> {
    let (width, height) = text.split_once('x')?;
    let side = |s: &str| s.parse::<u16>().ok().filter(|n| *n > 0).map(f32::from);
    Some((side(width)?, side(height)?))
}

fn render(options: &Options) -> Result<(), String> {
    let (width, height) = options.size;
    let name = options.scene.display();

    if options.check {
        let screen = ResolvedTransform::new(0.0, 0.0, width, height);
        let scene = RdfLoader::new()
            .load(&options.scene, screen)
            .map_err(|e| format!("{name}: {e}"))?;
        for ignored in scene.metadata.ignored {
            println!("{name}:{}: {} has no effect", ignored.line, ignored.what);
        }
        println!("{name}: OK");
        return Ok(());
    }

    let platform = Box::new(HeadlessPlatform::with_dimensions(width, height));
    let mut runtime =
        Runtime::from_rdf(&options.scene, platform).map_err(|e| format!("{name}: {e}"))?;

    let mut svg = runtime.tick();
    for _ in 1..options.frames {
        svg = runtime.tick();
    }
    std::fs::write(&options.output, svg)
        .map_err(|e| format!("cannot write {}: {e}", options.output.display()))?;
    println!("{name} -> {}", options.output.display());
    Ok(())
}

fn main() -> ExitCode {
    match parse_args(std::env::args_os().skip(1)) {
        Ok(Command::Help) => {
            println!("{USAGE}");
            ExitCode::SUCCESS
        }
        Ok(Command::Render(options)) => match render(&options) {
            Ok(()) => ExitCode::SUCCESS,
            Err(message) => {
                eprintln!("error: {message}");
                ExitCode::FAILURE
            }
        },
        Err(message) => {
            eprintln!("error: {message}\n\n{USAGE}");
            ExitCode::from(2)
        }
    }
}
