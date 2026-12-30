"""Calibrate only the private Switch Axe bank, before appending stop rows."""
import struct
from collections import defaultdict
import numpy as np
from stage_cb_audio_balance import WAVE_TYPE, linear, short_rms, peak, samples, request_rows, limit_wave

# Sunbreak event -> target loudest 80 ms and per-voice peak (dBFS).
# Shared layers reserve room for blades, phials and simultaneous GU hit audio.
LEVELS={
    # Axe, sword, heavy attacks and the spinning blade
    2381905071:(-14.5,-5.5),2864767711:(-15,-5.5),1100300146:(-13.5,-5),
    1967453068:(-16.5,-6.5),2271402754:(-17.5,-7),
    # Transform, catch, return and reload
    183382474:(-19,-8),726663792:(-19.5,-8),745177596:(-19.5,-8),
    1282387190:(-19.5,-8),1650460038:(-20,-9),2832487800:(-20,-9),
    2781937287:(-17,-7),2997162498:(-18,-7),
    # Paired wirebug cost, swap button and low continuous weapon current
    3221981207:(-23,-11),2817556911:(-21,-10),3095018955:(-32,-20),
    # Sustained hang, latch, periodic chirp, release
    3225460223:(-34,-21),1820840108:(-21,-10),1360205634:(-25,-13),3989849300:(-26,-14),
    # Wire, release, recovery and charge
    1132506516:(-18,-8),1581932623:(-18,-8),1709857607:(-15.5,-5.5),
    99774188:(-17,-6.5),3339378252:(-13.5,-3.5),
    # Amped state, phials, thrust and discharge
    817228823:(-18,-7),1316585879:(-19,-8),3628310333:(-17,-7),
    3753655645:(-18,-7),626732910:(-17,-8),1482539075:(-16.5,-6.5),
    # Swap, recovery and the three simultaneous Redirection layers.
    826545896:(-19,-9),1546253860:(-19,-9),867282596:(-18,-9),
    1992402952:(-22,-12),2458617415:(-21,-12),
    # Counter stance, strike and success
    3835871042:(-18,-7),3264761182:(-15,-5.5),133008622:(-15.5,-5.5),4079136981:(-18,-7),
}

def calibrate(members,key,catalog,cues,ids,work):
    flags,table=members[key]
    offsets=request_rows(table)
    table=bytearray(table)
    waves={}
    report=[]
    for index,event,_,wem,old,pitch in catalog:
        private=index>=ids['CONTACT']
        k='sound/se/forge/rise_sa/wav/w'+str(4000000000+index if private else wem),WAVE_TYPE
        waveflags,wave=members[k]
        pos=offsets[index]+36
        dry,aux=struct.unpack_from('<2f',table,pos)
        assert dry==old
        target,ceiling=LEVELS[event]
        if event==1482539075 and index==ids[event]:
            target,ceiling=-18,-9 # low layer, played with the transient
        pcm=samples(wave)
        if index in (ids['JET'],ids['JET_ALT'],ids['PIN']):target,ceiling=-20,-9
        if index==ids['TWO']+1:target,ceiling=-27,-14
        if event==3264761182:target,ceiling=-99,0
        if event==133008622:
            # Keep both Sunbreak pitches. Lift only the original metal partials
            # (4.4, 5.9, 7.7 kHz) through the first strike, not the blast tail.
            from scipy.signal import butter,sosfiltfilt
            ring=sosfiltfilt(butter(3,[3600,8500],fs=48000,btype='bandpass',output='sos'),pcm)
            pcm=pcm+ring*np.interp(np.arange(len(pcm))/48000,[0,.105,.235],[2.6,2.6,0])
            target,ceiling=-99,-3.6
        if index==ids['WYVERN']:target,ceiling=-13,-7.5
        if index==ids['WYVERN_HI']:target,ceiling=-12,-4.5
        before=short_rms(pcm*linear(dry))
        if index==ids['CONTACT']:
            # A short treble accent sliced from the weapon's own spark.
            # The decay ends before the next attached strike.
            from scipy.signal import butter,sosfilt
            pcm=sosfilt(butter(2,780,fs=48000,btype='highpass',output='sos'),pcm[:5568])
            pcm[-2208:]*=np.linspace(1.,0.,2208)**2
            before=short_rms(pcm*linear(dry))
            target,ceiling=-20,-9
        if index==ids['DETONATE']:target,ceiling=-15.5,-9.0
        if index==ids['DETONATE_HI']:target,ceiling=-15,-5.35
        if index==ids[626732910]:
            # A single long alternative instead of summing correlated
            # random-container siblings. Lift the quieter end of ZSD.
            pcm=pcm*np.interp(np.arange(len(pcm))/48000,[0,2.15,2.6,3.45,4.3],[1,1,1.65,1.65,1])
            target,ceiling=-15.5,-6.5
        gain=dry+max(0.,target-before)
        counter=ids['COUNTER_BLAST']<=index<=ids['COUNTER_BLAST_HI']
        looping=index in (ids['COIL'],ids['HANG'])
        original=event==3264761182 or counter or looping
        if event==133008622:gain=-1.35
        if counter:gain=dry-3.
        if looping:
            # Retain the authored intro and ADPCM loop history. The level
            # stays under the short attack even during the quiet stance.
            from stage_cb_source_audio import loop_bounds
            from stage_cb_audio_balance import native_loop_wave
            wav=work/(str(4000000000+index)+'.wav')
            loop=loop_bounds(wav.with_suffix('.wem').read_bytes())
            if not loop or not 0<=loop[0]<loop[1]<=len(pcm):raise ValueError(('SA loop',index,loop))
            wave,_=native_loop_wave(wave,wav,loop)
            members[k]=(waveflags&0xc0000000)|len(wave),wave
            pcm=samples(wave)
            gain=min(ceiling-peak(pcm),target-short_rms(pcm))
        limited=not original and (private or index==ids[626732910] or gain>0 or peak(pcm)+gain>ceiling)
        if limited:
            wave=limit_wave(wave,pcm*linear(gain-ceiling)*.87,work,release_ms=12)
            out=samples(wave)
            if len(out)!=len(pcm) or np.corrcoef(pcm,out)[0,1]<.93:
                raise ValueError(('SA limiter',index,len(out),len(pcm),np.corrcoef(pcm,out)[0,1]))
            gain=min(ceiling-peak(out),ceiling-20*np.log10(.87))
            members[k]=(waveflags&0xe0000000)|len(wave),wave
            pcm=out
        # MOT 179 stacks both sweeps and three mechanism transients.
        if event in (2381905071,2864767711,745177596,2832487800,1650460038):gain-=1.
        # Wire Step overlaps the transformation on a sword start.
        if event in (1132506516,1581932623,1282387190):gain-=1.
        if not original and (private or index==ids[626732910] or event==133008622):gain-=1.25
        struct.pack_into('<2f',table,pos,gain,aux-dry+gain)
        signal=pcm*linear(gain)
        waves[index]=signal if not pitch else np.interp(np.arange(0,len(signal),2**(pitch/1200)),np.arange(len(signal)),signal)
        report.append([index,event,wem,round(before,2),round(short_rms(signal),2),round(peak(signal),2),round(gain,3),int(limited)])
    members[key]=flags,bytes(table)
    tracks=defaultdict(list)
    for mid,frame,kind,event,_ in cues:
        if not kind:tracks[mid].append((frame,ids[event]))
    for mid,frame,event in [(164,90,99774188),(165,90,99774188),(181,0,3835871042),(185,2,133008622),(184,23,3264761182)]:
        tracks[mid].append((frame,ids[event]))
    for mid,frame in [(151,70),(146,0),(149,18),(119,0)]:
        start=ids['DETONATE'] if mid in (119,146) else ids[1482539075]
        tracks[mid].extend((frame,start+j) for j in range(2))
    # Continuous recordings span several motion clips. The stop request
    # cuts the motor only, and the delayed phials are independent.
    for m in (157,166,184):tracks[m]+=[(0,ids['TWO']),(0,ids['TWO']+1)]
    from sa_audio_events import JET_KEYS
    for m,f,_ in JET_KEYS:tracks[m].append((f,ids['JET']))
    tracks[168].append((58,ids['PIN']))
    for key,end,beats,stop in [(-10,128,[6,21,36,51,86,106],23),
                               (-11,194,[1,9,43,55,68,80,93,105,118,130,143,155],5)]:
        tracks[key]=[(0,ids[626732910])]+[(f,ids['CONTACT']) for f in beats]
        if key==-11:tracks[key]+=[(f+20,ids[1316585879]) for f in beats]
        tracks[key]+=[(end,ids['DETONATE']+i) for i in range(2)]+[(end+stop,ids[3628310333])]
    for i in range(3):
        tracks[-1-i]=[(0,ids['PAGE_PRESS']),(0,ids[826545896]),(0,ids[867282596]),(0,ids[1992402952]+i),(1,ids[2458617415])]
    tracks[-4]=[(0,ids['PAGE_PRESS']),(0,ids[826545896]),(39,ids[1546253860])]
    for i,gap in enumerate((17,20,23,25,22)):
        tracks[-5-i]=[(0,ids[1581932623]),(gap,ids[1132506516])]
    tracks[-12]=[(0,ids['WYVERN']),(0,ids['WYVERN_HI'])]
    for alt,success in enumerate((ids[133008622],ids['SUCCESS_ALT'])):
        for gap in (0,1,7):
            tracks[-13-gap-10*alt]=[(0,ids[3264761182]),(1,ids['COUNTER_BLAST']),
                                    (1,ids['COUNTER_BLAST_HI']),(gap+2,success),(gap,ids[817228823])]
    worst=(-999,0,0)
    for mid,rows in tracks.items():
        for speed in (1,1.3):
            if mid in (-10,-11) and speed!=1:continue
            parts=[(round(f*800/speed),waves[i][:((151 if mid==-10 else 199)*800)] if mid in (-10,-11) and i==ids[626732910] else waves[i]) for f,i in rows]
            audio=np.zeros(max(at+len(w) for at,w in parts))
            for at,w in parts:audio[at:at+len(w)]+=w
            if mid in (-10,-11) or mid<=-13:print("SA discharge stack",mid,round(peak(audio),2))
            worst=max(worst,(peak(audio),mid,speed))
    print('SA dry stack peak %.2f dBFS, MOT %d speed %.1f'%worst)
    if worst[0]>-1:raise ValueError(worst)
    return report
