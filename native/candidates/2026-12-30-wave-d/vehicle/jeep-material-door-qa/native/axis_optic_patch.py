# Stored standalone optic records use the same legacy local basis as the preserved donor.
# Reflect them at draw exactly as the base model; never alter lateral sign globally.
from pathlib import Path
r=Path(__file__).resolve().parent
s=(r/'optic-test.cpp').read_text().replace('V{2.24f,1.15f,.633f}:V{4.8f,1.72f,3.40f}','V{2.24f,1.15f,-.633f}:V{4.8f,1.72f,-3.40f}').replace('V{1.62f,.968f,.4066f}','V{1.62f,.968f,-.4066f}').replace('t.p[i][1],t.p[i][2]}','t.p[i][1],-t.p[i][2]}').replace('f->tri(v(0),v(1),v(2),160','f->tri(v(0),v(2),v(1),160')
(r/'optic-adapter/optic-test.cpp').write_text(s)
