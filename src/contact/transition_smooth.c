/* Smooth constrained midpoint integration with endpoint velocity retraction.
 * Ball owns both the physical reactions and the separate virtual kinematics. */
#include "transition.h"
#include <math.h>
#include <stdlib.h>
const char *ps_transition_segment(PsCoulombWork *w,const PsWorld *world,const PsRestPolicy *policy,double requested,double *accepted,PsParticle *acceleration){
 int curved=0;
 if(w->step.count==2){const PsParticle *a=&w->step.bodies[0].sphere,*b=&w->step.bodies[1].sphere;double rr=0,rv=0,vv=0;for(unsigned k=0;k<3;k++){double r=b->x[k]-a->x[k],v=b->v[k]-a->v[k];rr+=r*r;rv+=r*v;vv+=v*v;}curved=fabs(sqrt(rr)-a->radius-b->radius)<=PS_CONTACT_GAP_TOL&&fabs(rv/sqrt(rr))<=PS_REST_VELOCITY_TOL&&vv>1e-16;}
 if(!curved)return ps_transition_segment_raw(w,world,policy,requested,accepted,acceleration);
 PsCoulombWork *trial=malloc(sizeof(*trial));if(!trial)return "transition_allocation";*trial=*w;double h=requested;const char *e=ps_transition_segment_raw(trial,world,policy,requested,&h,acceleration);
 if(!e)e=ps_transition_retract(trial,w,world,policy);
 if(!e){for(unsigned i=0;i<w->step.count;i++)for(unsigned k=0;k<3;k++)acceleration[i].v[k]=(trial->step.bodies[i].sphere.v[k]-w->step.bodies[i].sphere.v[k])/h;*w=*trial;*accepted=h;}
 free(trial);return e;
}
