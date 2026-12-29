use haute_tap::codecs::{
    gva::{GvaLimits, encode},
    gvi::{self, Budget, ParentBinding},
    ir::*,
};
use rugid::{
    cad::BoundingBox,
    cell::CellId,
    geometry3d::Point3D,
    haute::*,
    ironbeam::formats::rgd::{RgdMeshChunk, RgdVertex},
    physics::{PhysicsState, PhysicsSystem},
};
use std::{path::Path as FsPath, sync::Arc};

fn fill(c: Rgba8) -> Style {
    Style {
        fill: Some(Fill {
            colour: c,
            rule: FillRule::NonZero,
        }),
        stroke: None,
    }
}
fn rect(x: i32, y: i32, w: i32, h: i32, c: Rgba8) -> Item {
    use Segment::*;
    let a = Point::new(x, y);
    Item {
        path: Arc::new(
            Path::new(vec![
                MoveTo(a),
                LineTo(Point::new(x + w, y)),
                LineTo(Point::new(x + w, y + h)),
                LineTo(Point::new(x, y + h)),
                Close,
            ])
            .unwrap(),
        ),
        opacity: 255,
        transform: Affine::IDENTITY,
        style: fill(c),
    }
}
fn fixture() -> (Vec<u8>, Vec<u8>, ParentBinding) {
    let base = Drawing {
        width: 32_000,
        height: 32_000,
        items: vec![
            rect(0, 0, 32_000, 32_000, Rgba8::new(28, 38, 55, 255)),
            rect(2_000, 2_000, 28_000, 28_000, Rgba8::new(48, 59, 78, 255)),
            rect(4_000, 5_000, 24_000, 6_000, Rgba8::new(50, 189, 156, 255)),
            rect(4_000, 16_000, 11_000, 2_000, Rgba8::new(179, 202, 216, 255)),
            rect(4_000, 20_000, 19_000, 1_000, Rgba8::new(112, 133, 156, 255)),
            rect(4_000, 23_000, 15_000, 1_000, Rgba8::new(112, 133, 156, 255)),
        ],
    };
    let model = gvi::StateModel {
        parent: "scene://haute-tap/diagnostic-panel".into(),
        dimensions: vec![gvi::Dimension::discrete(
            "signal",
            vec![
                gvi::Value::new("normal"),
                gvi::Value::new("alert").with(gvi::Effect::Restyle(
                    gvi::Selector::Items(vec![2]),
                    fill(Rgba8::new(238, 148, 55, 255)),
                )),
            ],
        )],
        reachability: gvi::Reachability::Product { exclusions: vec![] },
    };
    let limits = GvaLimits::default();
    let budget = Budget::default();
    let gva = encode(&base, &limits).unwrap();
    let parent = model.binding(base.items.len() as u32, &budget).unwrap();
    let gvi = gvi::compile(&base, &model, &budget, &limits).unwrap();
    (gva, gvi, parent)
}
fn mesh(mat: u32) -> RgdMeshChunk {
    // A skewed UV-mapped panel, with positions in RUGID asset space.
    let mut bounds = BoundingBox::new();
    let vertices = [
        ([-0.9, -0.55, 0.05], [0., 0.]),
        ([0.8, -0.48, 0.0], [1., 0.]),
        ([0.72, 0.57, -0.05], [1., 1.]),
        ([-0.76, 0.52, 0.02], [0., 1.]),
    ]
    .into_iter()
    .map(|(position, uv)| {
        bounds.expand(&Point3D::new(position[0], position[1], position[2]));
        RgdVertex {
            position,
            uv,
            normal: [0., 0., 1.],
            color: [255; 4],
        }
    })
    .collect();
    RgdMeshChunk {
        name: "Haute diagnostic panel".into(),
        vertices,
        indices: vec![0, 1, 2, 0, 2, 3],
        bounds,
        material_id: mat,
    }
}

fn rgba(view: &Draw<'_>, uv: [f32; 2]) -> [u8; 4] {
    if let Some(t) = &view.texture {
        let u = (uv[0].clamp(0., 1.) * t.width as f32) as u32;
        let v = (uv[1].clamp(0., 1.) * t.height as f32) as u32;
        let idx = 4 * ((v.min(t.height - 1) * t.width + u.min(t.width - 1)) as usize);
        t.rgba[idx..idx + 4].try_into().unwrap()
    } else {
        view.fallback_rgba
    }
}
fn paint(view: &Draw<'_>) -> Vec<u8> {
    // Orthographic RGB proof only; stock RUGID renderers are unchanged.
    const W: usize = 512;
    const H: usize = 256;
    let project = |i: u32| {
        let t = view
            .placement
            .position(view.mesh.vertices[i as usize].position)
            .unwrap();
        [
            W as f32 / 2. + t[0] * 100. + t[2] * 16.,
            H as f32 / 2. + t[1] * 100. - t[2] * 13.,
        ]
    };
    let edge = |a: [f32; 2], b: [f32; 2], p: [f32; 2]| {
        (b[0] - a[0]) * (p[1] - a[1]) - (b[1] - a[1]) * (p[0] - a[0])
    };
    let mut out = format!("P6\n{W} {H}\n255\n").into_bytes();
    for y in 0..H {
        for x in 0..W {
            let mut rgb = [16u8, 22, 32];
            for tri in view.mesh.indices.chunks_exact(3) {
                let [a, b, c] = std::array::from_fn(|j| project(tri[j]));
                let p = [x as f32 + 0.5, y as f32 + 0.5];
                let area = edge(a, b, c);
                if area == 0. {
                    continue;
                }
                let w = [
                    edge(b, c, p) / area,
                    edge(c, a, p) / area,
                    edge(a, b, p) / area,
                ];
                if w.iter().any(|&x| x < 0.) {
                    continue;
                }
                let uv = std::array::from_fn(|axis| {
                    (0..3)
                        .map(|j| w[j] * view.mesh.vertices[tri[j] as usize].uv[axis])
                        .sum()
                });
                let colour = rgba(view, uv);
                rgb = std::array::from_fn(|j| {
                    let a = u16::from(colour[3]);
                    ((u16::from(colour[j]) * a + u16::from(rgb[j]) * (255 - a) + 127) / 255) as u8
                });
                break;
            }
            out.extend(rgb);
        }
    }
    out
}
fn demand(key: &Key, visible: bool, eta_frames: u16) -> Demand {
    Demand {
        key: key.clone(),
        visible,
        eta_frames,
        screen_pixels: 900,
    }
}
fn proof(path: Option<&FsPath>) {
    let (gva, encoded_gvi, parent) = fixture();
    let mut tap = Tap::new(Config {
        encoded_bytes: 64 << 10,
        resident_bytes: 2 * 32 * 32 * 4,
        texture_side: 32,
        conversions_per_pump: 1,
    })
    .unwrap();
    tap.add_gva(1, &gva).unwrap();
    tap.add_gvi(2, &encoded_gvi, parent).unwrap();
    let plain = tap.state(1, &[]).unwrap();
    let normal = tap.state(2, &[("signal", "normal")]).unwrap();
    let alert = tap.state(2, &[("signal", "alert")]).unwrap();
    let mut physics = PhysicsSystem::new();
    let id = CellId(27);
    let mut body = PhysicsState::new(1.);
    body.velocity = Point3D::new(0.8, 0., 0.);
    physics.gravity = Point3D::zero();
    physics.register(id, body);
    let model = mesh(2);
    let binding = Binding::new(&model).unwrap();
    let local = model.vertices[0].position;
    let fallback = paint(
        &binding
            .view(&tap, &physics.states[&id], [0.; 3], &normal)
            .unwrap(),
    );
    let forecast = Demand::approaching(alert.clone(), 3.5, 3., 2., 8, 900).unwrap();
    assert_eq!(forecast.eta_frames, 2);
    let first = tap
        .pump(&[forecast.clone(), demand(&normal, true, 0)])
        .unwrap();
    assert!(tap.texture(&normal).is_some() && tap.texture(&alert).is_none() && first.deferred == 1);
    let before = physics.states[&id].clone();
    let view = binding
        .view(&tap, &physics.states[&id], [0.; 3], &normal)
        .unwrap();
    assert_eq!(view.placement.translation(), [0.; 3]);
    let normal_png = paint(&view);
    let normal_reference = tap.texture(&normal).unwrap().rgba.clone();
    assert_ne!(normal_png, fallback);
    assert_eq!(physics.states[&id], before);
    let prefetched = tap.pump(&[forecast, demand(&normal, true, 0)]).unwrap();
    assert!(tap.texture(&alert).is_some() && prefetched.rasterized == 2);
    assert_ne!(
        tap.texture(&alert).unwrap().rgba,
        tap.texture(&normal).unwrap().rgba
    );
    physics.tick(0.5);
    let moved = physics.states[&id].clone();
    let expected = moved.position.x;
    let view = binding
        .view(&tap, &physics.states[&id], [0.; 3], &alert)
        .unwrap();
    assert_eq!(view.placement.translation(), [expected, 0., 0.]);
    assert!((expected - 0.4).abs() < 1e-6);
    let alert_png = paint(&view);
    assert_ne!(normal_png, alert_png);
    assert_eq!(physics.states[&id], moved);
    assert_eq!(model.vertices[0].position, local);
    let result = tap
        .pump(&[demand(&plain, true, 0), demand(&alert, true, 0)])
        .unwrap();
    assert!(
        tap.texture(&normal).is_none()
            && tap.texture(&alert).is_some()
            && tap.texture(&plain).is_some()
    );
    assert_eq!(tap.texture(&plain).unwrap().rgba, normal_reference);
    assert_eq!(result.evicted, 1);
    assert_eq!(result.resident_bytes, 8192);
    if let Some(folder) = path {
        std::fs::create_dir_all(folder).unwrap();
        for (filename, contents) in [
            ("panel.gva", gva),
            ("panel.gvi", encoded_gvi),
            ("fallback.ppm", fallback),
            ("normal.ppm", normal_png),
            ("alert.ppm", alert_png),
        ] {
            std::fs::write(folder.join(filename), contents).unwrap();
        }
    }
    println!(
        "PASS: native GVA, two certified GVI states, one-frame predictor budget, 8192 resident RGBA bytes, 1 eviction, exact read-only RUGID body/mesh, translated panel x={expected:.3}"
    );
}
fn main() {
    let p = std::env::args_os().nth(1).map(std::path::PathBuf::from);
    proof(p.as_deref());
}
#[test]
fn native_assets_position_and_residency() {
    proof(None);
}

#[test]
fn fails_closed_on_invalid_native_media_and_geometry() {
    let (gva, gvi, parent) = fixture();
    let mut tap = Tap::new(Config {
        encoded_bytes: 64 << 10,
        resident_bytes: 4096,
        texture_side: 32,
        conversions_per_pump: 1,
    })
    .unwrap();
    assert!(tap.add_gva(1, &gva[..gva.len() - 1]).is_err());
    assert!(tap.add_gvi(2, &gvi, ParentBinding([0; 32])).is_err());
    assert_eq!(tap.stats().encoded_bytes, 0);
    tap.add_gva(1, &gva).unwrap();
    tap.add_gvi(2, &gvi, parent).unwrap();
    assert!(tap.add_gva(1, &gva).is_err());
    assert!(tap.state(1, &[("signal", "alert")]).is_err());
    assert!(tap.state(2, &[("signal", "unknown")]).is_err());
    let mut model = mesh(1);
    model.indices[0] = 1000;
    assert!(Binding::new(&model).is_err());
    model.indices[0] = 0;
    model.vertices[0].uv[0] = f32::NAN;
    assert!(Binding::new(&model).is_err());
}

#[test]
fn prediction_and_eviction_are_stable_under_permuted_demands() {
    let (gva, _, _) = fixture();
    let run = |reverse: bool| {
        let mut tap = Tap::new(Config {
            encoded_bytes: 64 << 10,
            resident_bytes: 8192,
            texture_side: 32,
            conversions_per_pump: 2,
        })
        .unwrap();
        let keys: Vec<_> = (0..6)
            .map(|i| {
                tap.add_gva(i, &gva).unwrap();
                tap.state(i, &[]).unwrap()
            })
            .collect();
        assert!(Demand::approaching(keys[0].clone(), 1., 2., 0.5, 10, 1).is_none());
        let mut initial: Vec<_> = keys.iter().map(|k| demand(k, false, 3)).collect();
        initial.push(demand(&keys[4], true, 0));
        if reverse {
            initial.reverse();
        }
        tap.pump(&initial).unwrap();
        assert!(tap.texture(&keys[4]).is_some() && tap.texture(&keys[0]).is_some());
        let mut next = vec![
            demand(&keys[4], true, 0),
            demand(&keys[5], true, 0),
            demand(&keys[3], false, 1),
        ];
        if reverse {
            next.reverse();
        }
        for _ in 0..120 {
            tap.pump(&next).unwrap();
        }
        assert!(tap.texture(&keys[4]).is_some() && tap.texture(&keys[5]).is_some());
        assert_eq!(tap.stats().rasterized, 3);
        let ids = keys
            .iter()
            .filter(|k| tap.texture(k).is_some())
            .map(Key::asset)
            .collect::<Vec<_>>();
        (tap.stats(), ids)
    };
    assert_eq!(run(false), run(true));
}

#[test]
fn repeated_visual_lookahead_does_not_change_physics_trajectory() {
    let (gva, gvi, parent) = fixture();
    let mut tap = Tap::new(Config {
        encoded_bytes: 64 << 10,
        resident_bytes: 8192,
        texture_side: 32,
        conversions_per_pump: 1,
    })
    .unwrap();
    tap.add_gva(1, &gva).unwrap();
    tap.add_gvi(2, &gvi, parent).unwrap();
    let a = tap.state(2, &[("signal", "normal")]).unwrap();
    let b = tap.state(2, &[("signal", "alert")]).unwrap();
    let model = mesh(2);
    let binding = Binding::new(&model).unwrap();
    let mut control = PhysicsSystem::new();
    let mut visual = PhysicsSystem::new();
    let id = CellId(4);
    for system in [&mut control, &mut visual] {
        let mut body = PhysicsState::new(2.);
        body.velocity = Point3D::new(2., -1., 1.);
        system.register(id, body);
    }
    for tick in 0..1200 {
        control.tick(1. / 120.);
        visual.tick(1. / 120.);
        let (current, next) = if tick / 40 % 2 == 0 {
            (&a, &b)
        } else {
            (&b, &a)
        };
        tap.pump(&[demand(current, true, 0), demand(next, false, 3)])
            .unwrap();
        let view = binding
            .view(&tap, &visual.states[&id], [0.01, 0.02, 0.03], current)
            .unwrap();
        assert!(view.texture.is_some());
        assert_eq!(visual.states[&id], control.states[&id]);
    }
    assert_eq!(
        (
            tap.stats().rasterized,
            tap.stats().evicted,
            tap.stats().resident_bytes
        ),
        (2, 0, 8192)
    );
}
