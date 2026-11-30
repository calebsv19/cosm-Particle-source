/* Certified arrival coordinator for exactly three axial plastic spheres. */
#include "three.h"
#include "profile.h"
#include <math.h>
#include <fenv.h>
#include <stdlib.h>
#include <string.h>
static void order(const PsParticle *p,unsigned index[3]){for(unsigned i=0;i<3;i++){unsigned j=i;while(j&&p[index[j-1]].x[0]>p[i].x[0]){index[j]=index[j-1];j--;}index[j]=i;}}
static const char *flight(PsCoulombWork *w,const PsWorld *world,double t){
 PsParticle p[3];for(unsigned i=0;i<3;i++){w->step.bodies[i].sphere.x[0]+=t*w->step.bodies[i].sphere.v[0];p[i]=w->step.bodies[i].sphere;}return ps_three_state(world,p,3);
}
static const char *advance(PsCoulombWork *w,const PsWorld *world,const PsRestPolicy *policy){
 double left=PS_REST_DT,elapsed=0;unsigned groups=0;
 for(;;){
  PsParticle p[3];for(unsigned i=0;i<3;i++)p[i]=w->step.bodies[i].sphere;unsigned sorted[3];order(p,sorted);
  PsContactTime times[2]={{0}};double when=INFINITY;
  for(unsigned i=0;i<2;i++){const char *e=ps_contact_pair_time(&p[sorted[i]],&p[sorted[i+1]],left,PS_CONTACT_ROOT_CAP,&times[i]);if(e)return e;if(times[i].hit)when=fmin(when,times[i].hi);}
  if(!isfinite(when))return flight(w,world,left);
  if(groups++==2)return "three_event_budget";
  /* Transitive certified interval grouping. Wider ambiguous clusters refuse. */
  unsigned chosen[2]={0};int changed;
  do {changed=0;for(unsigned i=0;i<2;i++)if(!chosen[i]&&times[i].hit&&times[i].lo<=when+PS_CONTACT_TIME_TOL){chosen[i]=1;when=fmax(when,times[i].hi);changed=1;}}while(changed);
  for(unsigned i=0;i<2;i++)if(chosen[i]&&when-times[i].lo>4*PS_CONTACT_TIME_TOL)return "three_group_time_unresolved";
  const char *e=flight(w,world,when);if(e)return e;PsCoulombHit hits[2];unsigned n=0;
  for(unsigned i=0;i<2;i++){
   unsigned a=sorted[i],b=sorted[i+1];double gap=w->step.bodies[b].sphere.x[0]-w->step.bodies[a].sphere.x[0]-.25;
   /* Existing touching neighbors join the unilateral solve; future roots outside
      this group never join early merely because their geometric gap is small. */
   if(chosen[i]||(!times[i].hit&&fabs(gap)<=PS_CONTACT_GAP_TOL)){
    hits[n++]=(PsCoulombHit){a,b,PS_PLANE_CAP,{0}};
    PsContactEvent *event=&w->trace.events[w->trace.count++];event->a=p[a].id;event->b=p[b].id;event->time_lo=elapsed+(chosen[i]?times[i].lo:when);event->time_hi=elapsed+when;
    w->trace.max_width=fmax(w->trace.max_width,event->time_hi-event->time_lo);
   }
  }
  e=ps_three_impulses(w,policy,hits,n);if(e)return e;
  elapsed+=when;left=fmax(0,left-when);if(left==0)return NULL;
 }
}
const char *ps_contact_three_step(const PsContactBody *input,unsigned count,const PsWorld *world,const PsRestPolicy *policy,PsRestStep *out,PsCoulombTrace *trace){
 if(!world||!policy||!out||(count&&!input))return "three_argument";
 if(count!=3)return "three_body_count";
 if(fegetround()!=FE_TONEAREST)return "three_rounding";
 if(policy->restitution!=0||policy->friction!=0||policy->sweeps<1||policy->sweeps>64||policy->constraint_capacity<3||policy->constraint_capacity>76)return "three_policy";
 PsParticle particles[3];for(unsigned i=0;i<3;i++){particles[i]=input[i].sphere;memcpy(particles[i].omega,input[i].omega,sizeof(input[i].omega));memcpy(particles[i].orientation,input[i].orientation,sizeof(input[i].orientation));}
 const char *e=ps_three_state(world,particles,3);if(e)return e;
 PsCoulombWork *w=calloc(1,sizeof(*w));if(!w)return "three_allocation";w->step.count=3;w->step.constraint_count=3;
 for(unsigned i=0;i<3;i++){w->step.bodies[i]=input[i];w->step.bodies[i].sphere=particles[i];w->step.energy_before+=ps_coulomb_energy(&particles[i]);}
 e=advance(w,world,policy);
 if(!e){double after=0;for(unsigned i=0;i<3;i++){particles[i]=w->step.bodies[i].sphere;after+=ps_coulomb_energy(&particles[i]);}
 e=ps_three_state(world,particles,3);for(unsigned i=0;i<3;i++)for(unsigned j=0;j<i;j++)w->step.penetration=fmax(w->step.penetration,.25-fabs(particles[i].x[0]-particles[j].x[0]));double scale=fmax(1,w->step.energy_before+after+w->step.dissipation);
 if(!e&&fabs(after-w->step.energy_before+w->step.dissipation)>1e-10*scale)e="three_energy_residual";
 if(!e){for(unsigned i=0;i<3;i++)w->step.active_constraints+=w->active[i]!=0;*out=w->step;if(trace)*trace=w->trace;}}
 free(w);return e;
}
