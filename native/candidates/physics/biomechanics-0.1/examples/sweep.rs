use lab::biomechanics::*;
fn main() {
    println!("height_m,mass_kg,shove_ns,seconds,com_height_m,peak_strain,final_speed_m_s,standing");
    for h in [1.5, 1.8, 2.0] {
        for m in [55., 75., 100.] {
            for j in [0., 3., 10., 20., 40.] {
                let mut b = Body::new(h, m, V::zeros()).unwrap();
                let t = b.standing();
                let mut peak = 0f32;
                for i in 0..720 {
                    if i == 240 {
                        b.impulse(Joint::Chest, V::x() * j).unwrap();
                    }
                    let r = b.step(&t, &[Plane::default()]).unwrap();
                    peak = peak.max(r.max_strain);
                    if i == 719 {
                        println!(
                            "{h},{m},{j},6,{},{peak},{},{}",
                            r.com.y,
                            r.velocity.norm(),
                            r.com.y > 0.5 * h
                                && r.margin.is_some_and(|x| x > 0.)
                                && r.velocity.norm() < 0.05
                        );
                    }
                }
            }
        }
    }
}
