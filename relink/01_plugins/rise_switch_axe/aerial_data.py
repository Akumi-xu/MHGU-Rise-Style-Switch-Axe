"""Read only the local Sunbreak FSM, PLW and Slash Axe RCOL for air routes."""
from pathlib import Path
import csv,json,struct,uuid
from ground_data import DATA, active, load, integer

# Primary, alternative and grounded versions have distinct source commands.
DRAW_NODES=(164,165,168,466,467,468,470,471,472,456,668,669,670,671,672,673,677,
            1066,1067,1068,1069,1071,1075,1080,1082,1117,1118,1119,1120,
            1122,1123,1124,1125,1127,1128,1130,1131,1163,1164,1166,1167,1168,1169,1170,1171)
LEDGE=(528,529,553,555,4148,4149,4193,4194)
TOUCH=(4134,4135,4136,4138,4162,4163,4169,4170,4174,4175,4180,4181,4185,4186,
       4207,4208,4210,4228,4231,4232,4233,4235,4239,4240)
HITS=(15,23,24,25,31,39,40,42)
# The new capsules are appended after v0.8's 5 native and 3 discharge shapes.
GU_SHAPE={0:10,1:8,2:9,3:11,4:6,5:7}

def reload_limit(raw,node):
    # Local expression referenced by reload_fly -> check_frame. Its comparison
    # stores the callback and a typed float operand, not a MotionEnd key.
    tag=uuid.UUID(node['edges'][0]['cond']['args']['v3_Expression']).bytes_le
    at=raw.index(tag,raw.index(b'RSZ\0'))
    def u64(p):return struct.unpack_from('<Q',raw,p)[0]
    for _ in range(3):
        expr=u64(at+32)
        if 0<expr<len(raw)-256 and raw[expr+192:expr+203]==b'CompareNode':break
        at=raw.index(tag,at+16)
    else:raise ValueError('reload fly expression')
    if raw[expr+224:expr+233]!=b'ValueNode' or struct.unpack_from('<I',raw,expr+216)[0]!=5:
        raise ValueError('unknown landing comparison')
    return integer(struct.unpack_from('<f',raw,expr+248)[0])

def geometry(dest,write):
    raw=(dest/'slashaxe.rcol.20').read_bytes()
    groups,_,requests=struct.unpack_from('<3Q',raw,48)
    def string(off):return raw[off:off+110].decode('utf-16le',errors='ignore').split(chr(0))[0]
    out=[]
    for hit in range(1,len(load('命中'))):
        index,group,slot,_,name=struct.unpack_from('<4IQ',raw,requests+48*hit)
        if index!=hit or group not in GU_SHAPE:raise ValueError((hit,index,group))
        count,_,shape=struct.unpack_from('<IIQ',raw,groups+80*group+32)
        b1,b2=struct.unpack_from('<QQ',raw,shape+48)
        if count!=1 or string(b1)!=string(b2) or struct.unpack_from('<I',raw,shape+72)[0]!=4:
            raise ValueError(('capsule',hit))
        x,y,z,_,u,v,w,_,radius=struct.unpack_from('<9f',raw,shape+80)
        out.append([hit,string(name),group,slot,GU_SHAPE[group],string(b1),
                    *(round(100*q,3)for q in (x,y,z,u,v,w,radius))])
    write(DATA/'武器判定.csv','命中行 名称 RCOL组 组内序号 GU形状 挂点 x1 y1 z1 x2 y2 z2 半径',out)
    write(DATA/'空中判定.csv','命中行 名称 RCOL组 组内序号 GU形状 挂点 x1 y1 z1 x2 y2 z2 半径',[row for row in out if row[0] in HITS])

def route_index(write):
    # An index of the exact source records, separate from the per-MOT clocks.
    # Cmd 37/38 points at a skill selector, so keep its original target and mask.
    phases={n['节点']:n for n in load('空中动作')}
    routes=[]
    for name,kind in (('空中拔刀窗口','拔刀'),('地面窗口','持武'),('虫技起手窗口','虫技')):
        for e in load(name):
            node=e['节点']
            if node not in phases and kind!='拔刀':continue
            cmd=e['Cmd']
            button=e.get('按键') or {'2':'X','21':'X','22':'R','37':'ZL+X','38':'ZL+A'}[cmd]
            pre,open_,end=[int(e[k]) for k in ('预输入','开始','截止')]
            routes.append([kind,int(node),phases.get(node,{}).get('MOT',''),int(e['顺序']),e['引用'],
                           button,cmd,e.get('武器条件',''),e.get('选项',e.get('替换条件','')),
                           e.get('技号掩码',''),pre,max(0,open_-pre),open_,end,e.get('目标',e.get('原目标')),
                           e.get('替换目标',''),e.get('接入帧',''),e.get('混合',''),e.get('转向上限','')])
    routes.sort(key=lambda row:(row[1],row[3]))
    write(DATA/'空中派生.csv','类别 节点 MOT 顺序 引用 按键 Cmd 武器条件 选项 技号掩码 预输入 最早按键 开始 截止 目标 替换目标 接入帧 混合 转向上限',routes)
    return len(routes)

def snapshot(dest,rows,write):
    import build_motions as bm
    bank=bm.MotionList((dest/'plw_slashaxe_100.motlist.528').read_bytes())
    geometry(dest,write)
    limit=reload_limit((dest/'slashaxe.motfsm2.43').read_bytes(),rows[4190])
    windows=[]
    for node in DRAW_NODES:
        for e in rows[node]['edges']:
            a=(e['cond']or{}).get('args',{})
            if a.get('CmdType') not in (2,21,22) or e['kind']!='state':continue
            windows.append([node,rows[node]['name'],e['pos'],e['ref'],a['CmdType'],
                            integer(a['PreFrame']),integer(a['StartFrame']),integer(a['EndFrame']),e['target']])
    write(DATA/'空中拔刀窗口.csv','节点 名称 顺序 引用 Cmd 预输入 开始 截止 目标',windows)
    touch=[]
    for i in TOUCH:
        e,=[e for e in rows[i]['edges'] if 'ConditionIsGround' in (e['cond']or{}).get('cls','')]
        gate=integer(e['cond']['args'].get('_StartFrame',0))
        targets=rows[4190]['edges'] if i==4185 else (e,)
        for j,link in enumerate(targets):
            target=link['target']
            end=next((integer(a['_Frame'])for k,a in active(rows[target])if k=='PlayerHitDeleteAction2'),0)
            touch.append([i,gate,limit if i==4185 and j==0 else -1,target,integer(link['timing'][3]),
                          integer(link['timing'][4]),end])
    write(DATA/'空中落地.csv','节点 最早触地 早落界限 目标 接入帧 混合 删除判定',touch)
    velocity=[]
    for i in (529,553,4148,4193,678,679,4134,4135,4232,4239,4305,4306,4371,4372):
        a,=[a for k,a in active(rows[i])if k.endswith('AccelSet')]
        fields=[round(f*100,6) for f in (*a['Accel'],*a['AccelResist'])]
        velocity.append([i,rows[i]['name'],a['_type'],a['_CoordType'],*fields])
    write(DATA/'空中初速.csv','节点 名称 类型 坐标 X Y Z AX AY AZ',velocity)
    phases=[]
    for n in load('地面节点'):
        i=int(n['节点'])
        if not (i in LEDGE or i in (2946,2947,4059,4072,4115,4141,4474,4475) or 528<=i<=566 or
                4134<=i<=4210 or 4227<=i<=4241):continue
        m=int(n['MOT'])
        clip=bm.convert(bank,m,fps=60)
        track=next(t for t in clip['tracks'] if t['usage']==4)
        xyz=bm.relative_root(track['values'])
        mode=next((k.split('Fsm2')[-1]for k,a in active(rows[i]) if 'Accel' in k),'Root')
        phases.append([i,n['原名'],m,len(xyz)-1,mode,*(round(v,4)for v in xyz[-1][:3]),
                       n['命中行'],n['剑槽变化'],n['自动后继'],n['接入帧'],n['混合']])
    write(DATA/'空中动作.csv','节点 原名 MOT 末帧 移动方式 根X 根Y 根Z 命中行 剑槽 自动后继 接入帧 混合',phases)
    print('SA routes:',route_index(write))
    print('SA air:',len(phases),'states,',len(windows),'draws,',len(touch),'touchdowns, reload compare',limit)

def generate(run):
    with (run/'sa_air.h').open('w',encoding='ascii') as out:
        def table(name,spec,filename,keys,flt=False):
            out.write('static const struct '+spec+' '+name+'[]={\n')
            for v in load(filename):
                parts=[v[k] for k in keys.split()]
                if flt:parts=[parts[0]]+[str(float(x))+'f' for x in parts[1:]]
                out.write('    {'+','.join(parts)+'},\n')
            out.write('};\n')
        table('air_touch','SaTouch','空中落地','节点 最早触地 早落界限 目标 接入帧 混合 删除判定')
        table('air_vectors','SaVector','空中初速','节点 Y Z AY AZ',True)
        table('air_draws','SaDraw','空中拔刀窗口','节点 Cmd 预输入 开始 截止')
        out.write('static const uint8_t sa_shape[]={\n')
        for h in load('武器判定'):out.write('    ['+h['命中行']+']='+h['GU形状']+',\n')
        out.write('};\n')

if __name__=='__main__':
    from source_sa import table
    root=DATA.parents[2]/'02_build/制作资料/曙光斩斧原作_20261218'
    snapshot(root,json.loads((root/'fsm.json').read_text('utf8')),table)
