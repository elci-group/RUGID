from PIL import Image,ImageDraw,ImageFont
import gzip
im=[[]for _ in range(2)]
for i,id in enumerate(['A','B']):
 for kind in ['legacy','sided']:
  with gzip.open(kind+'-'+id+'.ppm.gz','rb')as f: im[i].append(Image.open(f).convert('RGB'))
out=Image.new('RGB',(1260,851),'#101923');dr=ImageDraw.Draw(out);ft=lambda x:ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf',x)
dr.text((20,10),'LUMINAR DLT 0.7 · SIDED INCIDENT LIGHT',font=ft(28),fill='#f0f6fa')
dr.text((20,48),'Same native camera, source flux, ray paths and depth · only diffuse receiver-side ownership changed',font=ft(16),fill='#a8c7d5')
for i,row in enumerate(im):
 y=80+i*370
 for j,p in enumerate(row):
  x=12+625*j;dr.text((x,y),'Camera '+['A','B'][i]+' · '+['0.6 combined incident (front + back)','0.7 sided incident'][j],font=ft(17),fill='#bcebdc' if j else '#d2e1e9');out.paste(p.resize((610,343),Image.Resampling.LANCZOS),(x,y+25))
dr.text((20,817),'70,113 / 431,040 changed geometry pixels · 0 background changes · old frame A matches DLT 0.6 exactly',font=ft(15),fill='#adf1d1')
out.save('DLT07-native-comparison.jpg',quality=87)
