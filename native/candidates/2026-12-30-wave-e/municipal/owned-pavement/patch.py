from pathlib import Path
import hashlib,difflib
S=Path('/tmp/hackney-luminar-p0-stage/dist/game.js')
s=S.read_text()
assert hashlib.sha256(S.read_bytes()).hexdigest()=='c63b8498bd6859f5f2f33158c8ab7d906d4f83eed3ce483a8823029f3844614f'
def change(old,new):
 global s
 assert s.count(old)==1,old
 s=s.replace(old,new)
s="import {prepareStopPreview} from './stop-preview.mjs';\nlet stopPreviewMesh=null;\n"+s
change("world=chunkMesh(wb);if(!meta.terrain?.values)indexGround(wb);","world=chunkMesh(wb);if(new URLSearchParams(location.search).get('stopAudit')==='1'){try{const q=await prepareStopPreview(wb,true);stopPreviewMesh=mesh(q.geometry);window.__stopPreview={status:q.status,rows:q.rows,triangleCount:stopPreviewMesh.n/3};}catch(e){window.__stopPreview={status:'held',reason:String(e)};console.warn(e)}}if(!meta.terrain?.values)indexGround(wb);")
change("draw(world);if(!opt.skipUI)window.__visibleActors","draw(world);if(stopPreviewMesh&&!opt.skipUI)draw(stopPreviewMesh);if(!opt.skipUI)window.__visibleActors")
Path('game-preview.mjs').write_text(s)
Path('browser-entrypoint.patch').write_text(''.join(difflib.unified_diff(S.read_text().splitlines(True),s.splitlines(True),fromfile='game.js',tofile='game.js')))
