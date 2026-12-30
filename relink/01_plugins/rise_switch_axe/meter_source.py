"""Generate the local Switch Axe GUI layers and color timelines.

Use empty space in the same atlas as the scroll and buttons. Each layer
gets a clamped gutter so bilinear sampling of the narrow gauge is stable.
"""
from pathlib import Path
from PIL import Image
import struct
from .mechanics import SOURCE, table

GUI='gui/04_quest/hud/s_axe.gui.430033'
UVS='gui/70_uvsequence/s_axe.uvs.7'
TEX='gui/80_texture/hud1_iam.tex.28'
PANEL='pnl_S_Axe'


def material():
    from build_scroll_hud import RISE_PAK,read_dump,RiseGui,UvsFile,decode_rise_texture
    folder=SOURCE/'mechanics'
    folder.mkdir(parents=True,exist_ok=True)
    missing=[p for p in (GUI,UVS,TEX) if not (folder/Path(p).name).is_file()]
    if missing:
        for name,b in read_dump(RISE_PAK.parent,missing).items():
            (folder/Path(name).name).write_bytes(b)
    gui,uvs,tex=[(folder/Path(k).name).read_bytes() for k in (GUI,UVS,TEX)]
    uv=UvsFile()
    uv.read(uvs,7)
    if uv.textures[0].path.lower()+'.28'!=TEX:raise ValueError('Unexpected Switch Axe atlas')
    return RiseGui(gui),uv,decode_rise_texture(tex)


def build(run):
    from build_scroll_hud import sample
    from rise_sharpness_fx import c_string,u32,u64,wide_string
    from rise_shared_wire.scroll_tiles import write_tiles
    g,uv,source=material()
    sep='static const unsigned char scroll_pixels[] = {'
    prefix,pixels=(run/'scroll.h').read_text(encoding='utf8').split(sep)
    raw=bytes(map(int,pixels.split('};')[0].strip().rstrip(',').split(',')))
    atlas=Image.frombytes('RGBA',(560,384),raw)
    if atlas.crop((0,148,560,384)).getbbox():raise ValueError('HUD atlas overlap')
    layers=[]
    head=[]
    def color(node,key='Color'):
        off=node[key]
        return tuple(g.data[off:off+4])
    def packed(rgba):
        return '0x%08xu'%int.from_bytes(bytes(round(x) for x in rgba),'little')
    def geometry(panel,name):
        node=g.children(panel)[name]
        x,y=g.position(node)
        if panel!=PANEL:
            px,py=g.position(g.children(PANEL)[panel])
            x+=px
            y+=py
        w,h=g.size(node)
        anchor=c_string(g.data,node['ControlPoint'])
        if anchor=='LeftCenter':y-=h*.5
        elif anchor!='LeftTop':raise ValueError((name,anchor))
        return node,(x,y,w,h)
    def timeline(panel,name,label):
        data=g.data
        t=u64(data,g.panels[panel]+40)
        a,=[p for i in range(u32(data,t+4)) if wide_string(data,u64(data,(p:=u64(data,t+8+8*i))+24))==name]
        length=struct.unpack_from('<f',data,a+48)[0]
        if length<0 or length!=int(length):raise ValueError(name)
        return int(length),g.clip(panel,name,length)[label]
    def colors(id,panel,child,clip):
        n,tracks=timeline(panel,clip,child)
        base=color(g.children(panel)[child])
        keys=[tuple(sample(tracks,'Color.'+ch,i,base[c]) for c,ch in enumerate('rgba'))
              for i in range(max(1,n))]
        head.append(f'static const Word sa_{id}[]={{'+','.join(map(packed,keys))+'};')
        layers.append([id,panel,child,clip,n,'','','','','',packed(keys[0]),packed(keys[n//2])])
    colors('amp','pnl_OutsideEffect','tex_OutsideEffect','MAX')
    colors('warn','pnl_OutsideEffect','tex_OutsideEffect','DANGER')
    colors('flash','pnl_InsideGauge','rect_InsideGauge','FLASHING')
    colors('low','pnl_InsideGauge','rect_InsideGauge','HALF_OR_LESS')
    colors('buff','pnl_BuffIcon','tex_BuffIcon','DEFAULT')
    def floats(numbers):
        return ','.join(f'{n:.8f}f' for n in numbers)
    def rect(id,panel,child,key='Color'):
        node,xywh=geometry(panel,child)
        rgba=color(node,key)
        head.append(f'static const struct SaMeterRect sa_{id}={{'+floats(xywh)+','+packed(rgba)+'};')
        layers.append([id,panel,child,'','',*xywh,'',packed(rgba),''])
        return xywh
    rect('bed',PANEL,'rect_InsideGauge_Base')
    rect('fuel','pnl_InsideGauge','rect_InsideGauge')
    outer=rect('rim','pnl_OutsideGauge','rect_OutsideGauge','ColorLeft')
    _,tints=timeline('pnl_OutsideGauge','BUFF','rect_OutsideGauge')
    ends=[[sample(tints,'Color'+end+'.'+ch,0,255) for ch in 'rgb'] for end in ('Left','Right')]
    x,y,line=2,150,0
    def sprite(id,panel,child,gradient=False):
        nonlocal x,y,line
        node,xywh=geometry(panel,child)
        pattern=node['UVPatternNo']
        uvrect=uv.sequences[node['UVSequenceNo']].patterns[pattern]
        art=source.crop(tuple(round(512*v) for v in (uvrect.left,uvrect.top,uvrect.right,uvrect.bottom)))
        w,h=art.size
        if gradient:
            for col in range(w):
                progress=(xywh[0]+xywh[2]*(col+.5)/w-outer[0])/outer[2]
                progress=max(0.,min(1.,progress))
                rgb=tuple(round(a+(b-a)*progress) for a,b in zip(*ends))
                for row in range(h):
                    art.putpixel((col,row),(*rgb,art.getpixel((col,row))[3]))
        if x+w+2>atlas.width:
            x,y,line=2,y+line+4,0
        if y+h+2>atlas.height:raise ValueError('HUD atlas full')
        atlas.paste(art,(x,y))
        for x0,x1,dx in [(0,1,-1),(0,w,0),(w-1,w,w)]:
            for y0,y1,dy in [(0,1,-1),(0,h,0),(h-1,h,h)]:
                if dx or dy:atlas.paste(art.crop((x0,y0,x1,y1)),(x+dx,y+dy))
        coords=(x/560,y/384,(x+w)/560,(y+h)/384)
        rgba=packed(color(node))
        head.append(f'static const struct SaMeterLayer sa_{id}={{'+floats((*xywh,*coords))+','+rgba+'};')
        layers.append([id,panel,child,'BUFF' if gradient else '',0,*xywh,pattern,rgba,''])
        x+=w+4
        line=max(line,h)
    sprite('halo','pnl_OutsideEffect','tex_OutsideEffect')
    sprite('mask','pnl_OutsideGauge','tex_OutsideGauge_mask')
    sprite('gold','pnl_OutsideGauge','tex_OutsideGauge_mask',True)
    sprite('base','pnl_OutsideGauge','tex_OutsideGauge_Base')
    for id,name in [('axe','Axe'),('blade','Slash'),('left','InsideGauge_L'),('center','InsideGauge_C'),
                    ('right','InsideGauge_R'),('point','Point')]:
        sprite(id,PANEL,'tex_'+name)
    sprite('arrows','pnl_BuffIcon','tex_BuffIcon')
    table('HUD图层.csv','名称 面板 节点 动画 周期帧 X Y 宽 高 UV图案 起始ABGR 中间ABGR',layers)
    (run/'sa_meter.h').write_text('\n'.join(head)+'\n',encoding='ascii')
    write_tiles(prefix+sep+','.join(map(str,atlas.tobytes()))+'};\n',run/'std_scroll_tiles.h')

