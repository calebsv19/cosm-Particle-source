#include "pairs.h"
#include "sweep.h"
#include <fenv.h>
#include <math.h>
#include <string.h>
static int body_valid(const PsParticle *p){
    if(!p->id || p->deposited || p->collector_id || !isfinite(p->mass) ||
       p->mass<.001 || p->mass>1000 || !isfinite(p->radius) ||
       p->radius<.001 || p->radius>1)return 0;
    for(unsigned k=0;k<3;k++)if(!isfinite(p->x[k]) || fabs(p->x[k])>1000 ||
       !isfinite(p->v[k]) || fabs(p->v[k])>100)return 0;
    return 1;
}
const char *ps_contact_pairs_discover(const PsParticle *bodies,unsigned count,
    double dt,unsigned candidate_capacity,unsigned contact_capacity,PsContactPairs *out){
    if(!out || (count && !bodies))return "pair_argument";
    if(count>PS_CONTACT_BODY_CAP)return "contact_body_capacity";
    if(candidate_capacity>PS_CONTACT_PAIR_CAP || contact_capacity>PS_CONTACT_PAIR_CAP)return "pair_capacity_range";
    if(!isfinite(dt) || dt<0 || dt>.001)return "pair_interval";
    if(fegetround()!=FE_TONEAREST)return "pair_rounding";
    PsContactPairs staged;memset(&staged,0,sizeof staged);staged.body_count=count;
    for(unsigned i=0;i<count;i++){
        if(!body_valid(&bodies[i]))return "contact_body_range";
        unsigned pos=i;
        while(pos && staged.slots[pos-1].id>bodies[i].id){staged.slots[pos]=staged.slots[pos-1];pos--;}
        staged.slots[pos]=(PsContactSlot){bodies[i].id,i};
    }
    for(unsigned i=1;i<count;i++)if(staged.slots[i-1].id==staged.slots[i].id)return "contact_duplicate_id";
    for(unsigned i=0;i<count;i++)for(unsigned j=i+1;j<count;j++){
        staged.pair_visits++;
        if(!ps_contact_swept_candidate(&bodies[staged.slots[i].source_index],
            &bodies[staged.slots[j].source_index],dt))continue;
        if(staged.pair_count==candidate_capacity)return "candidate_capacity";
        if(staged.pair_count==contact_capacity)return "contact_work_capacity";
        staged.pairs[staged.pair_count++]=(PsContactPair){staged.slots[i].id,staged.slots[j].id,i+1,j+1};
    }
    memcpy(out,&staged,sizeof staged);return NULL;
}
