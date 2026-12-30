"""Read-only v67/x86 -> common LMT model format probe, NOT a retargeter.

Layout references (independently checked against the user's GU file):
https://github.com/PredatorCZ/RevilLib/blob/master/src/mtf_lmt/animation.inl
https://github.com/PredatorCZ/RevilLib/blob/master/src/mtf_lmt/bone_track.inl
No RevilLib implementation is embedded. Codec decoding uses the locally
installed mhw-anim-tools core. No files in either game's data are written.
"""
from pathlib import Path
from collections import Counter
import hashlib
import json
import math
import struct
import sys

PROJECT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(PROJECT.parents[1]/'.cache/mhw_anim_tools_core'))
from core.formats.lmt.reader import read_lmt_file
from core.formats.lmt.model import LmtAction, LmtActionHeader, LmtTrack, LmtTrackHeader, LmtInterpolationBasis
from core.formats.lmt.decoder import decode_action_tracks

def read_gu(data,clip):
    magic,version,count=struct.unpack_from('<4sHH',data)
    assert magic==b'LMT\0' and version==67 and clip<count
    def values(fmt,offset):
        assert offset>0 and offset+struct.calcsize(fmt)<=len(data),(fmt,offset)
        return struct.unpack_from(fmt,data,offset)
    offset=values('<I',8+clip*4)[0]
    track_offset,n,frames,loop=values('<IIIi',offset)
    assert n<2048 and frames<100000
    translation=values('<4f',offset+16)
    rotation=values('<4f',offset+32)
    tracks=[]
    for i in range(n):
        p=track_offset+36*i
        codec,usage,joint,bone,weight,size,buffer,*tail=values('<BBBBfII4fI',p)
        basis=tuple(tail[:4]);lerp=tail[4]
        assert usage<=4 and codec<=15
        assert not size or (buffer>0 and buffer+size<=len(data))
        assert all(math.isfinite(x) for x in basis+(weight,))
        ranges=values('<8f',lerp) if lerp else None
        tracks.append(LmtTrack(LmtTrackHeader(codec,usage,joint,0,-1 if bone==255 else bone,
            weight,size,buffer,basis,lerp),data[buffer:buffer+size],
            LmtInterpolationBasis(tuple(ranges[:4]),tuple(ranges[4:])) if ranges else None))
    header=LmtActionHeader(clip,track_offset,n,frames,loop,(0,0,0),translation,
        rotation,data[offset+48],b'\0\0',0,(0,0,0,0,0),0)
    return LmtAction(header,tuple(tracks))
