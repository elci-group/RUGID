import zlib,glob,collections,struct,os,hashlib
s=0;models=0
for p in sorted(glob.glob('/tmp/picc-cycle/*.meshz')):
 data=open(p,'rb').read();n,sz,crc=struct.unpack_from('<III',data,8);raw=zlib.decompress(data[20:]);assert len(raw)==sz==n*68 and zlib.crc32(raw)==crc
 counts=collections.Counter((raw[i],raw[i+5])for i in range(0,len(raw),68))
 window=sum(v for (r,l),v in counts.items()if r==79); taggedWindow=sum(v for (r,l),v in counts.items()if r==79 and l>0);lamp=sum(v for (r,l),v in counts.items()if r==86)
 print(os.path.basename(p),n,window,taggedWindow,lamp,hashlib.sha256(data).hexdigest())
 assert taggedWindow==0;s+=window;models+=1
p='/tmp/powertrain-oem-2828/donor/mini.triz';raw=zlib.decompress(open(p,'rb').read()[20:]);c=collections.Counter((raw[i],raw[i+5],raw[i+6])for i in range(0,len(raw),92)if raw[i+5]&3==1)
assert c=={(74,1,31):1960,(74,1,38):1284}
print('21 VFLEET count',models,'role79 triangles',s,'MINI glass flags',c)
