/* Solver composition, excluded from frozen reader. Caller owns staged storage. */
#include "profile.h"
#include "rest.h"
#include "event.h"
#include "coulomb.h"
#include "transition.h"
#include "three.h"
#include <math.h>
#include <string.h>
const char *ps_contact_runtime_step(PsParticles *s,const PsWorld *w,uint64_t sample){
    PsContactBody bodies[PS_REST_BODY_CAP];PsRestStep result;
    if(s->count>PS_REST_BODY_CAP)return "rest_body_capacity";
    for(unsigned i=0;i<s->count;i++){bodies[i].sphere=s->live[i];memcpy(bodies[i].omega,s->live[i].omega,sizeof(bodies[i].omega));memcpy(bodies[i].orientation,s->live[i].orientation,sizeof(bodies[i].orientation));}
    PsRestPolicy policy={w->contact.restitution,w->contact.friction,w->contact.sweeps,w->contact.capacity};
    const char *error=w->contact.enabled==PS_CONTACT_THREE_LAW?ps_contact_three_step(bodies,s->count,w,&policy,&result,NULL):w->contact.enabled==PS_CONTACT_TRANSITION_LAW?ps_contact_transition_step(bodies,s->count,w,&policy,&result,NULL):w->contact.enabled==PS_CONTACT_COULOMB_LAW?ps_contact_coulomb_step(bodies,s->count,w,&policy,&result,NULL):w->contact.enabled==PS_CONTACT_EVENT_LAW?ps_contact_event_step(bodies,s->count,w,&policy,&result):ps_contact_constrained_step(bodies,s->count,w,&policy,&result);if(error)return error;
    PsContactLedger *l=&s->contact;l->enabled=1;l->constraints=result.constraint_count;l->active=result.active_constraints;l->sweeps=result.sweeps;
    l->dissipation+=result.dissipation;l->kick_work+=result.gravity_kick_work;l->position_work+=result.gravity_position_work;l->integration_defect+=result.integration_defect;
    l->normal_residual=result.normal_residual;l->tangent_residual=result.tangent_residual;l->penetration=result.penetration;
    const double totals[]={l->dissipation,l->kick_work,l->position_work,l->integration_defect};for(unsigned k=0;k<4;k++)if(!isfinite(totals[k])||fabs(totals[k])>1e24)return "contact_ledger_range";
    for(unsigned i=0;i<s->count;i++){s->live[i]=result.bodies[i].sphere;memcpy(s->live[i].omega,result.bodies[i].omega,sizeof(s->live[i].omega));memcpy(s->live[i].orientation,result.bodies[i].orientation,sizeof(s->live[i].orientation));
        for(unsigned t=0;t<s->track_count;t++)if(s->tracks[t].id==s->live[i].id)ps_track_append(&s->tracks[t],&s->live[i],sample,1);}
    return ps_ledger_valid(s)?NULL:"ledger_range";
}
