# the icon: a block cut out of the ground
from PIL import Image, ImageDraw

def draw(n):
    s=16; im=Image.new('RGBA',(s,s),(0,0,0,0)); p=im.load()
    L=[(76,122,42),(76,122,42),(106,74,51),(106,74,51),(138,86,50),(138,86,50),(89,104,109),(89,104,109),(52,66,74)]
    top=[6,6,5,5,5,3,3,3,4,4,4,5,5,6,6,6]
    for x in range(1,15):
        for y in range(top[x],15):
            i=min(len(L)-1,(y-top[x])*9//(15-top[x])); c=L[i]
            if (x*7+y*3)%11==0: c=tuple(min(255,v+16) for v in c)
            p[x,y]=c+(255,)
    for x in range(10,13):
        for y in range(1,4):
            if y<top[x]-0: p[x,y]=(243,185,29,255)
    return im.resize((n,n),Image.NEAREST)
draw(64).save('icon.png'); sz=[16,32,48,64,128,256]; draw(256).save('../app/icon.ico',sizes=[(a,a) for a in sz],append_images=[draw(a) for a in sz[:-1]])
