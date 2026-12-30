"""Extract Switch Charger 50:3's actual PlayerMaterialParts tracks."""
from pathlib import Path
import struct

def prepare_rim(run,scene):
    from sunbreak_fx import DUMP,read_dump
    from file_handlers.clip.clip_file import ClipFile
    layer=list(scene.layers())[1][1]
    if ('TypeNoDraw' not in layer or layer['PtBehavior']['behaviorString']!='snow.MeshMaterialEffectEvent'
        or [(g['name'],1 in g['indices']) for g in scene.document['groups']]!=
          [('ワイヤーリロード',True),('リロード',False)]):
        raise ValueError('Unexpected Switch Charger material')
    props={p['behaviorProperty']:p['variable'] for p in layer['PtBehavior']['properties']}
    name=bytes(props['_materialChangeClip']['data']).decode('utf-16le').rstrip('\0')+'.43'
    life=[layer['Life'][k][0] for k in ('AppearFrame','KeepFrame','VanishFrame')]
    if (props['_partsEnable']['data']!=[128,0,0,0] or props['_loopClip']['value']
        or life!=[0,30,20] or name!='vfx/clip/clip_pl/clip_0004_pl_01_0002.clip.43'):
        raise ValueError('Check weapon bit, CLIP and lifetime')
    clip=ClipFile()
    clip.read(read_dump(DUMP,[name])[name])
    raw=clip.parsed
    tracks={p.name:p for p in raw.properties}
    if (raw.header.total_frame!=sum(life) or raw.nodes[-1].name!='PlayerMaterialParts'
        or not {'_RimEmissive','_Color'}.issubset(tracks)):
        raise ValueError('Unknown material track')
    def samples(k,frames):
        keys=tracks[k].keys
        if ([p.frame for p in keys]!=frames or
                any(p.interpolation_type!=2 or p.interpolation_ref for p in keys[:-1])):
            raise ValueError('Unexpected material interpolation '+k)
        return [struct.unpack('<d',struct.pack('<II',p.raw0,p.raw1))[0] for p in keys]
    color=[samples(k,[0,50]) for k in 'xyzw']
    if any(first!=last for first,last in color):raise ValueError('Animated rim colour')
    times=[0,3,9,50]
    rows=zip(times,*(samples(k,times) for k in ('_Blur','_Intensity','_Blend')),strict=True)
    with (Path(run)/'sa_rim.h').open('w',encoding='ascii') as h:
        print('static const ReVec sa_rim_color={%.9f,%.9f,%.9f};'%tuple(c[0] for c in color[:3]),file=h)
        print('static const float sa_rim_keys[4][4]={',file=h)
        for row in rows:print('{%.9f,%.9f,%.9f,%.9f},'%row,file=h)
        print('};',file=h)
