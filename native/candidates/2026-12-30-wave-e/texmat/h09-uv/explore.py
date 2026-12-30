import os,sys,numpy as np
from pathlib import Path
from collections import Counter
PIPE=Path(os.environ.get('H09_PIPELINE_ROOT','/tmp/teef-character-pipeline-v01'));sys.path.insert(0,str(PIPE));import audit
MERGE=Path(os.environ.get('H09_MERGE_ROOT','/tmp/sol-merge-1515'));data=(MERGE/'source-assets/humans/human-09.thm').read_bytes();mats,lods=audit.read(data)
CHAR=Path(os.environ.get('H09_CHARACTER_ROOT','/tmp/teef-character-rebuild-v02'));D=CHAR/'reference';ns={'__file__':str(D/'franchise.py')};exec((D/'franchise.py').read_text().split('def material(')[0].replace('import bpy','').replace('from mathutils import Vector',''),ns)
name,height,shape,outfit,hair,shoes,age,mass,strength,detail=ns['roster'][8];ethnicity,sex=shape.split('-');morph=ns['morph'];c=ns['base'].copy()+(1-age)*morph(shape+'-young')+age*morph(shape+'-old')+strength*morph('universal-'+sex+'-young-'+mass)
for d,a in detail.items():c+=a*morph(d)
for side in ('l','r'):
 for n,f0 in [(1,.46),(2,.65),(3,.45)]:c+=f0*morph(side+'-eye-height'+str(n)+'-incr')
vals=c[ns['bodyids'],1];scale=height/(vals.max()-vals.min());lo=vals.min();c[:,1]-=lo;m=c*scale*10000
