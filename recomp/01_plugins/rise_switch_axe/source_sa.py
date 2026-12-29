"""Extract the installed Switch Sunbreak overlays for local analysis only."""
from pathlib import Path
import json,sys,struct,csv
HERE=Path(__file__).resolve().parent
ROOT=HERE.parents[1]
sys.path[:0]=[str(HERE.parent/'rise_charge_blade'),str(ROOT/'06_tools')]
from audit_weapon_armor import motions as bm, REASY, MotfsmFile,MotfsmGraph
from file_handlers.pak.utils import filepath_hash
from wire_data import WIRE_FILES
SHELL='player/shell/slashaxe/shell/collision/slashaxe_shell_collider.rcol.20'
PARAMS='player/userdata/playeruserdataslashaxe.user.2'
def extract(dest,paths=None):
    paths=paths or [PARAMS,SHELL,*WIRE_FILES,'player/fsm/slashaxe/slashaxe.motfsm2.43','player/hit/slashaxe.rcol.20',
           'player/mot/plw_slashaxe_100.motlist.528','player/mot/plw_slashaxe_bank.motbank.3',
           'player/mot/wpg_slashaxe_main_00_bank.motbank.3','player/mot/wpg_slashaxe_main_00_common_000.motlist.528',
           'player/mot/wpg_slashaxe_main_00_unique_001.motlist.528']
    keys={filepath_hash('natives/nsw/'+p):p for p in paths}
    found={}
    for pak in sorted(bm.RISE_PAK.parent.glob('re_chunk_000.pak*')):
        if pak.suffix!='.pak':continue
        with pak.open('rb') as f:
            magic,ver,n=struct.unpack('<4sII',f.read(12))
            if magic!=b'KPKA' or ver!=4:raise ValueError(pak)
            for i,(k,) in enumerate(struct.iter_unpack('<4xQ36x',f.read(n*48))):
                if k in keys:found[keys[k]]=(pak,i)
    if set(found)!=set(paths):raise ValueError(set(paths)-set(found))
    rows=[]
    for p,(pak,i) in found.items():
        src=bm.Pak(pak)
        try:data=src.data(i)
        finally:src.f.close()
        (dest/Path(p).name).write_bytes(data)
        rows.append(('natives/nsw/'+p,pak.name,i,len(data)))
    return rows

def parse(dest):
    schema=REASY/'source/resources/data/dumps/rszmhrise.json'
    types=json.loads(schema.read_text(encoding='utf-8-sig'))
    types['320b4a45']['crc']='15902356'
    temp=dest/'rsz_switch.json'
    temp.write_text(json.dumps(types,separators=(',',':')),encoding='utf8')
    doc=MotfsmFile()
    doc.set_rsz_type_info_path(temp)
    doc.read((dest/'slashaxe.motfsm2.43').read_bytes())
    return doc,MotfsmGraph(doc)

def snapshot(dest):
    doc,g=parse(dest)
    def obj(a):
        if not a:return None
        return dict(cls=a.class_name.split('.')[-1],args={f.name:f.value for f in a.fields})
    raw=(dest/'slashaxe.motfsm2.43').read_bytes()
    start,at=struct.unpack_from('<QQ',raw,24)
    count,size=struct.unpack_from('<II',raw,48)
    assert at+36*size==len(raw)
    maps=dict(struct.iter_unpack('<Ii',raw[start:start+8*count]))
    rows=[]
    for i,n in enumerate(g.nodes):
        row=dict(id=i,path=g.path(i),parent=g.parents[i],name=n.name,actions=[obj(doc.references.action(ref.id_hash,ref.ex_id)) for ref in n.actions],edges=[])
        for e in g.outgoing[i]:
            if e.error:raise ValueError(e)
            refs= n.states[e.position].mStates.values if e.kind=='state' else n.transitions[e.position].mStartTransitionEvent.values if e.kind=='start' else []
            row['edges'].append(dict(target=e.target,kind=e.kind,pos=e.position,ref=e.condition,
                cond=obj(doc.references.object_instance('conditions',e.condition)),
                events=[obj(doc.references.object_instance('transition_events',x)) for x in refs]))
            if e.kind=='state':
                k=n.states[e.position].TransitionMaps
                if k in maps:
                    _,flags,end,start,blend=struct.unpack_from('<IIfff',raw,at+36*maps[k])
                    row['edges'][-1]['timing']=[flags&15,flags>>13&15,end,start,blend]
        rows.append(row)
    (dest/'fsm.json').write_text(json.dumps(rows,ensure_ascii=False,default=str),encoding='utf8')
    print(len(rows),len(g.edges))
def collisions(dest,filename='slashaxe.rcol.20'):
    sys.path.insert(0,str(HERE.parent/'hbg_mobile_repair/rise_audio_source_20261115'))
    from inspect_rise_fsm import parse_rsz
    raw=(dest/filename).read_bytes()
    rows,_=parse_rsz(raw,raw.index(b'RSZ\0'))
    return [r['fields'] for r in rows if '_HitSe' in r.get('fields',{})]

def table(p,head,rows):
    with p.open('w',encoding='utf-8-sig',newline='') as f:
        w=csv.writer(f);w.writerow(head.split());w.writerows(rows)

def manifest(dest):
    # The original seven entries can also be kept as a v0.3 provenance record.
    if (dest/'assets_06.json').exists():return dest/'assets_06.json'
    if (dest/'assets_05.json').exists():return dest/'assets_05.json'
    extended=dest/'assets_04.json'
    return extended if extended.exists() else dest/'assets.json'

def hit_geometry(dest,out):
    import struct
    values=[]
    for path,groups in [('slashaxe.rcol.20',(4,5)),('slashaxe_shell_collider.rcol.20',(0,1))]:
        b=(dest/path).read_bytes()
        group_table,=struct.unpack_from('<Q',b,48)
        for i in groups:
            g=group_table+i*80
            count,_,p=struct.unpack_from('<IIQ',b,g+32)
            name,=struct.unpack_from('<Q',b,g+16)
            def string(q):return b[q:q+96].decode('utf-16le',errors='ignore').split(chr(0))[0]
            shape,=struct.unpack_from('<I',b,p+72)
            bones=[string(o) for o in struct.unpack_from('<QQ',b,p+48)]
            x,y,z,w,u,v,t,k,r,*_=struct.unpack_from('<12f',b,p+80)
            if count!=1 or shape not in (1,4) or bones[0]!=bones[1]:raise ValueError(path)
            values.append([string(name),i,bones[0],shape,*[round(q*100,3) for q in (x,y,z,u,v,t,r if shape==4 else w)]])
    table(out/'解放碰撞.csv','名称 分组 挂点 原作类型 x1 y1 z1 x2 y2 z2 半径',values)

def report(dest,out):
    out.mkdir(exist_ok=True)
    rows=json.loads((dest/'fsm.json').read_text(encoding='utf8'))
    hit_geometry(dest,out)
    hits=collisions(dest)
    param_data=(dest/Path(PARAMS).name).read_bytes()
    from inspect_rise_fsm import parse_rsz
    from ground_data import snapshot as ground_snapshot
    param_rows,_=parse_rsz(param_data,param_data.index(b'RSZ\0'))
    params,=[r['fields'] for r in param_rows if r.get('type')=='snow.player.PlayerUserDataSlashAxe']
    ground_snapshot(rows,params,table)
    from wire_data import snapshot as wire_snapshot
    wire_snapshot(dest,out,rows,table)
    from evade_data import snapshot as evade_snapshot
    evade_snapshot(dest,out,rows,table)
    from aerial_data import snapshot as air_snapshot
    air_snapshot(dest,rows,table)
    table(out/'来源.csv','NSW路径 PAK 条目 字节',json.loads(manifest(dest).read_text()))
    for name,entries in [('命中',hits),('瓶爆',collisions(dest,Path(SHELL).name))]:
        table(out/(name+'.csv'),'索引 名称 起始延迟 持续 动作值 属性 补正 停顿 特殊值 Power 多段间隔 怯值 部位',
              [(i,h['v0'],h['_HitStartDelay'],h['_HitEndDelay'],h['_BaseDamage'],h['_SubRate'],h['_DebuffRate'],
                h['_HitStopTime'],h['_SpecialPoint'],h['_Power'],' '.join(map(str,h['_HitIDUpdateDelaies'])),
                h['_BreakRate'],h['_PartsBreakRate']) for i,h in enumerate(entries)])
    from charge_table import write as charge_table
    charge_table(out)
    clips=[]
    for p in sorted(dest.glob('*slashaxe*.motlist.528')):
        for m,k in bm.MotionList(p.read_bytes()).motions.items():
            clips.append([p.name,m,k['name'],k['frames'],k['fps'],k['offset']])
    table(out/'动作.csv','库 MOT 原名 时长帧 fps 偏移',clips)
    def js(v):return json.dumps(v,ensure_ascii=False,separators=(',',':'))
    def motion(n):
        return ' '.join(str(a['args']['v3_BankID'])+':'+str(a['args']['v4_MotionID']) for a in n['actions'] if a and 'PlayerPlayMotion2' in a['cls'] and 'v3_BankID' in a['args'] and a['args']['v0_Enabled'])
    def first(n,seen=()):
        if n['id'] in seen or len(seen)>8:return []
        if motion(n):return [motion(n)]
        starts=[e for e in n['edges'] if e['kind']=='start']
        return [m for e in starts for m in first(rows[e['target']],seen+(n['id'],))]
    buttons={1:'A',2:'X',4:'X+A',8:'变形',23:'收刀',24:'回避',37:'虫技 X',38:'虫技 A',196:'疾替',61:'方向+X',139:'方向+X',143:'中立 X',81:'后+A',117:'前+变形',118:'后+变形'}
    labels={1:'斧待机',4:'斧移动',10:'斧前滚',11:'左回避',12:'右回避',13:'后回避',17:'剑待机',23:'剑移动',25:'剑前垫步',26:'剑左垫步',27:'剑右垫步',28:'剑后垫步',31:'剑前滚',
        101:'斧直斩',102:'斧横斩',103:'斧上捞斩',104:'斧突进斩',105:'挥舞起手',106:'挥舞',107:'挥舞左收势',108:'挥舞右收势',
        110:'装填',111:'剑直斩',112:'剑右上捞斩',113:'剑左上捞斩',114:'剑二连斩',115:'飞天连击',116:'属性解放突刺',117:'解放前段',118:'解放连按',119:'解放终结',120:'变剑',121:'变斧/装填后段',122:'横扫斩',124:'方向变斧',
        143:'突进直斩',144:'零距离解放附着',145:'零距离解放连按',146:'零距离终结',149:'提前终结',151:'压缩解放终结',152:'剑变形二连斩',153:'斧变形二连上捞斩',
        157:'金刚连斧',166:'剑起金刚连斧',160:'飞翔龙剑',163:'斧起飞翔龙剑',164:'斧斩击充能',165:'剑斩击充能',168:'空中突进斩',
        174:'后撤斩',175:'强化敲打',176:'后撤变形',179:'二连变形壹',180:'二连变形贰',181:'属性充填反击',182:'反击架势',183:'架势结束',184:'属性解放爆裂',185:'高输出终结',
        186:'步伐右',187:'步伐左',189:'剑步伐右',190:'剑步伐左',619:'斧疾替',629:'剑疾替'}
    def describe(n):
        mid=motion(n)
        if mid.startswith('100:') and ' ' not in mid:
            return labels.get(int(mid.split(':')[-1]),n['name'])
        return n['name']
    def follow(n,seen=(),entry=0):
        if n['id'] in seen or len(seen)>7:return ''
        active=motion(n)
        nexts=[e for e in n['edges'] if e['kind']=='start'] if not active else [
          e for e in n['edges'] if e['kind']=='state' and e['cond'] and 'MotionEnd' in e['cond']['cls'] and
          not any('Command' in (t['cond'] or {}).get('cls','') for t in n['edges'])]
        here=(describe(n)+' '+active).strip()+(f' @F{entry:g}' if entry else '')
        if len(nexts)!=1:return here
        e=nexts[0];frame=e.get('timing',[0]*5)[3]
        return here+' → '+follow(rows[e['target']],seen+(n['id'],),frame)
    def section(path):
        parts=path.split('.')
        tree=parts[2] if len(parts)>2 else ''
        if tree.startswith(('step_','jump_atk','fall_atk')) or tree.endswith('_fly') or path.endswith('_from_fly'):
            return '空中、落地与台阶'
        if tree.startswith('wire_') or tree=='to_element_counter':return '虫技及其后续'
        if 'element_stab' in tree:return '属性解放及其后续'
        if 'utsusemi' in path:return '疾替'
        if tree.startswith(('atk_axe','atk_sword','change_','reload','concentrate_')) and not tree.startswith(('atk_sword_run','atk_sword_wait')):
            return '攻击与变形'
        return '起手、回避与通用'
    data=[];graph=[];commands=[];quick=[];ground=[]
    for n in rows:
        path=n['path'];group=path.split('.')[1] if '.' in path else ''
        family={'atk':'斧','atk_sword':'剑','utsusemi_MR':'斧疾替','utsusemi_sword_MR':'剑疾替'}.get(group,'拔武' if group.startswith(('atk_start','branch_XAR','wp_on','wp_off')) else '公共')
        relevant=family!='公共'
        ids=' '.join(str(a['args']['_hitIndex']) for a in n['actions'] if a and '_hitIndex' in a['args'] and a['args'].get('v0_Enabled'))
        for e in n['edges']:
            to=rows[e['target']];c=e['cond'] or {};args=c.get('args',{});cmd=args.get('CmdType','')
            kind=e['kind'];cls=c.get('cls','')
            key=buttons.get(cmd,'') if cls in ('PlayerFsm2Command','PlayerFsm2CommandSlashAxe') else ''
            target=' '.join(dict.fromkeys(first(to)))
            row=[family,n['id'],n['name'],motion(n),ids,kind,e['pos'],key,cmd,*[args.get(k,'') for k in ['PreFrame','StartFrame','EndFrame','_ConditionWpEnum','_ConditionCommonEnum','replaceType','_WireSkill']],to['id'],to['name'],target,*e.get('timing',['']*5),cls,e['ref'],js(args),js(e['events']),path,to['path']]
            graph.append(row)
            if relevant and kind!='child':
                data.append(row)
                if 'Command' in cls:
                    commands.append(row)
                    quick.append([family,n['id'],describe(n),motion(n),key or cls+' '+str(cmd),*row[9:16],to['id'],follow(to,entry=e.get('timing',[0]*5)[3]),e['pos'],e['ref']])
                    if section(path)!='空中、落地与台阶' and cmd!='':
                        ground.append([section(path),*quick[-1],cmd,path,to['path']])
    head='分组 前节点 前招 播放 命中行 关系 顺序 输入参考 Cmd 预输入 开始 截止 武器条件 共用条件 替换条件 虫技 目标节点 后招 入口候选 退出模式 进入模式 退出帧 接入帧 混合 条件类 引用 原始条件 过渡事件 前招路径 后招路径'
    for name,items in [('全状态关系',graph),('地面派生全表',data),('指令派生',commands)]:
        table(out/(name+'.csv'),head,items)
    table(out/'地面招式派生表.csv','类别 分组 节点 前招 MOT 输入或条件 预输入 开始 截止 武器条件 共用条件 替换条件 虫技 目标节点 后招与固定衔接 顺序 引用 Cmd 前招路径 后招路径',sorted(ground,key=lambda r:(r[0],r[1],r[2])))
    print('ground commands',len(ground),'states',len(set(r[2] for r in ground)))
    table(out/'招式速查.csv','分组 节点 前招 MOT 输入或条件 预输入 开始 截止 武器条件 共用条件 替换条件 虫技 目标节点 后招与固定衔接 顺序 引用',quick)
    print('clips hits nodes edges routes commands',len(clips),len(hits),len(rows),len(graph),len(data),len(commands))
if __name__=='__main__':
    dest=Path(sys.argv[1])
    dest.mkdir(exist_ok=True,parents=True)
    cache=manifest(dest)
    if not cache.exists():
        cache.write_text(json.dumps(extract(dest)))
    else:
        assets=json.loads(cache.read_text())
        missing=[p for p in (PARAMS,SHELL,*WIRE_FILES) if not (dest/Path(p).name).exists() or
                 not any(a[0]=='natives/nsw/'+p for a in assets)]
        if missing:
            assets=[a for a in assets if a[0] not in {'natives/nsw/'+p for p in missing}]+extract(dest,missing)
            (dest/'assets_06.json').write_text(json.dumps(assets))
    if not (dest/'fsm.json').exists():snapshot(dest)
    report(dest,HERE/'原作数据')
