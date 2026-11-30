/* Existing certified TOI and flight owners, composed for isolated friction/spin. */
#include "coulomb.h"
#include "profile.h"
#include <math.h>
#include <string.h>
static const char *valid(const PsCoulombWork *w,const PsWorld *world){PsParticle bodies[8];for(unsigned i=0;i<w->step.count;i++)bodies[i]=w->step.bodies[i].sphere;return ps_contact_state_valid(world,bodies,w->step.count);}
static const char *flight(PsCoulombWork *w,const PsWorld *world,double dt){for(unsigned i=0;i<w->step.count;i++){const char *e=ps_coulomb_flight(&w->step.bodies[i].sphere,world->gravity,dt);if(e)return e;}return valid(w,world);}
const char *ps_coulomb_events(PsCoulombWork *w,const PsWorld *world,const PsRestPolicy *policy){
    double left=PS_REST_DT,elapsed=0;
    for(;;){
        PsParticle bodies[8];for(unsigned i=0;i<w->step.count;i++)bodies[i]=w->step.bodies[i].sphere;
        PsContactPairs keys;const char *error=ps_contact_pairs_discover(bodies,w->step.count,left,PS_CONTACT_PAIR_CAP,PS_CONTACT_PAIR_CAP,&keys);if(error)return error;
        PsCoulombHit hits[PS_REST_CONSTRAINT_CAP],selected[8];unsigned count=0;
        for(unsigned i=0;i<keys.pair_count;i++){
            PsContactPair key=keys.pairs[i];unsigned a=keys.slots[key.slot_a-1].source_index,b=keys.slots[key.slot_b-1].source_index;PsContactTime t;error=ps_contact_pair_time(&bodies[a],&bodies[b],left,PS_CONTACT_ROOT_CAP,&t);if(error)return error;
            if(t.hit)hits[count++]=(PsCoulombHit){a,b,PS_PLANE_CAP,t};
        }
        for(unsigned i=0;i<w->step.count;i++)for(unsigned j=0;j<world->plane_count;j++){
            PsContactTime t;error=ps_contact_plane_time(&bodies[i],&world->planes[j],world->gravity,left,PS_CONTACT_ROOT_CAP,&t);
            if(error)return !strcmp(error,"contact_rest_unsupported")?"coulomb_support_unqualified":error;
            if(t.hit)hits[count++]=(PsCoulombHit){i,PS_REST_BODY_CAP,j,t};
        }
        if(!count)return flight(w,world,left);
        double when=INFINITY;for(unsigned i=0;i<count;i++)when=fmin(when,hits[i].time.hi);
        unsigned char chosen[PS_REST_CONSTRAINT_CAP]={0};int changed;
        do{changed=0;for(unsigned i=0;i<count;i++)if(!chosen[i]&&hits[i].time.lo<=when+PS_CONTACT_TIME_TOL){chosen[i]=1;when=fmax(when,hits[i].time.hi);changed=1;}}while(changed);
        unsigned used[8]={0},n=0;
        for(unsigned i=0;i<count;i++)if(chosen[i]){
            PsCoulombHit *hit=&hits[i];if(when-hit->time.lo>4*PS_CONTACT_TIME_TOL)return "contact_group_time_unresolved";
            if(used[hit->a]++||(hit->b<PS_REST_BODY_CAP&&used[hit->b]++))return "contact_simultaneous_shared_body";
            if(n==8)return "coulomb_group";selected[n++]=*hit;
        }
        if(n>PS_CONTACT_EVENT_CAP-w->trace.count)return "contact_event_budget";
        error=flight(w,world,when);if(error)return error;
        error=ps_coulomb_impulses(w,world,policy,selected,n);if(error)return error;
        for(unsigned i=0;i<n;i++){
            PsCoulombHit *hit=&selected[i];PsContactEvent *event=&w->trace.events[w->trace.count++];event->a=bodies[hit->a].id;event->b=hit->b<PS_REST_BODY_CAP?bodies[hit->b].id:0;event->plane_id=hit->plane<world->plane_count?world->planes[hit->plane].id:0;event->time_lo=elapsed+hit->time.lo;event->time_hi=elapsed+when;w->trace.max_width=fmax(w->trace.max_width,when-hit->time.lo);
        }
        elapsed+=when;left=fmax(0,left-when);error=valid(w,world);if(error)return error;
        if(left==0)return NULL;
    }
}
