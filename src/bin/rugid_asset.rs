//! Native asset cook, inspect and visualise entry point for the AI-001 P0.
use rugid::assets::{
    assembly::{Assembly, MAX_SOURCE, cook, parse_boxes},
    vault::{RgdVault, bounded_read, invalid, parse_id},
};
use std::{
    fs::OpenOptions,
    io::{self, Write},
    path::Path,
};

fn run(args: &[String]) -> io::Result<()> {
    match args {
        [command, input] if command == "validate" => {
            let parts = parse_boxes(&bounded_read(Path::new(input), MAX_SOURCE)?)?;
            println!("valid: {} metre-space box parts", parts.len());
        }
        [command, input, vault] if command == "cook" => {
            let vault = RgdVault::new(Path::new(vault));
            let key = cook(&vault, &bounded_read(Path::new(input), MAX_SOURCE)?)?;
            println!("{key}");
        }
        [command, vault, key] if command == "inspect" => {
            let scene = Assembly::load(&RgdVault::new(Path::new(vault)), parse_id(key)?)?;
            println!(
                "manifest={key} target=linux-headless lod-fine={} lod-coarse={}",
                scene.triangles(0)?,
                scene.triangles(1)?
            );
            println!("source_sha256={}", scene.source_digest());
            for p in scene.parts() {
                println!(
                    "{} material={} policy={} min={:?} max={:?} pivot={:?}",
                    p.name,
                    p.material,
                    if p.removable { "removable" } else { "fixed" },
                    p.min,
                    p.max,
                    p.pivot
                );
            }
        }
        [command, vault] if command == "active" => {
            let vault = RgdVault::new(Path::new(vault));
            if let Some(id) = vault.active()? {
                Assembly::load(&vault, id)?;
                println!("{id}");
            } else {
                println!("none");
            }
        }
        [command, vault, expected, next] if command == "activate" => {
            let vault = RgdVault::new(Path::new(vault));
            let expected = if expected == "none" {
                None
            } else {
                Some(parse_id(expected)?)
            };
            let next = parse_id(next)?;
            Assembly::activate(&vault, expected, next)?;
            println!("{next}");
        }
        [command, vault, key, lod, panel, out] if command == "render" => {
            let lod = match lod.as_str() {
                "fine" => 0,
                "coarse" => 1,
                _ => return Err(invalid("expected fine or coarse")),
            };
            let panel = match panel.as_str() {
                "open" => false,
                "present" => true,
                _ => return Err(invalid("expected open or present")),
            };
            let scene = Assembly::load(&RgdVault::new(Path::new(vault)), parse_id(key)?)?;
            let svg = scene.render_svg(lod, panel)?;
            let mut file = OpenOptions::new().write(true).create_new(true).open(out)?;
            file.write_all(svg.as_bytes())?;
        }
        _ => {
            return Err(invalid(
                "rugid_asset validate SOURCE | cook SOURCE VAULT | inspect VAULT ID | active VAULT | activate VAULT EXPECTED|none ID | render VAULT ID fine|coarse open|present OUT.svg",
            ));
        }
    }
    Ok(())
}
fn main() {
    if let Err(e) = run(&std::env::args().skip(1).collect::<Vec<_>>()) {
        eprintln!("rugid_asset: {e}");
        std::process::exit(1);
    }
}
