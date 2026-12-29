#pragma once
enum { SA_PROLONG, SA_PHIAL_BOOST, SA_BLADESCALE, SA_WIND, SA_MAIL, SA_TALENTS };
static inline unsigned sa_level(unsigned flags,unsigned skill){
    return (flags>>(16+skill*2))&3u;
}
static inline unsigned sa_count(unsigned flags){
    unsigned n=0;
    for(unsigned i=0;i<SA_TALENTS;i++)n+=sa_level(flags,i)!=0;
    return n;
}
static inline unsigned sa_change(unsigned flags,unsigned skill,unsigned level){
    unsigned shift=16+2*skill;
    return (flags&~(3u<<shift))|(level<<shift);
}
static inline bool sa_valid(unsigned flags){
    return !(flags>>27)&&sa_level(flags,SA_PHIAL_BOOST)<=1&&sa_count(flags)<=3;
}
