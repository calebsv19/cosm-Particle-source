/* Implicit midpoint contact integration, not an alternative impulse solver. */
#include "transition.h"
#include "event.h"
#include "physics/collision3d/collision_geometry_3d.h"
#include <math.h>
#include <string.h>
#define V ball_collision_vec3
#define dot ball_collision_geometry_vec3_dot
#define sub ball_collision_geometry_vec3_sub
#define scale ball_collision_geometry_vec3_scale
#define norm ball_collision_geometry_vec3_length
static BallCollisionVec3 vec(const double x[3]){return V(x[0],x[1],x[2]);}
static BallCollisionVec3 slip(const PsParticle *p,const PsPlane *plane){BallCollisionVec3 n=vec(plane->normal),u=ball_collision_geometry_vec3_sub(vec(p->v),ball_collision_geometry_vec3_cross(vec(p->omega),scale(n,p->radius)));return sub(u,scale(n,dot(n,u)));}
static unsigned index_of(const PsCoulombWork *w,uint64_t id){for(unsigned i=0;i<w->step.count;i++)if(w->step.bodies[i].sphere.id==id)return i;return PS_REST_BODY_CAP;}
void ps_transition_record(PsCoulombWork *w,const PsWorld *world,const PsRestStep *d,double factor){
 w->step.normal_residual=fmax(w->step.normal_residual,d->normal_residual);w->step.tangent_residual=fmax(w->step.tangent_residual,d->tangent_residual);
 for(unsigned i=0;i<d->constraint_count;i++){const PsRestConstraint *c=&d->constraints[i];if(c->normal_impulse<=0)continue;unsigned a=index_of(w,c->a),b=index_of(w,c->b),plane=PS_PLANE_CAP;for(unsigned q=0;q<world->plane_count;q++)if(world->planes[q].id==c->plane_id)plane=q;unsigned slot=ps_event_slot(a,b,plane,w->step.count,world->plane_count);w->active[slot]=1;PsRestConstraint *z=&w->step.constraints[slot];z->a=c->a;z->b=c->b;z->plane_id=c->plane_id;z->normal_impulse+=factor*c->normal_impulse;for(unsigned k=0;k<3;k++)z->tangent_impulse[k]+=factor*c->tangent_impulse[k];}
}
const char *ps_transition_segment_raw(PsCoulombWork *w,const PsWorld *world,const PsRestPolicy *policy,double requested,double *accepted,PsParticle *acceleration){
 unsigned n=w->step.count;PsParticle original[8],mid[8],solved[8],next[8];for(unsigned i=0;i<n;i++)original[i]=w->step.bodies[i].sphere;double h=requested;PsRestStep d;const char *error=NULL;
 for(unsigned phase=0;phase<8;phase++){
  for(unsigned i=0;i<n;i++){mid[i]=original[i];for(unsigned k=0;k<3;k++){mid[i].x[k]+=.5*h*original[i].v[k];mid[i].v[k]+=.5*h*world->gravity[k];}}
  int converged=0;
  for(unsigned iteration=0;iteration<6;iteration++){
   error=ps_transition_project(w,world,policy,original,mid,0,h,solved,&d);if(error)return error;double change=0;
   for(unsigned i=0;i<n;i++){next[i]=original[i];for(unsigned k=0;k<3;k++){next[i].v[k]=2*solved[i].v[k]-original[i].v[k];next[i].omega[k]=2*solved[i].omega[k]-original[i].omega[k];next[i].x[k]+=.5*h*(original[i].v[k]+next[i].v[k]);double target=.5*(original[i].x[k]+next[i].x[k]);change=fmax(change,fabs(target-mid[i].x[k]));mid[i].x[k]=target;}}
   if(change<=1e-12){converged=1;break;}
  }
  if(!converged)return "transition_midpoint_unresolved";
  /* A single flat sliding support has a measurable finite slip-to-roll time.
     Split there before accepting a midpoint projection that reverses slip. */
  if(n==1&&world->plane_count==1&&d.constraint_count==1&&policy->friction>0){
   BallCollisionVec3 before=slip(original,&world->planes[0]),after=slip(next,&world->planes[0]);double speed=norm(before);
   if(speed>1e-10&&dot(before,after)< -1e-20){const PsRestConstraint *c=&d.constraints[0];double length=norm(vec(c->tangent_impulse)),limit=policy->friction*c->normal_impulse;double fraction=length<limit*(1-1e-8)?length/(2*limit):dot(before,before)/(dot(before,before)-dot(before,after));if(!isfinite(fraction)||fraction<=0||fraction>=1)return "transition_slip_time";h*=fraction;continue;}
  }
  if(d.dissipation< -1e-10)return "transition_friction_work";
  for(unsigned i=0;i<n;i++){
   PsParticle angular=original[i];memset(angular.v,0,sizeof(angular.v));for(unsigned k=0;k<3;k++)angular.omega[k]=.5*(original[i].omega[k]+next[i].omega[k]);const double zero[]={0,0,0};error=ps_coulomb_flight(&angular,zero,h);if(error)return error;memcpy(next[i].orientation,angular.orientation,sizeof(angular.orientation));
   acceleration[i]=original[i];for(unsigned k=0;k<3;k++)acceleration[i].v[k]=(next[i].v[k]-original[i].v[k])/h;w->step.bodies[i].sphere=next[i];
  }
  ps_transition_record(w,world,&d,2);w->step.dissipation+=fmax(0,d.dissipation);*accepted=h;return NULL;
 }
 return "transition_slip_budget";
}
