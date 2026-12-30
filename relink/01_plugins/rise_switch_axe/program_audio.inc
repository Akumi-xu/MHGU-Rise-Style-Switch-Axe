/* WEL program cues sampled on the same simulation clock as the weapon.
 * Scope every loop to the local actor and the request that started it. */
static void current_sound(bool on){
    if(av.current==on)return;
    if(on&&!audio_bank())return;
    play_sa(on?SND_COIL:SA_COIL_STOP,0);
    av.current=on;
}
static void surge_sound(void){
    if(av.surge_gap>0.f)return;
    play_sa(SND_SURGE,0);
    av.surge_gap=6.f;
}
static void hang_note(unsigned req){
    float p[4]={0};
    /* The tether belongs to the local hunter. Its anchor goes away on
     * escape or attack, so keep a body fallback for the final tail. */
    if(silk.kind&&silk_owner(av.actor))play_sa(req,silk.tip);
    else {joint_at(av.actor,BODY,p);play_sa(req,p);}
}
static void hang_hum(bool on){
    if(av.hum==on)return;
    if(on&&!audio_bank())return;
    if(on)hang_note(SND_HANG);
    else play_sa(SA_HANG_STOP,0);
    av.hum=on;
}
static void hang_notes(unsigned slot,float f){
    bool active=(slot==WIRE_HANG_START||slot==WIRE_HANG_LOOP)&&wiredash.phase==DASH_HANG;
    if(!active){
        if(av.hanging){
            hang_hum(false);
            hang_note(SND_UNHOOK);
            av.hanging=false;
        }
        return;
    }
    /* The two adjacent ranges use the same WEL owner. Never emit a
     * release or duplicate the intro at 62 F404 -> 63 F0. */
    if(slot==WIRE_HANG_START&&f<6.f)return;
    av.hanging=true;
    hang_hum(true);
    if(slot!=WIRE_HANG_START)return;
    static const unsigned beats[]={9,17,140,261};
    for(unsigned k=0;k<ARRAY_SIZE(beats);k++){
        if((av.cast_notes&(1u<<k))||f<beats[k])continue;
        av.cast_notes|=1u<<k;
        if(f-beats[k]<6.f)hang_note(k?SND_CHIRP:SND_CATCH);
    }
}
static void current_pose(Word a,bool paused){
    if(!a||a!=av.actor)return;
    bool drawn=sa_weapon_in_hand(a)&&FIELD(int16_t,a,0x13d6)>0;
    bool sword=drawn&&FIELD(Word,a,0x3328);
    bool high=drawn&&sa_hud.high>0;
    if(paused){current_sound(false);hang_hum(false);return;}
    if((sword&&!av.sword)||(high&&!sword&&av.sword))surge_sound();
    av.sword=sword;
    /* The sword and the charged axe share their continuous event. Carry
     * it through form changes and through the 181 -> 182 stance handoff. */
    current_sound(drawn&&(sword||high||av.stance));
}
static void jet_sound(const struct FeedbackKey *q){
    /* A seek into a running vent restores the visual, not its old attack. */
    if(av.f-q->frame>3.f)return;
    for(unsigned i=0;i<ARRAY_SIZE(sa_jet_keys);i++){
        const uint16_t *k=sa_jet_keys[i];
        if(k[0]!=av.mid||k[1]!=q->frame||k[2]!=q->id)continue;
        /* In continuous thrusts, the two vents can open in less than one
         * second. Preserve the motor across 118 and skip the doubled jet. */
        if(q->id==51&&av.vent_gap>0.f)return;
        play_sa(av.alt_jet?SND_JET_ALT:SND_JET,0);
        av.alt_jet=!av.alt_jet;
        if(q->id==50||q->id==51)av.vent_gap=60.f;
        return;
    }
}
static void mark_sound(unsigned slot,float delay,const float *pos){
    /* Every live mark is updated each tick. The sole rising edge is the
     * new delay created when a real blade contact obtains a queue slot. */
    if(slot>=ARRAY_SIZE(av.pin))return;
    if(delay>av.pin[slot])play_sa(SND_PIN,pos);
    av.pin[slot]=delay;
}
static void recall_ready(Word a,unsigned i){
    float p[4]={0};
    Word m=pin_joint_matrix(a,12);
    if(m)for(unsigned k=0;k<3;k++)p[k]=FIELD(float,m,48+k*4);
    else joint_at(a,BODY,p);
    av.ready|=1u<<i;
    /* Aiki has its own refund callback. Only a natural expiry reaches here. */
    play_sa(SND_AIKI_THREAD+av.variant,p);
    av.variant=(av.variant+1)%3;
    forge_log(1,"[rise-sa] recall ready slot=%u wrist=%u",i,!!m);
}
static void pool_with_recall(Word a,float step){
    float before[3];
    for(unsigned i=0;i<3;i++)before[i]=book_session.remaining[i];
    tick_pool(a,step);
    if(!a||a!=av.actor||!(step>0))return;
    for(unsigned i=0;i<3;i++){
        float left=book_session.remaining[i],*in=av.inbound+i;
        if(before[i]<=0.f||left>before[i]){*in=0;continue;}
        if(left<=0.f){*in=0;recall_ready(a,i);continue;}
        float delta=before[i]-left;
        if(!(delta>0))continue;
        if(*in>0.f)*in*=left/before[i];
        else if(left*step<=60.f*delta){
            *in=left*step/delta;
            forge_log(1,"[rise-sa] recall start slot=%u ticks100=%u",i,(unsigned)(100.f*(*in)));
        }
    }
}
