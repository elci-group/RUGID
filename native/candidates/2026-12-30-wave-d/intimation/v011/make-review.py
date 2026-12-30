from PIL import Image,ImageDraw,ImageFont
import io,subprocess,pathlib
def font(n,b=False):
 return ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans'+('-Bold' if b else '')+'.ttf',n)
def frame(t):
 b=subprocess.check_output(['ffmpeg','-v','error','-ss',str(t),'-i','RUGID-Work-Motion-0.11.mp4','-frames:v','1','-f','image2pipe','-vcodec','png','-threads','1','-'])
 return Image.open(io.BytesIO(b)).convert('RGB')
W=1410;out=Image.new('RGB',(W,850),'#152327');d=ImageDraw.Draw(out)
d.text((30,18),'RUGID  /  Moving a parcel',font=font(34,True),fill='#f4f5ed');d.text((32,66),'0.11   •   Actual native frames   •   Fixed cameras   •   Two original Teef characters',font=font(17),fill='#b3d3c6')
items=[(.4,'01   Rest','The table owns the box.'),(1.6,'02   Reach','One hand leads the other.'),(2.78,'03   Lift','Both sides are held before it rises.'),(8+4.15,'04   Transfer','The hands follow the same object.'),(8+5.50,'05   Set down','The tabletop takes the load back.'),(8+7.05,'06   Withdraw','The hands leave; the box stays.')]
for i,(t,title,desc) in enumerate(items):
 x=30+(i%3)*454;y=115+(i//3)*318
 im=frame(t);im=im.crop((208,50,1088,654));im.thumbnail((438,236),Image.Resampling.LANCZOS);ox=x+(437-im.width)//2
 d.rounded_rectangle((x,y,x+437,y+292),radius=11,fill='#26373b');out.paste(im,(ox,y+1));d.text((x+12,y+238),title,font=font(18,True),fill='#eceee9');d.text((x+12,y+264),desc,font=font(14),fill='#bbd4cb')
d.text((32,768),'What changed: the upper trunk and two shoulders can move differently; each hand meets the displayed parcel face.',font=font(17),fill='#e3ede5')
d.text((32,800),'Demonstrated at a fixed bench. Not an anatomical scapula rig, force-calibrated hand grasp, trolley system or live PS4 capture.',font=font(15),fill='#adc4bd')
out.save('RUGID-Work-Motion-0.11-Review.png',optimize=True)
