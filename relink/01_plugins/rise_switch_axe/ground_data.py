"""Compile ground and aerial routes from the local Sunbreak Slash Axe dump.

The CSV snapshot is versioned with the adapter. A normal build needs neither
the Switch RSZ database nor the user's raw FSM. Regenerate with source_sa.py.
"""
from pathlib import Path
import csv
import json

HERE = Path(__file__).resolve().parent
DATA = HERE/'原作数据'
# These are GU empty slots, kept stable for v0.3 ground motions. 0, 8 and 10
# are used by Rise Common. 27 and 28 are the sheathed scroll animations.
MOTIONS = (101,102,103,104,105,106,107,108,111,112,113,114,115,152,153,
           300,302,303,304,305,307,315,322,323,324,325,326,327,328,330,333,335,339,316,122,
           110,120,121,124,143,174,175,176,179,180,188,308,309,310,319,338,347,348,349,
           350,351,352,353,354,355,356,357,116,117,118,119,144,145,146,147,148,149,150,151,331,334,341,342)
SLOTS = (*range(29,51),*range(53,61),*range(62,80),*range(81,90),93,94,96,97,98,99,100,119,138,156,166,167,168,175,176,177,178,179,185,186,187)
WIRE_MOTIONS=(157,166,160,161,162,163,164,165,168,169,172,173,177,178,181,182,
              183,184,185,186,187,189,190,344,345,346,358,359,360,361,362,137,127,128,125)
MOTIONS+=WIRE_MOTIONS
SLOTS+=(188,189,199,200,*range(203,221),222,*range(224,231),*range(236,240),242)
# Aerial clips live in the expansion reserved before shared travel (295+).
# Feed one of the rotating GU aliases while a clip is bound, as for wiredash.
AIR_MOTIONS=(129,130,131,132,133,134,135,136,138,139,140,141,142,
             74,75,76,77,78,79,83,84,85,86,87,88,8,24,619,629)
MOTIONS+=AIR_MOTIONS
SLOTS+=tuple(range(256,256+len(AIR_MOTIONS)))
# Slash Axe escape motions, roll-to-walk transitions, drawn Switch Skill
# Swap evades and the two extra attack starts. Reserve the common travel
# slots 295..342, 430,431. Only the three checked live aliases are bound.
MOBILITY=(10,11,12,13,14,15,25,26,27,28,31,615,616,617,618,625,626,627,628,365,367,
          4,5,6,7,18,19,20,21,22,23)
# Stand loops are selected by the native idle controller, not attack nodes.
IDLES=(1,17)
IDLE_SLOTS=(364,365)
MOTIONS+=MOBILITY
SLOTS+=(*range(285,295),*range(343,343+len(MOBILITY)-10))
assert len(SLOTS)==len(MOTIONS)==len(set(MOTIONS))==len(set(SLOTS))
# Keep different states for 111, 113, 102, 122, 175, 188 and 106, even when
# motion data is shared. Resolve containers via start edges (or one of two
# outcomes for a replacement or awake-assist test).
ROOTS = (3985,4041,4080,4081,4085,4103,4098,4042,4057,4047,4046,4110,4124,296,302,299,4065,4068,4070,4074,4132,4134,4137,4139)
ROOTS+=(4218,4219,4221,4222,4227,4230,4235,4238,4229,4234,4241,4450,4451,4453,4454,
        4459,4460,4461,4462,4463,4464,4465,4164)
# Terrain (drawn), idle landings, wire draws, special attack and reload landings.
ROOTS+=(529,553,4148,4193,531,537,540,542,559,561,564,566,4151,4153,4156,4159,4196,4199,4201,4203,
        4166,4168,4173,4176,4178,4179,4184,4187,4189,4205,4206,4072)
# Cmd 196 is a drawn swap, also available after landing. Its two books have separate
# FSM nodes, sharing one animation per form.
LANDINGS={531,537,538,539,540,542,559,561,562,563,564,566,4151,4153,4154,4155,4156,4159,
          4164,4165,4176,4177,4187,4188,4189,4195,4196,4199,4200,4201,4203,4229,4234,4241}
BOOK={2946,2947,4474,4475}
AIR_FACING=LANDINGS|{528,529,553,555,4139,4148,4149,4193,4194,4232,4233,4239,4240}
ROOTS+=tuple(sorted(BOOK))
DODGE = {241,3996,2936,4469}
EVADES={238,239,240,243,3993,3994,3995,4004,4013,2937,2938,2939,2940,4476,4477,4478,4479}
# The outer FSM owns attack inputs even when a gait leaf has no events.
GAIT_PARENT={1887:252,1890:252,1891:252,797:237,1884:253,
             4318:4017,4320:4017,4321:4017,4322:4017,4323:4017,4249:3989,4315:4018}
WALK={291,293,*GAIT_PARENT}
ROOTS+=tuple(sorted(EVADES|WALK))
AIR_FACING|=EVADES|WALK
IDLE = {236,3987}
COMMANDS = {1,2,4,8,24,61,62,71,81,117,118,139,143}
BUTTONS = {196:'疾替',23:'收刀',71:"反向派生",62:'后+X',1:'A',2:'X',4:'X+A',8:'变形',24:'回避',61:'方向+X',81:'后+A',
           117:'前+变形',118:'后+变形',139:'方向+X',143:'中立X'}
SWING = (4089,4097,4099,4090)
COLUMNS = '节点 原名 MOT 形态 命中行 剑槽变化 自动后继 强化后继 退出帧 接入帧 混合 连按间隔 跨段指令掩码 跨段截止'
WINDOWS = '节点 MOT 顺序 按键 Cmd 武器条件 选项 预输入 开始 截止 目标 替换目标 接入帧 混合 转向上限 引用 分段 替换混合 替换接入 中立目标 指令节点'


def active(n):
    return [(a['cls'],a['args']) for a in n['actions'] if a and a['args'].get('v0_Enabled',True)]


def integer(x):
    if x!=int(x):
        raise ValueError(f'Non-integral frame {x}')
    return int(x)


def snapshot(rows, params, write):
    def resolve(target):
        seen=set()
        while target not in IDLE|DODGE and target!=4090:
            if target in seen:
                raise ValueError(('cycle',target))
            seen.add(target)
            if target==4053:return 4047,0,0
            if target in (797,4249):return 0,0,0  # native gait after a moving landing
            if target==4317:return 4154,0,0
            n=rows[target]
            if any('PlayerPlayMotion2' in k for k,a in active(n)):
                break
            edges=[e for e in n['edges'] if e['kind'] in ('start','state')]
            if len(edges)==2 and not edges[1]['cond'] and edges[0]['cond']:
                kind=edges[0]['cond']['cls']
                if 'BottleAwakeAssist' in kind or 'ReplaceAttackTypeA' in kind:
                    return (resolve(edges[1]['target'])[0],resolve(edges[0]['target'])[0],
                            integer(edges[1].get('timing',[0]*5)[3]))
            starts=[e for e in edges if e['kind']=='start']
            if not starts and len(edges)==1 and edges[0]['cond'] is None:
                starts=edges
            if len(starts)!=1:
                raise ValueError(('unmapped',target,n['path']))
            target=starts[0]['target']
        return target,0,0

    pending=list(ROOTS)
    nodes={}
    commands=[]
    def enqueue(target):
        if target and target not in IDLE|DODGE and target not in nodes and target not in pending:
            pending.append(target)
    while pending:
        node=pending.pop(0)
        if node in nodes:
            continue
        n=rows[node]
        # 4090 owns the command windows. The child owns the looping MOT and hits.
        child=rows[4237] if node==4090 else n
        actions=active(child)+(active(n) if node==4090 else [])
        def fields(kind,key):
            return [a[key] for k,a in actions if k.endswith(kind)]
        mid,=fields('PlayerPlayMotion2','v4_MotionID')
        bank,=fields('PlayerPlayMotion2','v3_BankID')
        if bank!=100 or mid not in MOTIONS:
            raise ValueError((node,bank,mid))
        form=next(iter(fields('SlashAxeSetWeaponMode','_Mode')),0)
        if node in (4460,4461,4462,4474,4475,4476,4477,4478,4479) or GAIT_PARENT.get(node,0)>3000:form=1
        hits=fields('PlayerHitAction2','_hitIndex')
        counter=fields('SlashAxeUseBottle','_UseValue')
        delta=-sum(counter)
        for reload_type in fields('SlashAxeReloadBottle','_Type'):
            delta+=params[{0:'_ReloadBottleValue',2:'_ChangeToAxeBottleValue',3:'_SwingChangeTwiceBottleValue'}[reload_type]]
        interval=next(iter(fields('SlashAxeHitButtonRepeatedly','_CheckInterval')),0)
        # Command IDs are not bit flags. Compact the external reserve list
        # separately from normal gates, keeping lanes 2 and 3 on both swings.
        reserve=[a for k,a in actions if k.endswith('CommandExternalReserveSlashAxe')]
        bits={2:2,8:8,37:16,38:32,196:64}
        reserve_mask=sum({bits[v['_Command']] for v in reserve})
        if mid==106 and {(v['_TransitionNumber'],v['_Command']) for v in reserve}!={
                (lane,cmd) for lane in (2,3) for cmd in bits}:
            raise ValueError(('swing reserve',node))
        reserve_end=integer(reserve[0]['_EndFrame']) if reserve else 0
        if any(v['_StartFrame'] or v['_EndFrame']!=reserve_end for v in reserve):
            raise ValueError(('reserve',node))
        if node in (4205,4206,4207,4208,4210):
            # These external X reserves span stages and have no end restriction.
            x,=reserve
            if (x['_Command'],x['_StartFrame'],x['_EndFrame'])!=(2,0,0):raise ValueError(x)
            reserve_mask,reserve_end=2,-1
        nxt=assist=cut=start=blend=0
        edges=n['edges'] if node!=4090 else n['edges']+child['edges']
        if node in (4218,4219):
            # Both motions continue through F100 without restarting. 4220 owns the exit.
            edges=rows[4220]['edges']
        parent=GAIT_PARENT.get(node)
        if parent:edges=edges+rows[parent]['edges']
        for e in edges:
            if e['kind']!='state':
                continue
            cond=e['cond'] or {}
            cls=cond.get('cls','')
            args=cond.get('args',{})
            timing=e.get('timing',[0]*5)
            if node==240:
                # Fallback MotionEnd to 238 follows an unconditional end to idle.
                # Do not start a second evade on a released button.
                if e['target']==238 and cls=='Fsm2ConditionMotionEnd':continue
                # 240/11 repeats 240/10's exact command, conditions and window.
                # The earlier attack exit wins. Retain both in the raw tables.
                if e['pos']==11:
                    previous=next(p for p in edges if p['pos']==10)['cond']['args']
                    if any(v!=previous.get(k) for k,v in args.items() if k!='v0_ID'):
                        raise ValueError('Roll morph priority changed')
                    continue
            if (node,e['target']) in ((4163,4171),(4233,4236),(4240,4242)):continue
            if cls=='Fsm2ConditionMotionEnd' or (node==4073 and e['target']==4074):
                nxt,assist,offset=resolve(e['target'])
                if parent and e['target'] in (797,4249):nxt=e['target']
                if nxt==4237:
                    nxt=4090
                if nxt in IDLE:
                    nxt=0
                cut=integer(timing[2]) if timing[0]==2 else 0
                start=offset or integer(timing[3])
                blend=integer(timing[4])
                if assist and offset:
                    # The inner 4440 relay specifies both F20 and a zero blend.
                    blends={integer(p['timing'][4]) for p in rows[e['target']]['edges']
                            if p.get('timing') and p['kind']=='state'}
                    if len(blends)!=1:
                        raise ValueError(('ambiguous handoff',node))
                    blend,=blends
                # A relay to the same MOT's last frame has no playable duration.
                if nxt==4098 and start==46:
                    nxt=4089
                enqueue(nxt)
                enqueue(assist)
            elif cls in ('PlayerFsm2CommandSlashAxe','PlayerFsm2Command') and (
                    args['CmdType'] in COMMANDS or args['CmdType']==196 or
                    node in BOOK|EVADES|WALK and args['CmdType']==23):
                cmd=args['CmdType']
                neutral=0
                entry=-1 if timing[1]==3 else integer(timing[3])
                alt_entry=entry
                if cmd==196:
                    root,= [p['target'] for p in rows[e['target']]['edges'] if p['kind']=='start']
                    alt,target=[p['target'] for p in rows[root]['edges'] if p['kind']=='state']
                    if (target,alt)!=((4474,4475) if form else (2946,2947)):raise ValueError(('swap',node))
                elif cmd==23:
                    target,alt=0,0
                elif e['target']==303:
                    # F17 X on the forward roll-to-walk checks for a neutral stick.
                    stop,moving=[v for v in rows[303]['edges'] if v['kind']=='state']
                    if stop['cond']['args']['CmdType']!=4 or moving['cond']:raise ValueError('303')
                    neutral=resolve(stop['target'])[0]
                    target,alt,_=resolve(moving['target'])
                else:
                    target,alt,_=resolve(e['target'])
                enqueue(target)
                enqueue(alt)
                turn=max((integer(a['args']['_LimitAngle']) for a in e['events']
                          if a and a['cls'].endswith('StateInitOption') and a['args']['v1_Enabled']),default=0)
                # A zero limit on an explicit SetAngle input means unrestricted
                # facing. Missing events retain the heading, including 4233.
                if (node in AIR_FACING or node in (4218,4219,4221,4222,4465)) and not turn and any(a and a['cls'].endswith('StateInitOption')
                        and a['args']['v1_Enabled'] and a['args']['_AngleSetType']==1 for a in e['events']):
                    turn=180
                variant=args['replaceType'] if args.get('atkType')==4 else -1
                if node in (4065,4072) and cmd==2:
                    variant={9:2,6:3}[args['_ConditionWpEnum']]
                alternate_blend=0
                if cmd==196:alternate_blend=integer(timing[4])
                elif alt:
                    relay=283 if neutral else e['target']
                    choice,=[p for p in rows[relay]['edges'] if p['cond']
                             and 'ReplaceAttackTypeA' in p['cond']['cls']]
                    alternate_blend=integer(choice['timing'][4])
                    if relay==2952:
                        default,=[p for p in rows[relay]['edges'] if p['kind']=='state' and not p['cond']]
                        entry,alt_entry=integer(default['timing'][3]),integer(choice['timing'][3])
                owner=parent if parent and e in rows[parent]['edges'] else 4220 if node in (4218,4219) else node
                commands.append([node,mid,e['pos'],BUTTONS[cmd],cmd,args.get('_ConditionWpEnum',0),variant,
                    integer(args['PreFrame']),integer(args['StartFrame']),max(0,integer(args['EndFrame'])),
                    target,alt,entry,integer(timing[4]),turn,
                    e['ref'],args.get('_transitionNumber',0),alternate_blend,alt_entry,neutral,owner])
            elif 'SwingEnd' in cls:
                enqueue(resolve(e['target'])[0])
        if node==4136:nxt,blend=4137,10
        if node in (4218,4219):delta=0
        if node==4460:nxt=4460
        if node==4201:
            nxt=4195
            enqueue(nxt)
        nodes[node]=[node,n['name'],mid,form,' '.join(map(str,hits)),delta,nxt,assist,cut,start,blend,integer(interval),reserve_mask,reserve_end]
    if len({(row[0],row[2],row[-1]) for row in commands})!=len(commands):
        raise ValueError('Duplicate command index')
    if {v[2] for v in nodes.values()}!=set(MOTIONS):
        raise ValueError(('unused motion',set(MOTIONS)-{v[2] for v in nodes.values()}))
    write(DATA/'地面节点.csv',COLUMNS,sorted(nodes.values()))
    write(DATA/'地面窗口.csv',WINDOWS,sorted(commands,key=lambda x:(x[0],x[-1]!=x[0],x[2])))
    write(DATA/'斩斧参数.csv','字段 原值',params.items())

    def action_value(node,kind,key):
        return [a[key] for k,a in active(rows[node]) if k.endswith(kind)]
    # Derive both the resource cost and its scale from the same FSM.
    cost=action_value(4089,'ActionSubStamina','_staminaValue')
    roll,=action_value(240,'ActionSubStamina','_staminaValue')
    times=action_value(4089,'ActionSubStamina','_frame')
    check=action_value(4089,'SlashAxeCheckSwingStamina','_CheckFrame')
    stops={e['target']:integer(e['cond']['args']['_EndFrame']) for e in rows[4090]['edges']
           if 'ButtonNotRepeatedly' in (e['cond'] or {}).get('cls','')}
    if len(set(cost))!=1 or len(times)!=2 or len(check)!=2:
        raise ValueError('Swing stamina schedule changed')
    write(DATA/'挥舞节奏.csv','半段 扣除帧 原作耐力 原作回避消耗 GU折算 检查帧 停按收势帧 收势节点',
          [[j,integer(times[j]),cost[j],roll,integer(150*cost[j]/roll),integer(check[j]),stops[n],resolve(n)[0]]
           for j,n in enumerate((280,279))])
    print('ground FSM:',len(nodes),'states,',len(commands),'commands,',len(MOTIONS),'unique clips')


def load(name):
    with (DATA/(name+'.csv')).open(encoding='utf-8-sig') as f:
        return list(csv.DictReader(f))


def numeric(r,keys):
    return [int(r[k]) for k in keys.split()]


def emit(header,moves):
    """Generate data-only C tables. Node IDs are the original dump indices."""
    nodes=load('地面节点')
    windows=load('地面窗口')
    # A zero successor alone is ambiguous (land, forced exit, no successor).
    # Authorize a free command only on an actual MotionEnd to drawn idle.
    idle={int(e['前节点']):int(e['目标节点']) for e in load('全状态关系')
          if e['关系']=='state' and e['条件类']=='Fsm2ConditionMotionEnd'
          and e['目标节点'] in ('236','3987') and e['退出模式']=='1'}
    if idle.get(4220)!=236:
        raise ValueError('Switch Charger exit changed')
    idle[4218]=idle[4219]=idle[4220]
    hits=load('命中')
    phases=load('挥舞节奏')
    params={row['字段']:float(row['原值']) for row in load('斩斧参数')}
    ids={int(r['节点']) for r in nodes}
    lengths={m:f for m,s,f in moves}
    if len(ids)!=len(nodes) or len(ids)>255 or len(windows)>65535:
        raise ValueError('Invalid state table size')
    def brace(values):
        return '{'+','.join(map(str,values))+'}'
    def table(out,name,values):
        out.write('static const '+name+'[]={\n')
        out.writelines(v+',\n' for v in values)
        out.write('};\n')
    with header.open('w',encoding='ascii') as out:
        table(out,'struct Motion motions',(f'[{mid}]={brace([slot,f])}' for mid,slot,f in moves))
        def impact(row):
            changes=[int(n) for n in row['多段间隔'].split()]
            if len(changes)>9 or sum(changes)>=int(row['持续']) and changes:
                raise ValueError(('hit reset',row))
            return brace(numeric(row,'起始延迟 持续 动作值 停顿 特殊值')+
                         [round(100*float(row[k])) for k in ('属性','补正','怯值','部位')]+
                         [brace(changes+[0]*(10-len(changes)))])
        table(out,'struct Impact impacts',(impact(r) for r in hits))
        table(out,'struct Impact bursts',(impact(r) for r in load('瓶爆')))
        for macro,field in [('SA_RELOAD','_ReloadBottleValue'),('SA_ASSIST','_BottleAwakeAssistCoef'),
                            ('SA_POWER','_PowerBottleDamageAdjust'),('SA_ELEMENT','_StrongElementBottleAdjust'),
                            ('SA_BREAK','_BottleAwakeAssistBreakRateCoef'),
                            ('SA_PART','_BottleAwakeAssistPartsBreakRateCoef')]:
            scale=1 if macro=='SA_RELOAD' else 100
            out.write(f'#define {macro} {round(params[field]*scale)}u\n')
        table(out,'struct SwingPhase phases',(brace(numeric(r,'扣除帧 GU折算 检查帧 停按收势帧 收势节点')) for r in phases))
        table(out,'uint8_t swing_power',(str(round(int(hits[5]['动作值'])*rate)) for rate in
              [1]+[params[f'_AxeSwing{i}AttackRate'] for i in range(2,5)]))
        table(out,'uint8_t node_index',(f'[{r["节点"]}]={i}' for i,r in enumerate(nodes,1)))
        defs=['{0}']
        gates=[]
        for r in nodes:
            node,mid,form,delta,nxt,assist,cut,start,blend,repeat,reserve,until=numeric(r,'节点 MOT 形态 剑槽变化 自动后继 强化后继 退出帧 接入帧 混合 连按间隔 跨段指令掩码 跨段截止')
            attacks=[int(i) for i in r['命中行'].split()]
            if len(attacks)>3 or any(int(hits[i]['起始延迟'])>=lengths[mid] for i in attacks):
                raise ValueError(('hit',node,attacks))
            if {nxt,assist} & EVADES or {nxt,assist}-{0}-ids or cut>=lengths[mid]:
                raise ValueError(('end',node))
            first=len(gates)
            for w in windows:
                if int(w['节点'])!=node:
                    continue
                target,alt,cmd,cond,variant,pre,begin,end,frame,fade,turn,lane,alt_fade,alt_start,neutral=numeric(
                    w,'目标 替换目标 Cmd 武器条件 选项 预输入 开始 截止 接入帧 混合 转向上限 分段 替换混合 替换接入 中立目标')
                if ((cmd!=24 and {target,alt} & (EVADES|DODGE)) or {target,alt,neutral}-{0}-DODGE-ids or cond not in (0,2,3,4,6,9)
                    or begin>=lengths[mid] or (end and begin>end)):
                    raise ValueError(('gate',w))
                gates.append(brace([target,alt,end,round(turn*65536/360),cmd,cond,variant,pre,begin,frame,fade,lane,alt_fade,alt_start,neutral]))
            free=int(not (nxt or assist or cut) and idle.get(node)==(3987 if form else 236))
            defs.append(brace([node,mid,nxt,assist,cut,start,blend,form,delta,repeat,first,len(gates)-first,
                               brace((attacks+[0]*3)[:3]),reserve,until,free]))
        if len(windows)!=len(gates):
            raise ValueError('Unknown command source')
        table(out,'struct Node nodes',defs)
        table(out,'struct Gate gates',gates)
        if __package__:from .evade_data import emit as evade_emit
        else:from evade_data import emit as evade_emit
        evade_emit(out,load,ids,lengths)
    (header.parent/'sa_clips.csv').write_text(''.join(f'{mid},{slot},{f}\n' for mid,slot,f in moves))
    print('ground tables:',len(nodes),'nodes,',len(gates),'windows')

