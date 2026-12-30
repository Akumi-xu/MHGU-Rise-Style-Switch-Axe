"""Read Slash Axe BHVT resistance tags. Normal builds only read the CSV."""
import csv
import json
import sys
from pathlib import Path

from ground_data import DATA, HERE, integer, load

LIGHT, HEAVY = 0x60A1358B, 0x3B6D77F0
TABLE = '招式霸体'
COLUMNS = '节点 MOT 招式 原名 轻抗标签节点 轻抗截止 强抗标签节点 强抗截止 独立计时事件 说明'

# Display names only. Combat lookup always uses the FSM node, including when
# two nodes play the same MOT or the next clip starts partway through.
NAMES = {
    296:'拔斧',299:'斧横斩接变形',302:'拔斧替换',3985:'装填',3986:'装填收势',4041:'原地变剑',
    4042:'剑直斩',4044:'变剑直斩',4056:'剑二连斩',4058:'变形二连上捞接剑横斩',4060:'左上捞接剑横斩',
    4065:'属性解放突刺',4066:'解放前段',
    4067:'解放连打',4068:'普通解放终结',4069:'普通解放弱终结',4070:'解放取消',4072:'空解落地突刺',
    4073:'压缩解放起手',4074:'压缩解放爆炸',4080:'原地变斧',4081:'斧直斩',4084:'二段变形接斧直斩',4085:'斧突进斩',
    4088:'挥舞右起手',4089:'挥舞左一',4090:'挥舞循环',4097:'挥舞左二三',4098:'挥舞左起手',
    4099:'挥舞右一二',4101:'强化敲打接入',4102:'二段变形左起手',4103:'斧上捞斩',4106:'斧横斩',
    4109:'变斧横斩',4110:'方向变斧',4111:'金刚连斧接横斩',4116:'剑右上捞斩',4119:'剑左上捞斩',
    4121:'飞天连击',4122:'斧转剑二连上捞斩',4124:'拔剑',4126:'挥舞左收势',4127:'挥舞右收势',
    4128:'横扫斩',4129:'横扫收势',4130:'横扫变剑',4132:'零解附着',4133:'零解连打',
    4134:'零解完整终结',4135:'零解提前引爆',4136:'零解终结下落',4137:'零解终结落地',
    4138:'零解取消下落',4139:'零解取消落地',4141:'零解提前引爆准备',
    4161:'空中斧起手',4162:'空中斧攻击',4163:'空中斧循环',4164:'空中斧落地',4165:'空中斧收势',
    4166:'空中变斧起手',4167:'空中斧接横斩',4168:'疾翔拔斧',4169:'疾翔斧攻击',4170:'空中变斧攻击',
    4173:'空中剑起手',4174:'空中剑攻击',4175:'空中剑循环',4176:'空中剑落地',4177:'空中剑收势',
    4178:'空中变剑起手',4179:'疾翔拔剑',4180:'疾翔剑攻击',4181:'空中变剑攻击',4184:'空中变剑连段',
    4205:'剑空解起手',4206:'斧空解起手',4207:'空解突刺',4208:'空解循环',4210:'空解突刺分支',
    4211:'突进直斩',4218:'斧斩击充能',4219:'剑斩击充能',4221:'斧金刚连斧',4222:'剑金刚连斧',
    4224:'金刚接横斩转向',4225:'金刚接变剑',4226:'金刚接变剑转向',
    4227:'剑飞翔龙剑',4228:'飞翔龙剑滞空',4229:'飞翔龙剑落地',4230:'斧飞翔龙剑',
    4231:'飞翔龙剑空中突进',4232:'飞翔龙剑起跳',4233:'飞翔龙剑循环',4234:'飞翔龙剑下落着地',
    4235:'空中直接飞翔龙剑',4238:'飞翔龙剑失败起手',4239:'飞翔龙剑失败起跳',
    4240:'飞翔龙剑失败循环',4241:'飞翔龙剑失败落地',
    4307:'后撤斩',4311:'强化敲打',4326:'后撤变形',4410:'剑转斧二连斩',4437:'二段变形壹',
    4438:'二段变形壹强化',4439:'左二段变形壹',4441:'左二段变形壹强化',4442:'二段变形贰',
    4449:'二段变形右起手',4450:'斧铁虫丝步伐右',4451:'斧铁虫丝步伐左',
    4453:'剑铁虫丝步伐左',4454:'剑铁虫丝步伐右',4459:'剑属性充填反击准备',
    4460:'反击架势',4461:'反击架势结束',4462:'反击架势扣槽',4463:'斧属性充填反击准备',
    4464:'属性充填反击释放',4465:'属性充填反击成功',4468:'二段变形左起手后段',
}


def label(i, r):
    if i in NAMES:
        return NAMES[i]
    form = '剑' if int(r['形态']) else '斧'
    if i in (2946,2947,4474,4475):
        return form+'疾替'+('A' if i in (2946,4474) else 'B')
    direction={'front':'前','back':'后','left':'左','right':'右'}
    side=next((d for k,d in direction.items() if 'esc_'+k in r['原名']),'')
    if 2937<=i<=2940 or 4476<=i<=4479:
        return form+side+'先驱'
    if 'esc_' in r['原名']:
        return form+side+('垫步' if i in (3993,3994,3995,4004) else '回避')
    if 4185<=i<=4189:
        return '空中装填'
    if '_to_' in r['原名'] or int(r['MOT'])>=300:
        target=int(r['自动后继'])
        return form+'衔接→'+NAMES.get(target,str(target))+' F'+r['接入帧']
    return form+'移动或着地'


def extract(src,rows):
    # The JSON action list alone omits attr & 0x20 and its active child tags.
    sys.path.insert(0,str(HERE.parent/'hbg_mobile_repair/rise_audio_source_20261115'))
    from inspect_rise_fsm import parse_nodes
    raw=(src/'slashaxe.motfsm2.43').read_bytes()
    nodes,_=parse_nodes(raw,include_tags=True)
    index={n['id']:i for i,n in enumerate(nodes)}
    if len(index)!=len(nodes) or len(nodes)!=len(rows):
        raise ValueError('Slash Axe FSM index changed')
    for i,n in enumerate(nodes):
        if (i,n['name'],index.get(n['parent']))!=(rows[i]['id'],rows[i]['name'],rows[i]['parent']):
            raise ValueError(('Slash Axe BHVT/RSZ mismatch',i))

    def tagged(i,tag):
        while i is not None:
            if tag in nodes[i]['tags']:
                return i
            i=rows[i]['parent']
        return None

    def window(i,tag):
        owner=tagged(i,tag)
        if owner is not None:
            # These two nodes share the carrier with 4220, an untagged
            # no-motion state. Its commands and exit are folded in by GU.
            if i in (4218,4219):
                edge,=[e for e in rows[i]['edges'] if e['kind']=='state' and e['target']==4220]
                if edge['timing'][0]!=2 or tagged(4220,tag) is not None:
                    raise ValueError(('Charger handoff changed',i))
                return owner,integer(edge['timing'][2])
            return owner,'全段'
        children=[e['target'] for e in rows[i]['edges'] if e['kind']=='child']
        active=[j for j in children if tag in nodes[j]['tags']]
        if not active:
            return '',''
        first,=active
        if [e['target'] for e in rows[i]['edges'] if e['kind']=='start']!=[first]:
            raise ValueError(('Conditional armor child',i))
        edge,=[e for e in rows[first]['edges'] if e['kind']=='state']
        if edge['cond']['cls']!='Fsm2ConditionMotionEnd' or not edge['cond']['args']['v2_Condition']:
            raise ValueError(('Conditional armor exit',i))
        mode,_,end,*_=edge['timing']
        if mode==1:  # motion end, including 4237 -> itself
            return first,'全段'
        if mode!=2 or tagged(edge['target'],tag) is not None or end<=0:
            raise ValueError(('Unexpected armor exit',i))
        return first,integer(end)

    def timers(i):
        details=[]
        for n,offset in ([(4466,0),(4467,24)] if i==4464 else [(i,0)]):
            for a in rows[n]['actions']:
                if not a or not a['args'].get('v0_Enabled',True):
                    continue
                p=a['args']
                kind=a['cls']
                if kind.endswith('DamageReduce'):
                    desc=f"减伤{p['_ReduceRate']}%"
                elif kind.endswith('SuperArmorSetTimer'):
                    desc='轻抗'
                elif kind.endswith('HyperArmorSetTimer'):
                    desc='强抗'
                else:
                    continue
                start=offset+integer(p['_AddFrame'])
                details.append(f"{desc} F{start}–{start+integer(p['_AddTime'])}")
        return ' / '.join(details)

    notes={4074:'F70 接入，F72 强抗及减伤事件已禁用，承接前段减伤到 F72',
           4090:'循环命中子节点 4237',4129:'自动收势承接 F98 至 F100 间的实际强抗余量',
           4130:'沿用横扫动作帧，转剑直斩从 F38 播放',
           4141:'原作轻抗，GU 仍在附着约束中，沿用附加强抗至 4135',
           4218:'F100 切 4220',4219:'F100 切 4220',
           4464:'4466 在 F24 切 4467，F0–35 可反击（包含 F35）',
           4465:'自身强抗独立于释放段余量，前 10 帧无敌'}
    result=[]
    for r in load('地面节点'):
        i=int(r['节点'])
        if rows[i]['name']!=r['原名']:
            raise ValueError(('Slash Axe node changed',i))
        result.append([i,r['MOT'],label(i,r),r['原名'],*window(i,LIGHT),*window(i,HEAVY),timers(i),notes.get(i,'')])
    return result


def snapshot(src,out,rows,write):
    write(out/(TABLE+'.csv'),COLUMNS,extract(src,rows))


def emit(out):
    # Same compact indexing as sa_ground.h, including the zero fallback.
    records=load(TABLE)
    ids=lambda data:[(r['节点'],r['MOT'],r['原名']) for r in data]
    if ids(records)!=ids(load('地面节点')):
        raise ValueError('Rebuild the Slash Axe armor snapshot before compiling')
    def end(value):
        if value=='全段':
            return 255
        if value and not 0<int(value)<255:
            raise ValueError(('Invalid armor end',value))
        return int(value or 0)
    out.write('static const struct SaArmorWindow { uint8_t light,heavy; } sa_armor[]={{0,0},\n')
    for r in records:
        out.write('{%d,%d},\n'%(end(r['轻抗截止']),end(r['强抗截止'])))
    out.write('};\n')


if __name__=='__main__':
    src=HERE.parents[1]/'02_build/制作资料/曙光斩斧原作_20261218'
    result=extract(src,json.loads((src/'fsm.json').read_text(encoding='utf8')))
    if sys.argv[1:]==['--write']:
        with (DATA/(TABLE+'.csv')).open('w',encoding='utf-8-sig',newline='') as f:
            writer=csv.writer(f)
            writer.writerow(COLUMNS.split())
            writer.writerows(result)
    elif [list(map(str,r)) for r in result]!=[list(r.values()) for r in load(TABLE)]:
        raise ValueError('Armor snapshot differs from the original FSM')
    print('BHVT mapped',len(result),'light',sum(bool(r[4]) for r in result),
          'heavy',sum(bool(r[6]) for r in result),'limited light',sum(isinstance(r[5],int) for r in result))
