use lab::biomechanics::*;
fn main() {
    let mut b = Body::new(1.8, 75., V::zeros()).unwrap();
    let intent = b.standing();
    let now = std::time::Instant::now();
    for i in 0..12000 {
        let r = b.step(&intent, &[Plane::default()]).unwrap();
        if [0, 119, 599, 1199, 11999].contains(&i) {
            println!(
                "{i} {:?} {:?} {} {} {:?}",
                r.com, r.velocity, r.max_strain, r.contact_mask, r.margin
            )
        }
    }
    println!(
        "us/tick {} bytes {}",
        now.elapsed().as_secs_f64() * 1e6 / 12000.,
        std::mem::size_of::<Body>()
    );
}
