"""Materialize byte-identical evidence files omitted for transport; no overwrites."""
from pathlib import Path
import hashlib,shutil,json
def restore():
    root=Path(__file__).resolve().parent;aliases=json.loads((root/'evidence-aliases.json').read_text())
    for rel,(canonical,digest) in aliases.items():
        dst=(root/rel).resolve();src=(root/canonical).resolve()
        assert root in dst.parents and root in src.parents
        assert hashlib.sha256(src.read_bytes()).hexdigest()==digest
        if dst.exists():assert hashlib.sha256(dst.read_bytes()).hexdigest()==digest
        else:dst.parent.mkdir(parents=True,exist_ok=True);shutil.copyfile(src,dst)
if __name__=='__main__':restore()
