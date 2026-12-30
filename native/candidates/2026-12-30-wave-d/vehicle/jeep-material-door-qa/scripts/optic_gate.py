from pathlib import Path
import os,tempfile,struct,zlib,subprocess
R=Path(__file__).resolve().parents[1];p=R/'native/JeepWrangler.optz';ok=lambda q:subprocess.run([str(R/'native/probe-optic'),str(q)],capture_output=True).returncode
assert ok(p)==0;src=p.read_bytes()
with tempfile.TemporaryDirectory() as td:
 out=Path(td)/'fixture.optz'
 for label,data in [('short',src[:-1]),('badmagic',b'!' +src[1:]),('badcrc',src[:16]+bytes([src[16]^1])+src[17:]),('trailing',src+b'!')]:
  out.write_bytes(data);assert ok(out)==3;print(label,'rejected')
 blob=bytearray(zlib.decompress(src[20:]));blob[0]=blob[0]^1;crc=zlib.crc32(blob);out.write_bytes(src[:16]+struct.pack('<I',crc)+zlib.compress(blob,9));assert ok(out)==3;print('repacked, different role/consistent CRC rejected by expected source PIN')
