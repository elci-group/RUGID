import bpy
from pathlib import Path
D=Path(__file__).parent
bpy.ops.wm.open_mainfile(filepath=str(D/'TEEF-F1-1998-Pistachio-Ink.blend'));s=bpy.context.scene;s.frame_set(1);s.render.filepath=str(D/'F1-1998-hero.jpg')
bpy.ops.render.render(write_still=True)
