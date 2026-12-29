import sys
from PIL import Image
w,o=sys.argv[1:3]; s=Image.open(w+'/sheet.png').convert('RGBA'); n=open(w+'/names.txt').read().split('\n'); print(s.size, s.getpixel((2,2)))
prev=Image.new('RGBA',(13*150,230),(24,27,35,255))
for i,k in enumerate(n):
    big=s.crop((i*256,0,i*256+256,256)); sm=s.crop((i*256,256,i*256+256,512)); ims=[]
    for z in(256,128,96,64,48,40,32,24,20,16): ims.append((sm if z<=24 else big).resize((z,z),Image.LANCZOS) if z<256 else big)
    ims[0].save(f'{o}/{k}.ico',format='ICO',sizes=[(x.width,x.width) for x in ims],append_images=ims[1:])
    prev.alpha_composite(big.resize((120,120),Image.LANCZOS),(i*150+15,8)); prev.alpha_composite(ims[4],(i*150+15,140)); prev.alpha_composite(ims[7],(i*150+75,150)); prev.alpha_composite(ims[9],(i*150+110,154))
prev.save(w+'/preview.png')
