"""Drawn Switch Axe evades, separate from silkbind Wire Step and wirefall."""
from pathlib import Path
import struct

# Target, left/right/back stick types. Switch Skill Swap uses the live stick
# while the regular attack selector reads the direction of the successful B.
SELECTORS={241:(5,4,7),3996:(5,4,7),2936:(12,11,15),4469:(12,11,15)}
FREE=(236,237,252,253,3987,3989,4017,4018)


def snapshot(src,out,rows,write):
    from ground_data import active,integer,EVADES,BOOK,WALK
    common=(src/'playeruserdataquestcommon.user.2').read_bytes()
    if len(common)!=1832:raise ValueError('Resolve QuestCommon.EscapeMutekiTimerData')
    actions=[]
    for i in sorted(EVADES):
        node=rows[i]
        act=dict(active(node))
        kind=act['PlayerFsm2EscapeMutekiTimer']['Type']
        cost=act['PlayerFsm2ActionSubStamina'+('ForUtsusemi' if kind==9 else '')]
        escape=act['PlayerFsm2ActionEscape']
        if kind not in (0,9) or cost['_frame'] or cost['_FrameCheckType']:
            raise ValueError(('unexpected escape',i))
        ticks,=struct.unpack_from('<f',common,1088+4*kind)
        actions.append([i,node['name'],act['PlayerPlayMotion2']['v4_MotionID'],escape['_EscapeType'],
                        kind,round(ticks,4),cost['_staminaValue'],integer(cost['_frame']),
                        integer(escape['_ElementDebuffReduceFrame'])])
    write(out/'回避动作.csv','节点 原名 MOT 回避类型 无敌类型 无敌帧 原作耐力 扣除帧 异常削减帧',actions)
    directions=[]
    for i,types in SELECTORS.items():
        edges=[e for e in rows[i]['edges'] if e['kind']=='state']
        if len(edges)!=4 or edges[-1]['cond']:raise ValueError(('selector',i))
        field='_stickInputType' if i in (241,3996) else 'CmdType'
        selected={e['cond']['args'][field]:e for e in edges[:-1]}
        left,right,back=[selected[t] for t in types]
        directions.append([i,field,*types,*[e['target'] for e in (edges[-1],left,right,back)]])
    write(out/'回避方向.csv','判定节点 判定 左值 右值 后值 默认 左 右 后',directions)
    free=[]
    for i in FREE:
        e,=[e for e in rows[i]['edges'] if e['kind']=='state' and (e['cond']or{}).get('args',{}).get('CmdType')==24]
        a=e['cond']['args']
        swap,=[p for p in rows[i]['edges'] if p['kind']=='state' and
               (p['cond']or{}).get('args',{}).get('CmdType')==196]
        relay,=[p['target'] for p in rows[swap['target']]['edges'] if p['kind']=='start']
        blue,red=[p['target'] for p in rows[relay]['edges'] if p['kind']=='state']
        if swap['cond']['args']['StartFrame']:raise ValueError(('free swap',i))
        free.append([i,rows[i]['name'],e['target'],integer(a['PreFrame']),integer(a['StartFrame']),
                     integer(a['EndFrame']),integer(e['timing'][4]),e['ref'],red,blue,integer(swap['timing'][4])])
    write(out/'自由回避.csv','节点 原名 目标 预输入 开始 截止 混合 引用 朱 苍 疾替混合',free)
    walk=[]
    for i in sorted(EVADES|BOOK|WALK):
        for e in rows[i]['edges']:
            if e['kind']!='state' or (e['cond']or{}).get('cls')!='PlayerFsm2ConditionStick':continue
            a=e['cond']['args']
            if a['CmdType'] in (28,29,30):continue # automatic low ledges
            target=e['target']
            if a['CmdType'] not in (2,3,4) or target not in (1884,292,252,237,4024,4017,797,1888,4319,4249,1886,4317):
                raise ValueError(('stick exit',i,target,a))
            front=back=0
            if target==292:
                special,default=[v for v in rows[target]['edges'] if v['kind']=='state']
                if special['cond']['args']['CmdType']!=15 or default['cond']:raise ValueError('292')
                back,front=special['target'],default['target']
            elif target in (1884,797,4249):front=back=target
            elif target in (1886,4317):
                # Non-bubble stop. Foam-specific states require Rise conditions.
                stop,=[p['target'] for p in rows[target]['edges'] if p['kind']=='state' and not p['cond']]
                front=back=stop
            elif target==237:front=back=797
            walk.append([i,e['pos'],a['CmdType'],integer(a['CkFrame']),integer(a['_CkEndFrame']),
                         target,front,back,integer(e['timing'][4]),e['ref'],integer(e['timing'][3])])
    write(out/'回避移动.csv','节点 顺序 摇杆 开始 截止 原始目标 常规动作 后向动作 混合 引用 接入帧',walk)


def emit(out,load,ids,lengths):
    actions=load('回避动作')
    evades={int(row['节点']) for row in actions}
    selectors=load('回避方向')
    directions=[tuple(int(row[k]) for k in '判定节点 默认 左 右 后'.split()) for row in selectors]
    free=load('自由回避')
    if ({d[0] for d in directions}!=SELECTORS.keys() or len(evades)!=len(actions)
        or {x for d in directions for x in d[1:]}|{int(r['目标'])for r in free}!=evades
        or evades-ids or {int(r['节点'])for r in free}!=set(FREE)):
        raise ValueError('Incomplete evade routes')
    for form in (0,1):
        spec,={(int(r['目标']),int(r['混合']),int(r['预输入']),int(r['开始']),int(r['截止']))
               for r in free if (int(r['节点'])>3000)==form}
        if spec[2:]!=(0,0,0):raise ValueError(('free',spec))
        swap,={tuple(int(r[k]) for k in ('朱','苍','疾替混合'))for r in free if (int(r['节点'])>3000)==form}
        if set(swap[:2])-ids:raise ValueError(('idle swap',swap))
        out.write(f'#define SA_SWAP_{form} {{{swap[0]},{swap[1]},{swap[2]}}}\n')
        out.write(f'#define SA_FREE_ROLL_{form} {spec[0]}u\n#define SA_FREE_BLEND_{form} {spec[1]}u\n')
    if {int(r['原作耐力']) for r in actions}!={750}:raise ValueError('GU debit mapping changed')
    out.write('static const struct EscapeRoute escape_routes[]={\n')
    for row in directions:out.write('{%d,%d,%d,%d,%d},\n'%row)
    out.write('};\nstatic const struct Escape escape_nodes[]={\n')
    for row in actions:
        # Sunbreak EscapeType 2 is a Step. GU's 2 is a dive, not a Step.
        typ,frame,mid=(int(row[key]) for key in ('回避类型','异常削减帧','MOT'))
        if typ not in (0,2) or not 0<=frame<min(256,lengths[mid]) or (not frame and typ):
            raise ValueError(('escape reduction',row))
        out.write('{%s,%d,%d,%.4ff},\n'%(row['节点'],int(typ==2),frame,float(row['无敌帧'])))
    out.write('};\nstatic const struct WalkExit escape_moves[]={\n')
    nodes={int(r['节点']):int(r['MOT']) for r in load('地面节点')}
    for row in load('回避移动'):
        i,stick,at,end,front,back,blend,start=[int(row[k]) for k in '节点 摇杆 开始 截止 常规动作 后向动作 混合 接入帧'.split()]
        if {front,back}-{0}-ids or at>=lengths[nodes[i]] or at>end:raise ValueError(('walk',row))
        out.write('{%d,%d,%d,%d,%d,%d,%d,%d},\n'%(i,front,back,end,stick,at,blend,start))
    out.write('};\n')
