#!/usr/bin/env python3
"""Run the production RTS reader against independently corrupted fixtures."""
import os, pathlib, struct, subprocess, sys, tempfile
binary, fixture=(pathlib.Path(x).resolve() for x in sys.argv[1:3])
data=fixture.read_bytes()
assert data[:4]==b"RTS2"
env=dict(os.environ, EGL_PLATFORM="surfaceless", LIBGL_ALWAYS_SOFTWARE="1",
         MESA_GLES_VERSION_OVERRIDE="2.0", MESA_SHADER_CACHE_DISABLE="true")
def set4(at,x):
    return data[:at]+struct.pack("<I",x)+data[at+4:]
head=8+1024
vc=struct.unpack_from("<I",data,head+4)[0]
ibytes=head+12+20*vc
tests=[
 ("bad-version",b"ZZZZ"+data[4:],"SCENE_VERSION"),
 ("bad-alpha",data[:11]+b"\0"+data[12:],"SCENE_BLEND_UNSUPPORTED"),
 ("bad-batch-count",set4(4,4097),"SCENE_BATCH_COUNT"),
 ("invalid-index",data[:ibytes]+b"\xff\xff"+data[ibytes+2:],"SCENE_RUST_MESH_VALIDATION"),
 ("nonfinite",set4(head+12,0x7fc00000),"SCENE_RUST_MESH_VALIDATION"),
 ("overflow",set4(head+4,0xffffffff),"SCENE_INVALID_OPAQUE_BATCH"),
 ("truncated",data[:-1],"SCENE_TRUNCATED_BATCH"),
 ("extra-byte",data+b"\0","SCENE_TRAILING_BYTES"),
]
with tempfile.TemporaryDirectory(prefix="tough-static-negative-") as tmp:
    p=pathlib.Path(tmp)/"input.rts"
    for name, blob, code in tests:
        p.write_bytes(blob)
        r=subprocess.run([binary,"--scene",p,"--frames","1"],env=env,capture_output=True,timeout=20)
        assert r.returncode==1 and code.encode() in r.stderr,(name,r.returncode,r.stdout,r.stderr)
        assert b"STATIC_REHEARSAL_PASSED" not in r.stdout
        print(name,code)
