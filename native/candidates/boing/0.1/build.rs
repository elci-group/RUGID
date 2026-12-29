use std::{env, process::Command, path::PathBuf};
fn main() {
    let out = PathBuf::from(env::var_os("OUT_DIR").unwrap());
    let obj = out.join("boing.o");
    for f in ["boing.h", "boing.cpp"] { println!("cargo:rerun-if-changed={f}"); }
    for key in ["CXX", "AR"] { println!("cargo:rerun-if-env-changed={key}"); }
    assert!(Command::new(env::var("CXX").unwrap_or_else(|_| "c++".into()))
        .args(["-std=c++17","-O3","-fPIC","-fno-exceptions","-fno-rtti","-c","boing.cpp","-o"])
        .arg(&obj).status().unwrap().success());
    assert!(Command::new(env::var("AR").unwrap_or_else(|_| "ar".into()))
        .arg("rcs").arg(out.join("libboing.a")).arg(obj).status().unwrap().success());
    println!("cargo:rustc-link-search=native={}",out.display());
    println!("cargo:rustc-link-lib=static=boing");
    println!("cargo:rustc-link-lib=m");
}
