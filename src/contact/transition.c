/* Bounded transition scheduler. Model time remains the existing exact outer tick. */
#include "transition.h"
#include "profile.h"
#include "world.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
static double energy(const PsCoulombWork *w){double k=0;for(unsigned i=0;i<w->step.count;i++)k+=ps_coulomb_energy(&w->step.bodies[i].sphere);return k;}
static const char *state_valid(PsCoulombWork *w,const PsWorld *world){PsParticle p[8];for(unsigned i=0;i<w->step.count;i++)p[i]=w->step.bodies[i].sphere;return ps_contact_state_valid(world,p,w->step.count);}
static double pair_gap(const PsParticle *a,const PsParticle *b,double *closing){double d=0,v=0;for(unsigned k=0;k<3;k++){double r=b->x[k]-a->x[k];d+=r*r;v+=r*(a->v[k]-b->v[k]);}*closing=v/sqrt(d);return sqrt(d)-a->radius-b->radius;}
static const char *advance(PsCoulombWork *w,const PsWorld *world,const PsRestPolicy *policy,PsCoulombWork *trial){
 double left=.001,elapsed=0;
 while(left>0){
  *trial=*w;PsParticle acceleration[8];double h=left;const char *e=ps_transition_segment(trial,world,policy,left,&h,acceleration);if(e)return e;
  PsCoulombHit hits[76];unsigned count=0;double when=INFINITY;
  for(unsigned a=0;a<w->step.count;a++)for(unsigned b=a+1;b<w->step.count;b++){
   const PsParticle *pa=&w->step.bodies[a].sphere,*pb=&w->step.bodies[b].sphere;double closing,gap=pair_gap(pa,pb,&closing);if(gap<=PS_CONTACT_GAP_TOL&&fabs(closing)<=PS_REST_VELOCITY_TOL)continue;
   PsContactTime t;e=ps_contact_accelerated_pair_time(pa,pb,acceleration[a].v,acceleration[b].v,h,64,&t);if(e)return e;if(t.hit){hits[count++]=(PsCoulombHit){a,b,PS_PLANE_CAP,t};when=fmin(when,t.hi);}
  }
  for(unsigned a=0;a<w->step.count;a++)for(unsigned q=0;q<world->plane_count;q++){
   const PsParticle *p=&w->step.bodies[a].sphere;const PsPlane *plane=&world->planes[q];double v=0;for(unsigned k=0;k<3;k++)v+=p->v[k]*plane->normal[k];if(ps_plane_gap(plane,p)<=PS_CONTACT_GAP_TOL&&fabs(v)<=PS_REST_VELOCITY_TOL)continue;
   PsContactTime t;e=ps_contact_plane_time(p,plane,acceleration[a].v,h,64,&t);if(e)return e;if(t.hit){
    /* A new plane event during curved support has non-polynomial flight.
       It is outside this qualified two-contact transition envelope. */
    if(w->step.count==2){double closing;double gap=pair_gap(&w->step.bodies[0].sphere,&w->step.bodies[1].sphere,&closing);if(gap<=PS_CONTACT_GAP_TOL&&fabs(closing)<=PS_REST_VELOCITY_TOL)return "transition_curved_arrival_unqualified";}
    hits[count++]=(PsCoulombHit){a,PS_REST_BODY_CAP,q,t};when=fmin(when,t.hi);}
  }
  if(!count){*w=*trial;elapsed+=h;left=fmax(0,left-h);e=state_valid(w,world);if(e)return e;continue;}
  /* Trial solver evaluations consume the same total budget even when a nearer
     event supersedes their uncommitted pose/loss. */
  w->step.sweeps=trial->step.sweeps;
  if(when>0){double accepted=when;e=ps_transition_segment(w,world,policy,when,&accepted,acceleration);if(e)return e;elapsed+=accepted;left=fmax(0,left-accepted);if(accepted<when-1e-15)continue;}
  if(w->trace.count==PS_CONTACT_EVENT_CAP)return "contact_event_budget";
  unsigned chosen=0;for(unsigned i=0;i<count;i++)if(hits[i].time.lo<=when+PS_CONTACT_TIME_TOL){if(when-hits[i].time.lo>4*PS_CONTACT_TIME_TOL)return "contact_group_time_unresolved";chosen++;}
  if(chosen!=1)return "contact_simultaneous_shared_body";
  PsParticle original[8],out[8];for(unsigned i=0;i<w->step.count;i++)original[i]=w->step.bodies[i].sphere;
  double before=energy(w);PsRestStep d;e=ps_transition_project(w,world,policy,original,original,1,0,out,&d);if(e)return e;
  for(unsigned i=0;i<w->step.count;i++)w->step.bodies[i].sphere=out[i];double loss=before-energy(w);if(loss< -1e-8*fmax(1,before))return "transition_impact_energy";w->step.dissipation+=fmax(0,loss);ps_transition_record(w,world,&d,1);
  for(unsigned i=0;i<count;i++)if(hits[i].time.lo<=when+PS_CONTACT_TIME_TOL){PsCoulombHit *hit=&hits[i];PsContactEvent *event=&w->trace.events[w->trace.count++];event->a=original[hit->a].id;event->b=hit->b<8?original[hit->b].id:0;event->plane_id=hit->plane<world->plane_count?world->planes[hit->plane].id:0;event->time_lo=elapsed-when+hit->time.lo;event->time_hi=elapsed;w->trace.max_width=fmax(w->trace.max_width,when-hit->time.lo);}
  e=state_valid(w,world);if(e)return e;
 }
 return NULL;
}
const char *ps_contact_transition_step(const PsContactBody *input,unsigned count,const PsWorld *world,const PsRestPolicy *policy,PsRestStep *out,PsCoulombTrace *trace){
 if(!world||!policy||!out||(count&&!input))return "transition_argument";
 if(count>2)return "transition_body_capacity";
 if(!isfinite(policy->restitution)||policy->restitution<0||policy->restitution>1||!isfinite(policy->friction)||policy->friction<0||policy->friction>1||!policy->sweeps||policy->sweeps>64||policy->constraint_capacity>76)return "transition_policy";
 const char *e=ps_contact_world_valid(world);if(e)return e;unsigned slots=(count?count*(count-1)/2:0)+count*world->plane_count;if(slots>policy->constraint_capacity)return "rest_contact_capacity";
 PsCoulombWork *w=calloc(2,sizeof(*w));if(!w)return "transition_allocation";w->step.count=count;w->step.constraint_count=slots;
 for(unsigned i=0;i<count;i++){w->step.bodies[i]=input[i];memcpy(w->step.bodies[i].sphere.omega,input[i].omega,sizeof(input[i].omega));memcpy(w->step.bodies[i].sphere.orientation,input[i].orientation,sizeof(input[i].orientation));}w->step.energy_before=energy(w);
 e=state_valid(w,world);if(!e)e=advance(w,world,policy,w+1);
 if(!e){for(unsigned i=0;i<count;i++){
  PsContactBody *b=&w->step.bodies[i];memcpy(b->omega,b->sphere.omega,sizeof(b->omega));memcpy(b->orientation,b->sphere.orientation,sizeof(b->orientation));for(unsigned k=0;k<3;k++)w->step.gravity_position_work+=input[i].sphere.mass*world->gravity[k]*(b->sphere.x[k]-input[i].sphere.x[k]);for(unsigned q=0;q<world->plane_count;q++)w->step.penetration=fmax(w->step.penetration,-ps_plane_gap(&world->planes[q],&b->sphere));for(unsigned j=0;j<i;j++){double closing;w->step.penetration=fmax(w->step.penetration,-pair_gap(&b->sphere,&w->step.bodies[j].sphere,&closing));}
 }
 double scale=fmax(1,energy(w)+w->step.energy_before+fabs(w->step.gravity_position_work)+w->step.dissipation);if(fabs(energy(w)-w->step.energy_before-w->step.gravity_position_work+w->step.dissipation)>1e-8*scale)e="transition_energy_residual";
 w->step.gravity_kick_work=w->step.gravity_position_work;
 }
 if(!e){for(unsigned i=0;i<slots;i++)w->step.active_constraints+=w->active[i]!=0;*out=w->step;if(trace)*trace=w->trace;}free(w);return e;
}
