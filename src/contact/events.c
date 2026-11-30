#include "step.h"
#include "event.h"
#include "world.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#define EVENT_CANDIDATES (PS_CONTACT_PAIR_CAP+PS_CONTACT_BODY_CAP*PS_PLANE_CAP)
typedef struct {unsigned a,b,plane;PsContactTime t;} Event;
typedef struct {PsContactStep next;PsContactPairs keys;Event hits[EVENT_CANDIDATES];PsParticles plane_ledger;int event_law;unsigned support_budget;PsEventDiagnostics diag;} Work;
static const char *state_valid(Work *w,const PsWorld *world){
    const char *e=ps_contact_pairs_discover(w->next.bodies,w->next.count,0,PS_CONTACT_PAIR_CAP,PS_CONTACT_PAIR_CAP,&w->keys);if(e)return e;
    for(unsigned i=0;i<w->next.count;i++){
        const PsParticle *p=&w->next.bodies[i];
        if(!ps_particle_inside(world,p))return "contact_domain_exit";
        for(unsigned q=0;q<world->plane_count;q++){double gap=ps_plane_gap(&world->planes[q],p);if(!isfinite(gap)||gap< -PS_CONTACT_GAP_TOL)return "contact_plane_penetration";}
    }
    for(unsigned i=0;i<w->keys.pair_count;i++){
        const PsContactPair *pair=&w->keys.pairs[i];
        const PsParticle *a=&w->next.bodies[w->keys.slots[pair->slot_a-1].source_index],*b=&w->next.bodies[w->keys.slots[pair->slot_b-1].source_index];
        double rr=0;for(unsigned k=0;k<3;k++){double x=b->x[k]-a->x[k];rr+=x*x;}
        if(sqrt(rr)-a->radius-b->radius< -PS_CONTACT_GAP_TOL)return "contact_initial_overlap";
    }
    return NULL;
}
static const char *run(Work *w,const PsWorld *world,double left,const PsContactPolicy *p){
    double elapsed=0;const char *error=state_valid(w,world);if(error)return error;
    for(;;){
        PsWorld flight=*world;
        if(w->event_law){error=ps_event_support(w->next.bodies,w->next.count,world,w->support_budget,flight.gravity,&w->diag);if(error)return error;}
        error=ps_contact_pairs_discover(w->next.bodies,w->next.count,left,p->candidate_capacity,p->contact_capacity,&w->keys);if(error)return error;
        unsigned count=0;
        for(unsigned i=0;i<w->keys.pair_count;i++){
            PsContactPair key=w->keys.pairs[i];unsigned a=w->keys.slots[key.slot_a-1].source_index,b=w->keys.slots[key.slot_b-1].source_index;
            PsContactTime t;error=ps_contact_pair_time(&w->next.bodies[a],&w->next.bodies[b],left,p->root_budget,&t);if(error)return error;
            if(t.hit)w->hits[count++]=(Event){a,b,PS_PLANE_CAP,t};
        }
        for(unsigned slot=0;slot<w->keys.body_count;slot++)for(unsigned q=0;q<world->plane_count;q++){
            unsigned a=w->keys.slots[slot].source_index;PsContactTime t;
            error=ps_contact_plane_time(&w->next.bodies[a],&world->planes[q],flight.gravity,left,p->root_budget,&t);if(error)return error;
            if(t.hit)w->hits[count++]=(Event){a,PS_CONTACT_BODY_CAP,q,t};
        }
        if(!count){for(unsigned i=0;i<w->next.count;i++)ps_gravity_flight(&w->next.bodies[i],flight.gravity,left);return state_valid(w,world);}
        double earliest=INFINITY;for(unsigned i=0;i<count;i++)earliest=fmin(earliest,w->hits[i].t.hi);
        double when=earliest;unsigned char selected[EVENT_CANDIDATES]={0};int changed;
        do{changed=0;for(unsigned i=0;i<count;i++)if(!selected[i]&&w->hits[i].t.lo<=when+PS_CONTACT_TIME_TOL){selected[i]=1;when=fmax(when,w->hits[i].t.hi);changed=1;}}while(changed);
        unsigned used[PS_CONTACT_BODY_CAP]={0},events=0;
        for(unsigned i=0;i<count;i++)if(selected[i]){
            Event *h=&w->hits[i];events++;
            if(when-h->t.lo>4*PS_CONTACT_TIME_TOL)return "contact_group_time_unresolved";
            if(used[h->a]++ || (h->b<PS_CONTACT_BODY_CAP&&used[h->b]++))return "contact_simultaneous_shared_body";
        }
        if(events>p->event_budget-w->next.events)return "contact_event_budget";
        for(unsigned i=0;i<w->next.count;i++)ps_gravity_flight(&w->next.bodies[i],flight.gravity,when);
        for(unsigned i=0;i<count;i++)if(selected[i]){
            Event *h=&w->hits[i];PsParticle *a=&w->next.bodies[h->a];
            PsContactEvent *record=&w->next.event[w->next.events++];
            record->a=a->id;record->time_lo=elapsed+h->t.lo;record->time_hi=elapsed+when;
            w->next.max_time_width=fmax(w->next.max_time_width,when-h->t.lo);
            if(h->b<PS_CONTACT_BODY_CAP){
                PsParticle *b=&w->next.bodies[h->b];double loss;
                double restitution=p->restitution;
                if(w->event_law){double dot=0,r2=0;for(unsigned k=0;k<3;k++){double r=b->x[k]-a->x[k];dot+=(a->v[k]-b->v[k])*r;r2+=r*r;}if(dot/sqrt(r2)<=.1)restitution=0;}
                error=ps_contact_pair_response(a,b,restitution,&loss);if(error)return error;
                if(w->event_law)w->diag.active[ps_event_slot(h->a,h->b,PS_PLANE_CAP,w->next.count,world->plane_count)]=1;
                record->b=b->id;w->next.pair_impacts++;w->next.pair_loss+=loss;
            }else{
                PsWorld one=*world;one.plane_count=1;one.planes[0]=world->planes[h->plane];
                if(fabs(ps_plane_gap(&one.planes[0],a))>PS_CONTACT_GAP_TOL)return "contact_plane_time_unresolved";
                if(w->event_law){double closing=0;for(unsigned k=0;k<3;k++)closing-=a->v[k]*one.planes[0].normal[k];if(closing<=.1)one.planes[0].restitution=0;}
                uint64_t before=w->plane_ledger.impacts;
                error=ps_boundary_advance(a,&one,0,&w->plane_ledger);if(error)return error;
                if(w->plane_ledger.impacts!=before+1)return "contact_plane_response_unresolved";
                if(w->event_law)w->diag.active[ps_event_slot(h->a,0,h->plane,w->next.count,world->plane_count)]=1;
                record->plane_id=one.planes[0].id;w->next.plane_impacts++;w->next.plane_loss=w->plane_ledger.impact_loss;
            }
        }
        w->next.groups++;elapsed+=when;left=fmax(0,left-when);
        error=state_valid(w,world);if(error)return error;
        if(left==0)return NULL;
    }
}
static const char *advance(const PsParticle *bodies,unsigned count,const PsWorld *world,
    double dt,const PsContactPolicy *policy,PsContactStep *out,unsigned sweeps,PsEventDiagnostics *diag){
    if(!world||!policy||!out||(count&&!bodies))return "contact_argument";
    if(!isfinite(policy->restitution)||policy->restitution<0||policy->restitution>1||policy->event_budget>PS_CONTACT_EVENT_CAP||policy->root_budget>PS_CONTACT_ROOT_CAP)return "contact_policy";
    const char *error=ps_contact_world_valid(world);if(error)return error;
    Work *work=calloc(1,sizeof(*work));if(!work)return "contact_allocation";
    work->event_law=diag!=NULL;work->support_budget=sweeps;
    error=ps_contact_pairs_discover(bodies,count,dt,policy->candidate_capacity,policy->contact_capacity,&work->keys);
    if(!error){
        work->next.count=count;if(count)memcpy(work->next.bodies,bodies,count*sizeof(*bodies));
        error=run(work,world,dt,policy);
        if(!error){
            double before=0,after=0,external=0;
            for(unsigned slot=0;slot<count;slot++)for(unsigned k=0;k<3;k++){
                unsigned i=work->keys.slots[slot].source_index;
                const PsParticle *a=&bodies[i],*b=&work->next.bodies[i];
                before+=.5*a->mass*a->v[k]*a->v[k];after+=.5*b->mass*b->v[k]*b->v[k];
                external+=a->mass*world->gravity[k]*(b->x[k]-a->x[k]);
            }
            double loss=work->next.pair_loss+work->next.plane_loss;
            if(!isfinite(after)||!isfinite(loss)||!isfinite(external)||fabs(after-before-external+loss)>1e-8*fmax(1,before+after+fabs(external)+loss))error="contact_energy_residual";
        }
        if(!error){memcpy(out,&work->next,sizeof(*out));if(diag)*diag=work->diag;}
    }
    free(work);return error;
}
const char *ps_contact_advance(const PsParticle *b,unsigned n,const PsWorld *w,double dt,const PsContactPolicy *p,PsContactStep *out){return advance(b,n,w,dt,p,out,0,NULL);}
const char *ps_contact_advance_event(const PsParticle *b,unsigned n,const PsWorld *w,const PsContactPolicy *p,unsigned sweeps,PsContactStep *out,PsEventDiagnostics *diag){
    if(!diag||n>PS_REST_BODY_CAP||sweeps<1||sweeps>64)return "event_policy";
    return advance(b,n,w,PS_REST_DT,p,out,sweeps,diag);
}
