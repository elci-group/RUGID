from pathlib import Path
with open('labels.h','w') as h:
 for f in sorted(Path('.').glob('*.raw')):
  h.write('static const unsigned char rt_'+f.stem+'[]={\n')
  b=f.read_bytes()
  for i in range(0,len(b),100):h.write(','.join(map(str,b[i:i+100]))+',\n')
  h.write('};\n')
