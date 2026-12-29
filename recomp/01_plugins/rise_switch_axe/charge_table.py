"""Join the extracted FSM debits to the RCOL contact clocks for the user table."""
from pathlib import Path
import csv

def write(directory):
    def records(name):
        with (directory/(name+'.csv')).open(encoding='utf-8-sig') as f:
            return list(csv.DictReader(f))
    nodes=records('地面节点')
    hits=records('命中')
    bursts=records('瓶爆')
    shells={4068:0,4069:1,4134:2,4135:3,4074:4}
    with (directory/'剑槽与觉醒.csv').open('w',encoding='utf-8-sig',newline='') as f:
        w=csv.writer(f)
        w.writerow('节点 MOT FSM名称 本段剑槽变化 过渡已支付时 命中来源 命中帧或相对延迟 动作值 每击觉醒 强化每击觉醒 全中觉醒 强化全中觉醒'.split())
        for n in nodes:
            key=int(n['节点'])
            paid=any(prev['自动后继']==n['节点'] and prev['剑槽变化']==n['剑槽变化'] and
                     int(n['剑槽变化'])<0 and key!=4067 for prev in nodes)
            lead=[n['节点'],n['MOT'],n['原名'],n['剑槽变化'],'不重复扣除' if paid else '']
            rows=[('近战 '+s,hits[int(s)],0) for s in n['命中行'].split()]
            if key in shells:
                idx=shells[key]
                rows.insert(0,('瓶爆 '+str(idx),bursts[idx],{4074:70,4135:18}.get(key,0)))
            if not rows:w.writerow(lead+['','','',0,0,0,0])
            for j,(source,h,offset) in enumerate(rows):
                frames=[offset+int(h['起始延迟'])]
                for interval in h['多段间隔'].split():
                    frames.append(frames[-1]+int(interval))
                value=int(h['特殊值'])
                w.writerow((lead if not j else lead[:3]+['同段',''])+
                           [source,' '.join(map(str,frames)),h['动作值'],value,round(1.3*value,1),
                            value*len(frames),round(value*len(frames)*1.3,1)])
        h=bursts[6]
        w.writerow(['高出力','','真实命中后',0,'','瓶爆 6','+'+h['起始延迟'],h['动作值'],0,0,0,0])

if __name__=='__main__':write(Path(__file__).parent/'原作数据')
