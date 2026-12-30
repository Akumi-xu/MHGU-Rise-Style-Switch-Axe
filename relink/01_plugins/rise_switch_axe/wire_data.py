"""Sunbreak Switch Axe Silkbind actions, command edges and Wirebug costs."""
import struct
from pathlib import Path
from ground_data import active,load,integer,GAIT_PARENT

WIRE_FILES=('player/userdata/playeruserdatawireskillsubtractgage.user.2',
            'player/userdata/playeruserdataquestcommon.user.2')
STARTS=(('金刚连斧',(4221,4222)),('飞翔龙剑',(4230,4227,4238)),('铁虫丝步伐',(4450,4451,4454,4453)),
        ('斩击充能',(4218,4219)),('属性充填反击',(4463,4459)),('飞翔龙剑空中突进',(4235,)))
EDGES={288:3,4015:3,307:4,4455:4,4456:4,4457:4,4458:4,287:8,4219:8,308:16,4038:16,4463:16,4235:32}

def snapshot_latch(out,rows,write):
    result=[]
    for n in (4132,4133):
        actions=dict(active(rows[n]))
        reduce=actions['PlayerFsm2ActionDamageReduce']
        limit,=[e['cond']['args']['_LimitLength'] for e in rows[n]['edges']
                if (e['cond'] or {}).get('cls','').endswith('StickOverThroughCollision')]
        if reduce['_AddFrame'] or 'PlayerFsm2ActionPushDisable' not in actions:
            raise ValueError(f'Attachment conditions changed at {n}')
        move=actions.get('PlayerFsm2ActionSlashAxeElementStabStickMoveToEm',{})
        timer=actions.get('PlayerFsm2ActionCountTimer',{})
        result.append([n,integer(move.get('_durationTime',0)),integer(timer.get('_Time',0)),
                       integer(limit*100),integer(reduce['_AddTime']),integer(reduce['_ReduceRate'])])
    write(out/'零距离解放.csv','节点 贴近帧 连打上限帧 脱离距离GU 减伤帧 减伤百分比',result)

def snapshot(src,out,rows,write):
    snapshot_latch(out,rows,write)
    from armor_data import snapshot as armor_snapshot
    armor_snapshot(src,out,rows,write)
    from inspect_rise_fsm import parse_rsz
    data=(src/Path(WIRE_FILES[0]).name).read_bytes()
    items,_=parse_rsz(data,data.index(b'RSZ\0'))
    costs=items[-1]['fields']['_SkillData']
    common=(src/Path(WIRE_FILES[1]).name).read_bytes()
    # NSW patch_014 #2502, PlayerUserDataQuestCommon.EscapeMutekiTimerData.
    if len(common)!=1832 or abs(struct.unpack_from('<f',common,1088)[0]-7.9)>.001:
        raise ValueError('QuestCommon changed: resolve the new _EscapeMutekiTimer table')
    def get(i,kind):
        return next((a for k,a in active(rows[i]) if k.endswith(kind)),{})
    result=[]
    for slot,(name,ids) in enumerate(STARTS):
        for i in ids:
            wire=get(i,'ActionHunterWire')
            num,skill=wire['_useNum'],wire['_WireSkill']
            cost=items[costs[skill]]['fields']['_SubtractGauge'] if skill<len(costs) else num
            evade=get(i,'EscapeMutekiTimer')
            inv=get(i,'MutekiTimer').get('_AddTime',0)
            if evade:inv=struct.unpack_from('<f',common,1088+4*evade['Type'])[0]
            armor=get(i,'HyperArmorSetTimer').get('_AddTime',0)
            result.append([slot,name,i,get(i,'PlayerPlayMotion2')['v4_MotionID'],skill,num,cost,
                           integer(wire['_recastTime']),integer(inv),integer(armor),get(i,'DamageReduce').get('_ReduceRate',0)])
    write(out/'铁虫丝技.csv','技号 名称 起手 MOT WireSkill useNum 实耗 每虫冷却帧 无敌帧 霸体帧 ReduceRate',result)
    windows=[]
    for node in sorted({int(row['节点']) for row in load('地面节点')}|{236,3987}):
        for e in rows[GAIT_PARENT.get(node,node)]['edges']:
            a=(e['cond'] or {}).get('args',{})
            if e['kind']!='state' or a.get('CmdType') not in (37,38):continue
            t=e['target']
            windows.append([node,e['pos'],e['ref'],a['CmdType'],a['replaceType'],a.get('_ConditionWpEnum',0),
                            integer(a['PreFrame']),integer(a['StartFrame']),max(0,integer(a['EndFrame'])),
                            t,EDGES[t],integer(e['timing'][4])])
    write(out/'虫技起手窗口.csv','节点 顺序 引用 Cmd 替换条件 武器条件 预输入 开始 截止 原目标 技号掩码 混合',windows)
    timing=[]
    for i in [4073,4074,4128,4134,4135,4218,4219,4220,4221,4222,4227,4230,4232,4238,4239,4305,4306,4371,4372,
              4450,4451,4453,4454,4460,4462,4464,4465,4466,4467]:
        for k,a in active(rows[i]):
            if k.endswith(('HunterWireCreate','HunterWireDetach','AccelSet','DamageReflex','DamageReduce',
                           'HyperArmorSetTimer','SuperArmorSetTimer','MutekiTimer','SetNoUseSlashGuage','ReloadBottle','ReduceSlashGauge',
                           'SetBottleAwakeGaugeMax','CreateShell000','ActionAngleSpeed','ActionAngle')):
                timing.append([i,k,' '.join(f'{q}={v}' for q,v in a.items() if not q.startswith(('v0_','v1_')))])
    write(out/'虫技动作事件.csv','节点 事件 参数',timing)
    print('Silkbind:',len(result),'starts,',len(windows),'gates,',len(timing),'events')

def generate(dest):
    from armor_data import emit as emit_armor
    with dest.open('w',encoding='ascii') as out:
        emit_armor(out)
        values={}
        for r in load('铁虫丝技'):
            slot,cd,cost,inv,armor,rate=[int(r[k]) for k in '技号 每虫冷却帧 实耗 无敌帧 霸体帧 ReduceRate'.split()]
            v=(cd,cost,inv,armor,rate)
            if values.setdefault(slot,v)!=v:raise ValueError(r)
        if set(values)!=set(range(6)):raise ValueError('Missing Silkbind')
        for i,v in values.items():
            for field,value in zip(('CD','COST','INV','ARMOR','RATE'),v):
                out.write(f'#define SA_{field}_{i} {value}u\n')
        for field,raw in [('FREE_TIME','_NoUseSlashGaugeTime'),('FREE_GAIN','_EscapeChargeBottleValue'),
                          ('DRAIN_TIME','_ElementCounterReduceTime'),('DRAIN_VALUE','_ElementCounterReduceValue')]:
            value,=[float(r['原值']) for r in load('斩斧参数') if r['字段']==raw]
            out.write(f'#define SA_{field} {integer(value)}u\n')
        events_all=load('虫技动作事件')
        # Both reflex stages read MOT184's absolute clock. The first exits
        # at the shell handoff, before its sentinel end of 999.
        reflex=[{k:integer(float(n)) for k,n in (t.split('=') for t in e['参数'].split())}
                for node in ('4466','4467') for e in events_all
                if e['节点']==node and e['事件'].endswith('DamageReflex')]
        pre,post=reflex
        if not (pre['_Type']==post['_Type']==8 and pre['_EndFrame']>=24 and post['_StartFrame']<=24<=post['_EndFrame']):
            raise ValueError(reflex)
        out.write(f"#define SA_REFLEX_START {pre['_StartFrame']}u\n#define SA_REFLEX_END {post['_EndFrame']}u\n")
        for label,node,kind in [('COMP',4073,'DamageReduce'),('COMP_LIGHT',4074,'SuperArmorSetTimer'),
                                ('SWEEP',4128,'HyperArmorSetTimer'),('SUCCESS_INV',4465,'MutekiTimer'),
                                ('SUCCESS',4465,'DamageReduce'),('WAIT',4466,'DamageReduce'),
                                ('RELEASE',4467,'DamageReduce'),('RELEASE_ARMOR',4467,'HyperArmorSetTimer')]:
            event,=[e for e in events_all if e['节点']==str(node) and e['事件'].endswith(kind)]
            args={k:integer(float(n)) for k,n in (t.split('=') for t in event['参数'].split())}
            start=args['_AddFrame']+(24 if node==4467 else 0)
            out.write(f'#define SA_{label}_START {start}u\n#define SA_{label}_END {start+args["_AddTime"]}u\n')
            if '_ReduceRate' in args:out.write(f'#define SA_{label}_RATE {args["_ReduceRate"]}u\n')
        # Full zero-sum finisher launches with a short armored recoil.
        events=[e for e in load('虫技动作事件') if e['节点']=='4134']
        def recoil(kind):
            v,=[x for x in events if x['事件'].endswith(kind)]
            return {k:integer(float(n)) for k,n in (t.split('=')for t in v['参数'].split())}
        damage=recoil('DamageReduce')
        armor=recoil('HyperArmorSetTimer')
        if damage['_AddFrame'] or armor['_AddFrame'] or damage['_AddTime']!=armor['_AddTime']:
            raise ValueError('Recoil protection changed')
        out.write(f"#define SA_RECOIL_TIME {armor['_AddTime']}u\n#define SA_RECOIL_RATE {damage['_ReduceRate']}u\n")
        start,loop=load('零距离解放')
        if ([start['节点'],loop['节点']]!=['4132','4133'] or
                any(start[k]!=loop[k] for k in ('脱离距离GU','减伤百分比'))):
            raise ValueError('Incompatible Zero Sum Discharge stages')
        for macro,r,key in [('APPROACH',start,'贴近帧'),('LOOP',loop,'连打上限帧'),
                            ('LIMIT',start,'脱离距离GU'),('RATE',start,'减伤百分比'),
                            ('START_GUARD',start,'减伤帧'),('LOOP_GUARD',loop,'减伤帧')]:
            value=int(r[key])
            if not 0<value<=999 or (macro=='RATE' and value>100):raise ValueError((macro,value))
            out.write(f'#define SA_STICK_{macro} {value}u\n')
        out.write('static const struct SaArtEdge sa_edges[]={\n')
        # Stable sorting preserves original order for tied gates.
        for r in sorted(load('虫技起手窗口'),key=lambda x:int(x['节点'])):
            out.write('{'+','.join(r[k] for k in '节点 预输入 开始 截止 技号掩码 混合'.split())+'},\n')
        out.write('};\n')

