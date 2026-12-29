use rugid::{
    assets::{
        assembly::{Assembly, cook, parse_boxes},
        vault::{Kind, RgdVault},
    },
    cell::CellId,
    geometry3d::Point3D,
};
use std::{fs, process::Command};

const SOURCE: &[u8] = include_bytes!("../demos/assets/doorway.rugid-boxes");
fn point(x: f32, y: f32, z: f32) -> Point3D {
    Point3D::new(x, y, z)
}

#[test]
fn doorway_native_runtime_uses_same_physical_geometry_at_both_lods() {
    let d = tempfile::tempdir().unwrap();
    let vault = RgdVault::new(d.path());
    let id = cook(&vault, SOURCE).unwrap();
    // Model a fresh process with no original authoring recipe path.
    let a = Assembly::load(&RgdVault::new(d.path()), id).unwrap();
    assert_eq!(a.parts().len(), 4);
    assert_eq!(a.parts()[0].max[1], 2.);
    assert_eq!(a.parts()[3].pivot, [-0.47, 0.035, 0.]);
    assert_eq!(a.parts()[3].min[0], -0.49);
    let open = a.physics(false);
    let closed = a.physics(true);
    for lod in [0, 1] {
        let svg = a.render_svg(lod, false).unwrap();
        let count = if lod == 0 { 192 } else { 48 };
        assert_eq!(a.triangles(lod).unwrap(), count);
        assert_eq!(svg.matches("<path").count(), 9);
        // A sphere of radius 0.48 m leaves 20 mm on each side of a 1 m opening.
        assert!(
            open.sweep_sphere(point(0., 1., -1.), point(0., 1., 1.), 0.48)
                .is_none()
        );
        let (jamb, event) = open
            .sweep_sphere(point(0.56, 1., -1.), point(0.56, 1., 1.), 0.04)
            .unwrap();
        assert_eq!(jamb, CellId(2));
        assert!((event.t - 0.435).abs() < 0.001);
        assert!((event.point.z + 0.09).abs() < 0.002);
        assert_eq!(
            closed
                .sweep_sphere(point(0., 1., -1.), point(0., 1., 1.), 0.04)
                .unwrap()
                .0,
            CellId(4)
        );
        assert!(a.render_svg(lod, true).unwrap().contains("#cc8243"));
    }
}

#[test]
fn cold_cli_cooks_are_byte_identical_and_load_without_source() {
    let a = tempfile::tempdir().unwrap();
    let b = tempfile::tempdir().unwrap();
    let binary = env!("CARGO_BIN_EXE_rugid_asset");
    let invoke = |d: &std::path::Path| {
        let input = d.join("fixture");
        fs::write(&input, SOURCE).unwrap();
        let vault = d.join("vault");
        let out = Command::new(binary)
            .args(["cook", input.to_str().unwrap(), vault.to_str().unwrap()])
            .output()
            .unwrap();
        assert!(
            out.status.success(),
            "{}",
            String::from_utf8_lossy(&out.stderr)
        );
        fs::remove_file(input).unwrap();
        (
            vault,
            String::from_utf8(out.stdout).unwrap().trim().to_owned(),
        )
    };
    let (va, id) = invoke(a.path());
    let (vb, id_b) = invoke(b.path());
    assert_eq!(id, id_b);
    for kind in ["manifest-v1", "assembly-v1", "rgd-v2"] {
        for entry in fs::read_dir(va.join(kind)).unwrap() {
            let entry = entry.unwrap();
            assert_eq!(
                fs::read(entry.path()).unwrap(),
                fs::read(vb.join(kind).join(entry.file_name())).unwrap()
            );
        }
    }
    let i = Command::new(binary)
        .args(["inspect", va.to_str().unwrap(), &id])
        .output()
        .unwrap();
    assert!(i.status.success());
    assert!(
        String::from_utf8(i.stdout)
            .unwrap()
            .contains("lod-fine=192 lod-coarse=48")
    );
    let render = a.path().join("door.svg");
    let out = Command::new(binary)
        .args([
            "render",
            va.to_str().unwrap(),
            &id,
            "coarse",
            "open",
            render.to_str().unwrap(),
        ])
        .output()
        .unwrap();
    assert!(out.status.success(), "{:?}", out.stderr);
    assert!(fs::read_to_string(render).unwrap().contains("<path"));
}

#[test]
fn refuses_unknown_nonphysical_input_and_damaged_vault_objects() {
    let d = tempfile::tempdir().unwrap();
    let vault = RgdVault::new(d.path());
    for raw in [
        b"RUGID-BOXES-1 cm y-up\n".as_slice(),
        b"RUGID-BOXES-1 mm y-up\n",
        b"RUGID-BOXES-1 mm y-up\na 1 fixed 0 0 0 1 1 1 3 0 0\n",
    ] {
        assert!(parse_boxes(raw).is_err());
        assert!(cook(&vault, raw).is_err());
    }
    assert!(!d.path().join("manifest-v1").exists());
    let id = cook(&vault, SOURCE).unwrap();
    let manifest = vault.read(Kind::Manifest, id).unwrap();
    let text = String::from_utf8(manifest).unwrap();
    let geometry = text.lines().nth(3).unwrap();
    let path = d.path().join("rgd-v2").join(geometry);
    let mut bytes = fs::read(&path).unwrap();
    bytes[41] ^= 1;
    fs::write(path, bytes).unwrap();
    assert!(
        Assembly::load(&vault, id)
            .err()
            .unwrap()
            .to_string()
            .contains("digest mismatch")
    );
}

#[test]
fn concurrent_identical_cooks_publish_one_root_and_no_temporary_blobs() {
    use std::sync::{Arc, Barrier};
    let dir = tempfile::tempdir().unwrap();
    let start = Arc::new(Barrier::new(4));
    let keys: Vec<_> = (0..4)
        .map(|_| {
            let barrier = Arc::clone(&start);
            let path = dir.path().to_owned();
            std::thread::spawn(move || {
                barrier.wait();
                cook(&RgdVault::new(&path), SOURCE).unwrap()
            })
        })
        .collect::<Vec<_>>()
        .into_iter()
        .map(|worker| worker.join().unwrap())
        .collect();
    assert!(keys.iter().all(|key| *key == keys[0]));
    for (kind, expected) in [("assembly-v1", 1), ("rgd-v2", 2), ("manifest-v1", 1)] {
        let files = fs::read_dir(dir.path().join(kind))
            .unwrap()
            .collect::<Result<Vec<_>, _>>()
            .unwrap();
        assert_eq!(files.len(), expected);
        assert!(files.iter().all(|x| x.file_name().len() == 64));
    }
    assert!(cook(&RgdVault::new(dir.path()), b"bad recipe").is_err());
    assert!(Assembly::load(&RgdVault::new(dir.path()), keys[0]).is_ok());
}

#[test]
fn active_root_requires_cas_and_complete_dependencies_and_supports_rollback() {
    let d = tempfile::tempdir().unwrap();
    let vault = RgdVault::new(d.path());
    let a = cook(&vault, SOURCE).unwrap();
    let second = String::from_utf8(SOURCE.to_vec())
        .unwrap()
        .replace("-470 35 0", "-471 35 0");
    let b = cook(&vault, second.as_bytes()).unwrap();
    assert_ne!(a, b);
    assert!(vault.active().unwrap().is_none());
    Assembly::activate(&vault, None, a).unwrap();
    assert!(Assembly::activate(&vault, None, b).is_err());
    let mut corrupt = b"RUGID-ASSEMBLY-1 linux-headless\n".to_vec();
    for hex in [b'a', b'b', b'c', b'd'] {
        corrupt.extend([hex; 64]);
        corrupt.push(b'\n');
    }
    let invalid = vault.store(Kind::Manifest, &corrupt).unwrap();
    assert!(Assembly::activate(&vault, Some(a), invalid).is_err());
    assert_eq!(vault.active().unwrap(), Some(a));
    let third = second.replace("-471 35 0", "-472 35 0");
    let c = cook(&vault, third.as_bytes()).unwrap();
    // Two real contenders use the same expected ID; only one can switch it.
    let threads = [b, c].map(|next| {
        let path = d.path().to_owned();
        std::thread::spawn(move || Assembly::activate(&RgdVault::new(&path), Some(a), next))
    });
    let [r_b, r_c] = threads.map(|t| t.join().unwrap());
    assert_ne!(r_b.is_ok(), r_c.is_ok());
    let winner = if r_b.is_ok() { b } else { c };
    assert_eq!(vault.active().unwrap(), Some(winner));
    Assembly::activate(&vault, Some(winner), a).unwrap();
    assert_eq!(vault.active().unwrap(), Some(a));
    assert!(
        Assembly::load(&vault, winner).is_ok(),
        "rollback must retain the newer candidate"
    );
}

#[test]
fn cooked_doorway_blocks_live_body_only_when_panel_is_loaded() {
    use rugid::physics::core::{Material, PhysicsState};
    let dir = tempfile::tempdir().unwrap();
    let vault = RgdVault::new(dir.path());
    let asset = Assembly::load(&vault, cook(&vault, SOURCE).unwrap()).unwrap();
    for closed in [false, true] {
        let mut solver = asset.physics(closed);
        solver.gravity = Point3D::zero();
        let id = CellId(99);
        let mut body = PhysicsState::new(75.).with_material(Material {
            restitution: 0.,
            ..Material::default()
        });
        body.position = point(0., 1., -1.);
        body.velocity = point(0., 0., 120.);
        solver.register(id, body);
        assert!(solver.set_sphere(id, 0.48));
        let mut trace = Vec::new();
        let report = solver.step_observed(1. / 60., |event| trace.push(event));
        assert!(report.accepted);
        assert_eq!((report.invalid_bodies, report.limited_bodies), (0, 0));
        assert_eq!(trace.len(), usize::from(closed));
        if closed {
            assert_eq!(trace[0].collider, CellId(4));
            assert!((solver.states[&id].position.z + 0.5051).abs() < 0.001);
            assert_eq!(solver.states[&id].velocity, Point3D::zero());
        } else {
            assert!((solver.states[&id].position.z - 1.).abs() < 1e-6);
        }
    }
}
