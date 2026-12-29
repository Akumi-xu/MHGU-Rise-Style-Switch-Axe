/* Slash Axe 1859 -> 1855 -> 1859. Cumulative horizontal distance of
 * plc_Field_000_016, root 255:4, patch_001 entry 33641, 60 Hz. */
static const float pivot_path[]={
    0.0000f,3.7933f,6.8267f,9.1276f,11.0158f,12.6007f,
    13.7740f,14.7393f,15.6017f,16.4642f,17.0746f,17.7762f,
    18.4779f,19.5353f,21.3616f,24.2297f,28.3149f,33.6232f,
    40.0628f,47.1026f,54.2892f,61.4621f,68.6350f,75.9342f,
    83.2334f,88.2722f,93.3110f,98.3498f,103.8226f,109.5948f,
    115.8146f,122.0345f,128.2544f,134.7838f,141.3132f,147.8426f,
    154.5669f,161.2911f,167.6862f,174.0813f,180.2002f,186.3191f,
    192.4380f,198.5569f,204.9556f,
};
/* 1862 -> 1847 -> 1862. Same field bank, MOT41, independent of MOT16. */
static const float sprint_path[]={
    0.0000f,7.8164f,15.8803f,24.4758f,33.5015f,42.3355f,
    50.2341f,57.7427f,64.4742f,69.5203f,73.0586f,75.6038f,
    77.3934f,78.6226f,79.2856f,79.9485f,80.1629f,80.3774f,
    80.7621f,81.1468f,82.0280f,83.4503f,85.5756f,88.5508f,
    91.5259f,95.0055f,99.0594f,103.5418f,108.4112f,113.2807f,
    118.2739f,123.2671f,128.3431f,133.4191f,138.4085f,143.3980f,
    148.3874f,153.6648f,158.9423f,164.4804f,170.0185f,175.8876f,
    182.0991f,188.7351f,195.3711f,202.5260f,209.6810f,217.1844f,
    224.6878f,232.3114f,239.9351f,247.2133f,254.4916f,260.2894f,
    265.6530f,
};
extern bool sa_plain_run(Word a,bool sprint);
static struct {
    Word actor,area,bank,action,row,outgoing;
    uint16_t aim,origin,yaw,start_aim,stick;
    int arc;
    float age;
    bool active,sprint;
} pivot;
static float pivot_at(const float *path,unsigned end,float f){
    if(f>=end)return path[end];
    unsigned k=(unsigned)f;
    return path[k]+(path[k+1]-path[k])*(f-k);
}
static Word sa_field_root(Word a,Word b,Word c,Word d){
    unsigned n=H(a,0x250a),m=H(a,0x4b4),phase=BYTE(a,5);
    bool run=n==1&&m==4&&phase==2;
    bool sprint=(n==13&&m==38&&phase==1)||((n==15||n==2)&&m==4&&phase==2);
    float dt=F(a,0x1c),t=F(a,0x514),ny=F(a,0x1084);
    Word row=U(a,0x590),area=BYTE(a,0x1054);
    if((!run&&!sprint)||!sample_walk||BYTE(a,0x2505)||BYTE(a,0x2ed3)||
       (U(a,0x2514)&0x400)||H(a,0x1410)<102||!(ny>.995f&&ny<=1.001f)||
       !(dt>0.f&&dt<=2.f&&t>=0.f&&t<=51.f)||!row||
       (U(row,0)!=0xff000404&&U(row,0)!=0xff000403)||
       !U(row,12)||!ground_ready(a)||!sa_plain_run(a,sprint)){
        pivot.actor=0;
        return native_escape_root(a,b,c,d);
    }
    uint16_t aim=H(a,0x14a0),yaw=H(a,0xfec);
    bool same=pivot.actor==a&&pivot.bank==combat.bank&&pivot.area==area&&pivot.sprint==sprint;
    /* GU aligns target with the displayed yaw for one bind sample
     * when entering or leaving the monster-facing sprint. */
    uint16_t stick=H(a,0x140c);
    bool join=same&&sprint&&pivot.action!=n&&pivot.stick==stick;
    if(join&&aim==yaw)aim=pivot.aim;
    if(!same||pivot.action!=n)
        pivot.outgoing=join&&pivot.active&&pivot.action==2&&n==13?pivot.row:0;
    pivot.action=n;pivot.stick=stick;pivot.row=row;
    int change=(int16_t)(aim-pivot.aim);
    if(!same||(uint16_t)(aim-pivot.start_aim+4096)>8192)pivot.active=false;
    /* Require a strong reversal from a settled heading. Preserve GU
     * starts and corners. Keep one turn sign through +/-180 stick noise. */
    if(same&&(change>=27307||change<=-27307)&&
       (uint16_t)(pivot.aim-pivot.yaw+2048)<=4096){
        pivot.active=true;
        pivot.age=0;
        pivot.origin=pivot.yaw;
        pivot.start_aim=aim;
        pivot.arc=(int16_t)(aim-pivot.origin);
    }
    pivot.actor=a;pivot.bank=combat.bank;pivot.area=area;pivot.aim=aim;
    pivot.yaw=yaw;pivot.sprint=sprint;
    if(pivot.active){
        /* PlayerPlayMotion2 speed is 1.25 on 1847 and 1 on 1855.
         * Only the imported curve and turn use this clock. */
        float next=pivot.age+dt*(sprint?1.25f:1.f);
        unsigned last=sprint?54:44;
        const float *path=sprint?sprint_path:pivot_path;
        float length=pivot_at(path,last,next)-pivot_at(path,last,pivot.age);
        /* GU has already adjusted the previous root for a loop wrap.
         * Shorten only this sample, before the normal collision pass.
         * The native sampler installs its real endpoint for the next tick. */
        float end=walk_at(row,t).axis[2],step=end-F(a,0x568);
        if(join){
            pivot.age=next;
            if(next>=last)pivot.active=false;
            return native_escape_root(a,b,c,d);
        }
        /* GU adds a separate 2.5-unit forward stride to the two full
         * sprint carriers. 2/15 has no such extra stride. */
        if(n==2||n==13)length-=2.5f*dt;
        if(!(step>=0.f&&step<20.f*dt)){pivot.actor=0;return native_escape_root(a,b,c,d);}
        if(step>length)F(a,0x568)=end-length;
        /* GU 0x954a68 samples each root with stride 0x140 and updates
         * its own previous translation. During 4 -> 38 the outgoing
         * sprint still contributes up to 95% of the blended step.
         * Cap both inputs to the same distance; GU applies the weights. */
        if(pivot.outgoing&&n==13&&U(a,0x4a4)>=2){
            Word old=a+0x140;
            float weight=F(old,0x4f8),time=F(old,0x514);
            if(H(old,0x4b4)!=4||U(old,0x590)!=pivot.outgoing||
               !(weight>0.f&&weight<1.f&&time>=0.f&&time<=51.f)){
                pivot.outgoing=0;
            }else{
                float z=walk_at(pivot.outgoing,time).axis[2],stride=z-F(old,0x568);
                if(stride>0.f&&stride<20.f*dt&&stride>length)F(old,0x568)=z-length;
            }
        }
        /* MOT16 crosses the start plane at F16. MOT41 first brakes,
         * then changes direction near F17 and resumes at F25. */
        float begin=sprint?9.f:0.f;
        if(pivot.age<begin+16.f){
            float u=(next-begin)/16.f;
            u=u<0.f?0.f:u>1.f?1.f:u;
            float progress=.5f*u*(1.f+u*(3.f-2.f*u));
            int arc=pivot.arc+(int16_t)(aim-pivot.start_aim);
            H(a,0xfec)=pivot.yaw=pivot.origin+(int)(arc*progress);
        }
        pivot.age=next;
        if(next>=last)pivot.active=false;
    }
    return native_escape_root(a,b,c,d);
}
