"""Read MOT timelines and local Switch Wwise banks. No source bank goes into the mod."""
from pathlib import Path
import sys,struct,json
from source_sa import HERE,ROOT,extract,table
for d in ('rathian_ride/tools','mhw_ls_rebuild/tools','sharpness_hud'):
    sys.path.append(str(HERE.parent/d))
from build_weapon_audio import MHR_MOTION_FORMAT_CODEC as codec,nodes
from stage_cb_source_audio import parse_bank,WWISER,fields,hierarchy,parameters,bank_media
from ground_data import MOTIONS
WEAPON='pl_wp_s_axe_'
WIRE='pl_wire_action'
BANKS=['init',WEAPON+'com',WEAPON+'com_khk',WIRE]
MEDIA=[WEAPON+x for x in ('com','epv','epv_khk','oneoff_110')]+[WIRE,WIRE+'_khk']
def source(src,work):
    dest=src/'feedback'
    dest.mkdir(exist_ok=True)
    paths=['sound/asset/pl/pl_wp/s_axe/eventlist/pl_wp_s_axe_'+n+'.wel.11' for n in ('com','epvsp')]
    paths+=['sound/asset/pl/pl_com/eventlist/pl_wire_action.wel.11']
    paths+=['sound/wwise/'+n+'.bnk.2.nsw' for n in BANKS+[m+'_media' for m in MEDIA]]
    if not (dest/'sources.json').exists():
        from build_weapon_audio import RISE_PAK,read_dump
        meta=[]
        for p,b in read_dump(RISE_PAK.parent,paths).items():
            (dest/Path(p).name).write_bytes(b)
            meta.append([p,len(b)])
        (dest/'sources.json').write_text(json.dumps(meta))
    refs={}
    for p in dest.glob('*.wel.11'):
        b=p.read_bytes()
        for i in range(516,len(b),62):
            t,e=struct.unpack_from('<II',b,i)
            if t!=0xffffffff:refs[t]=[e,p.name]
    rows=[];ranges=[]
    for p in [src/'plw_slashaxe_100.motlist.528',*src.glob('wpg*.motlist.528')]:
        doc=codec.parse(p.read_bytes(),label=p.name)
        for s in doc.slots:
            if not s.payload:continue
            for seq in s.payload.value.sequences:
                for n in nodes(seq.clip.root):
                    for prop in n.properties:
                        if prop.name not in ('_TriggerId','_StopTriggerId','EffectId'):continue
                        if prop.name=='EffectId' and prop.keys and str(prop.keys[0].value).startswith('50-'):
                            keys=prop.keys
                            if keys[0].value!=keys[-1].value:
                                # 307 uses two different effects in one track.
                                ranges.extend([p.name.split('.')[0],s.motion_id,k.value,round(k.frame),-1] for k in keys)
                                rows.extend([p.name.split('.')[0],s.motion_id,n.name.split('.')[-1],prop.name,k.frame,str(k.value),'',''] for k in keys)
                                continue
                            assert len(keys)<=2
                            ranges.append([p.name.split('.')[0],s.motion_id,keys[0].value,round(keys[0].frame),round(keys[-1].frame) if len(keys)==2 else -1])
                        for k in prop.keys:
                            v=k.value
                            rows.append([p.name.split('.')[0],s.motion_id,n.name.split('.')[-1],prop.name,k.frame,str(v),*refs.get(v,('',''))])
    table(HERE/'原作数据/音画轨道.csv','库 MOT 轨道 字段 帧 键 Wwise WEL',rows)
    table(DATA/'特效区间.csv','库 MOT 键 起 终',sorted(ranges))
    (dest/'refs.json').write_text(json.dumps(refs))
def effects(src,work):
    from build_weapon_audio import RISE_PAK,read_dump
    from audit_vfx_resources import provider_records
    from build_counter_bursts import read_efx,document_data
    d=src/'feedback'
    d.mkdir(exist_ok=True)
    index=ROOT/'.tools/mhrs_pc/MHR_STM_Release.list'
    paths=[s[12:] for s in index.read_text().splitlines() if '/epv_s-axe/epvs' in s or ('/efd_s-axe/' in s and '.efx.' in s)]
    missing=[s for s in paths if not (d/Path(s).name).exists()]
    if missing:
        for name,b in read_dump(RISE_PAK.parent,missing).items():(d/Path(name).name).write_bytes(b)
    cache=d/'providers.json'
    if not cache.exists() or any('pfb.' in s for s in missing):
        pro={p.name.split('_')[0]:list(provider_records(p,p.read_bytes(),work)) for p in sorted(d.glob('epvs*.pfb*'))}
        cache.write_text(json.dumps(pro))
    pro=json.loads(cache.read_text())
    records=[]
    for name,items in pro.items():
        for x,g,_ in items:
            records.append([name,x['ID'],x['v0'][0] if x['v0'] else '',x['JointName'],x['RelationChildId'],x['Offset'],x['LifeFrame'],x['DelayFrame'],x['LoopFrame'],x['EndType'],g])
    table(DATA/'特效挂点.csv','来源 ID EFX Joint 子对象 偏移 LifeFrame DelayFrame LoopFrame EndType 分组',records)
    life=[]
    for p in sorted(d.glob('efd*.efx.*')):
        doc=document_data(read_efx(p.read_bytes(),str(p)))
        for n in doc['entries']:
            attrs=n['attributes']
            keys={k:v for q in attrs if q['type'] in ('Spawn','Life') for k,v in q['fields'].items()}
            if not keys:continue
            bones=sorted(set(str(q['parent_bone']) for q in attrs if q.get('parent_bone')))
            life.append([p.name,n['index'],n['name'],','.join(bones),*(keys.get(k,'') for k in ('EmitterDelayFrame','SpawnFrame','IntervalFrame','AppearFrame','KeepFrame','VanishFrame'))])
    table(DATA/'特效寿命.csv','EFX 序号 名称 父骨 延时 发射 间隔 出现 保持 消失',life)
    print('provider/emitters',len(records),len(life))


# Skip Movement, FootStep, generic shoulder/settle layers and redundant baked cues.
# Event 2864767711 delegates to an external switch. 3764632180 is a local
# one-off blade substitute, never reported as its resolved WEM.
import csv
from xml.etree import ElementTree as ET
from stage_rise_audio import GU,REQUEST_TYPE
from stage_cb_audio_balance import entries,repack
from import_rise_longsword_audio import write_audio
RESOURCE=r'sound\se\forge\rise_sa\snd_sa'
DATA=HERE/'原作数据'
def graph(d,run,name):
    p=run/(name+'.xml')
    if not p.exists():return parse_bank((d/(name+'.bnk.2.nsw')).read_bytes(),name,run,WWISER)
    return {int(f.get('value')):o for o in ET.parse(p).iter('object') for f in o.findall('field') if f.get('name')=='ulID'}
def leaves(db,i):
    obj=db[i]
    kind=obj.get('name')
    if kind=='CAkSound':return [i]
    if kind=='CAkSwitchCntr':
        nodes=next(fields(x,'NodeID') for x in obj.iter('object') if x.get('name')=='CAkSwitchPackage' and fields(x,'ulSwitchID')==[2016381608])
    else:nodes=fields(obj,{'CAkEvent':'ulActionID','CAkActionPlay':'idExt','CAkRanSeqCntr':'ulChildID'}[kind])
    return [s for j in nodes for s in leaves(db,j)]
if __name__=='__main__':
    src,work=map(Path,sys.argv[1:])
    source(src,work)
    effects(src,work)

def build_feedback(run,timeline_only=False):
    d=ROOT/'02_build/制作资料/曙光斩斧原作_20261218/feedback'
    db={**graph(d,run,WEAPON+'com'),**graph(d,run,WIRE)}
    init=graph(d,run,'init')
    media={i:b for n in MEDIA for i,b in bank_media((d/(n+'_media.bnk.2.nsw')).read_bytes()).items()}
    cues=set()
    with (DATA/'特效区间.csv').open(encoding='utf-8-sig') as ranges:
        for t in csv.DictReader(ranges):
            m=int(t['MOT'])
            if m in MOTIONS:
                cues.add((m,int(t['起']),1,int(t['键'][3:]),int(t['终'])))
    with (DATA/'音画轨道.csv').open(encoding='utf-8-sig') as f:
        for t in csv.DictReader(f):
            mid=int(t['MOT']);frame=int(float(t['帧']))
            if mid not in MOTIONS or t['库'].endswith('000'):continue
            if not t['Wwise'] or t['字段']!='_TriggerId':continue
            e=int(t['Wwise'])
            if e in (773697612,572809782,2359357934,3031004179,1434273728,3574458098,626732910):continue
            if e==2381905071 and mid in (164,165,186,187,189,190):continue
            cues.add((mid,frame,0,e,int(t['键'])))
    # GU adaptation. These attacks have no independent retained blade
    # layer. Place the axe voice before the real hits at 30/38/104.
    for mid,frame in ((174,28),(175,33),(157,98),(166,98)):
        cues.add((mid,frame,0,2381905071,0))
    # MOT 168 issues the wire command again at F23. The motion bank only
    # supplies the F50 dive accent. Use the existing thread voice at launch.
    cues.add((168,23,0,1581932623,0))
    # Hit-independent cues located by alignment to the training recording.
    extra={'RECHARGE':99774188,'BRACE':3835871042,'COUNTER':3264761182,
           'SUCCESS':133008622,'FOLLOW':1316585879,'FINISH':1482539075,
           'SURGE':817228823,'MOTOR':626732910,'SPARK':3628310333}
    extra.update(AXE_SWEEP=2381905071,SWORD_SWEEP=2864767711)
    layout={};pitch={};ids={};catalog=[]
    for e in sorted({q[3] for q in cues if q[2]==0}|set(extra.values())):
        ids[e]=len(layout)
        src=3764632180 if e==2864767711 else e
        for leaf in leaves(db,src):
            wem,=fields(db[leaf],'sourceID')
            mix=hierarchy(db,init,leaf)
            gain=min(0.,mix['actor_db']+mix['bus_db'])-2
            pitch[wem]=mix['pitch_cents']
            k=len(layout)
            layout[k]=[(wem,gain)]
            catalog.append([k,e,src,wem,gain,pitch[wem]])
    # Keep weapon request numbers stable, before the two generated stop rows.
    from stage_cb_scroll_audio import source_cues
    work=run/'sa_scroll_media'
    work.mkdir(exist_ok=True)
    for e,wem,blob,mix in source_cues(work,include_slide=False):
        ids.setdefault(e,len(layout))
        assert wem not in pitch
        media[wem]=blob
        pitch[wem]=mix['pitch_cents']
        gain=min(0.,mix['actor_db']+mix['bus_db'])-2
        k=len(layout)
        layout[k]=[(wem,gain)]
        catalog.append([k,e,e,wem,gain,pitch[wem]])
    extra.update(THREAD=1581932623,PULL=1132506516,SWAP=826545896,RETURN=1546253860,
                 AIKI=867282596,AIKI_THREAD=1992402952,AIKI_CONFIRM=2458617415)
    # Private short contact and two full discharge voices. Preserve all
    # other request indices and the mix for Wyvern Blade and Compressed.
    for label,source_id in [('CONTACT',ids[3628310333]),('DETONATE',ids[1482539075]),('DETONATE_HI',ids[1482539075]+1)]:
        k=len(layout)
        _,event,branch,wem,gain,cents=catalog[source_id]
        alias=4000000000+k
        assert alias not in media
        media[alias]=media[wem]
        layout[k]=[(alias,gain)]
        pitch[alias]=cents
        ids[label]=k
        extra[label]=label
        catalog.append([k,event,branch,wem,gain,cents])
    table(DATA/'音效映射.csv','请求 事件 所用分支 WEM dB 音分',catalog)
    table(DATA/'音画调度.csv','MOT 帧 特效 事件或特效ID 触发号或特效终帧',sorted(cues))
    with (run/'sa_feedback.h').open('w') as h:
        for key,e in extra.items():print('#define SND_'+key,ids[e],file=h)
        print('#define SA_STOP',len(layout),file=h)
        print('static const struct FeedbackKey feedback_keys[]={',file=h)
        for m,f,k,i,t in sorted(cues):print('{%s,%s,%s,%s,%s},'%(m,f,k,i if k else ids[i],max(t,0) if k else 0),file=h)
        print('};',file=h)
    if (run/'RiseSwitchAxe/romfs/nativeNX/arc/forge/rise_sa_audio.arc').exists() and timeline_only:return
    raw=run/'raw_sa.arc'
    write_audio(raw,media,GU,run,events=layout,resource=RESOURCE,pitch_by_wem=pitch,first_key=36,downmix_channels=1)
    # Native scoped stop rows share the playback key and owner.
    blob=raw.read_bytes(); members=entries(blob)
    key=RESOURCE.replace('\\','/'),REQUEST_TYPE
    from audio_levels import calibrate
    levels=calibrate(members,key,catalog,cues,ids,run)
    table(DATA/'音效响度.csv','请求 事件 WEM 原80ms_dBFS 现80ms_dBFS 峰值_dBFS 请求dB 限峰',levels)
    flags,req=members[key]; req=bytearray(req)
    count=len(layout)
    directory=52+132*count
    for j in range(2):
        begin=52+132*(ids[626732910]+j)
        stop=req[begin:begin+132];stop[8]=2
        struct.pack_into('<H',stop,0,count+j)
        req[directory:directory]=stop
        directory+=132
    struct.pack_into('<I',req,8,count+2)
    struct.pack_into('<I',req,directory,directory+4)
    end=(directory+len(RESOURCE)+5+15)&~15
    struct.pack_into('<5I',req,32,directory,end,end,end,end)
    members[key]=((flags&0xc0000000)|end,bytes(req[:end]).ljust(end,b'\0'))
    dest=run/'RiseSwitchAxe/romfs/nativeNX/arc/forge/rise_sa_audio.arc'
    dest.write_bytes(repack(blob,members))
    print('SA',len(cues),'motion events,',count,'voices, 2 stops')

