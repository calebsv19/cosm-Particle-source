/* Exact frozen Ball coupled-point seam; all acceptance gates are consumer owned. */
#include "three.h"
#include "event.h"
#include "physics/rigid3d/rigid_convex_manifold_solver_3d.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
typedef struct {BallRigidBody3D bodies[3];BallRigid3DContactCache cache[2];BallRigid3DConvexPreparedManifold p[2];BallRigid3DConvexPreparedManifold *group[2];} Solve;
const char *ps_three_impulses(PsCoulombWork *w,const PsRestPolicy *policy,const PsCoulombHit *hits,unsigned count){
 if(!count||count>2)return "three_group";
 unsigned sweeps=count==1?1:policy->sweeps-w->step.sweeps;
 if(w->step.sweeps>=policy->sweeps||!sweeps)return "three_sweep_budget";
 Solve *s=calloc(1,sizeof(*s));if(!s)return "three_allocation";const char *error=NULL;double before=0;
 for(unsigned i=0;i<3;i++){
  const PsParticle *p=&w->step.bodies[i].sphere;before+=ps_coulomb_energy(p);
  if(!ball_rigid_body_init_dynamic_3d(&s->bodies[i],(int)i+1,ball_collision_shape_3d_sphere(p->radius),ball_collision_vec3(p->x[0],p->x[1],p->x[2]),ball_collision_vec3(p->v[0],0,0),p->mass,ball_rigid_body_material_3d(0,0))){error="three_body";break;}
  s->bodies[i].orientation=(BallCollisionQuat3D){p->orientation[0],p->orientation[1],p->orientation[2],p->orientation[3]};
 }
 for(unsigned i=0;!error&&i<count;i++){
  unsigned a=hits[i].a,b=hits[i].b;const PsParticle *pa=&w->step.bodies[a].sphere,*pb=&w->step.bodies[b].sphere;double dx=pb->x[0]-pa->x[0],gap=fabs(dx)-pa->radius-pb->radius;
  if(fabs(gap)>PS_CONTACT_GAP_TOL||dx<=0){error="three_arrival_geometry";break;}
  BallCollisionVec3 point=ball_collision_vec3((pa->x[0]+pb->x[0])*.5,pa->x[1],pa->x[2]);
  BallConvexSupportManifold3D m={0};m.point_count=1;m.normal_from_a_to_b=ball_collision_vec3(1,0,0);m.feature_kind=BALL_CONVEX_MANIFOLD_FEATURE_3D_SUPPORT_FALLBACK;m.points[0]=(BallConvexManifoldPoint3D){point,fmax(0,-gap),1};m.points_m[0]=point;
  BallRigid3DConvexManifoldSolverConfig cfg=ball_rigid3d_convex_manifold_solver_default_config();cfg.velocity_iterations=(int)sweeps;cfg.restitution=0;cfg.warm_start_factor=0;cfg.enable_friction=false;cfg.position_correction_fraction=0;cfg.max_position_correction_m=0;cfg.enable_angular_position_correction=false;
  ball_rigid3d_contact_cache_init(&s->cache[i]);s->group[i]=&s->p[i];
  if(!ball_rigid3d_convex_manifold_solver_prepare(&s->bodies[a],&s->bodies[b],&m,&s->cache[i],1,&cfg,s->group[i])||!ball_rigid3d_convex_manifold_solver_apply_warm_start(s->group[i]))error="three_prepare";
 }
 if(!error&&!ball_rigid3d_convex_manifold_solver_solve_coupled_points(s->group,count))error="three_solve";
 for(unsigned i=0;!error&&i<count;i++){
  unsigned a=hits[i].a,b=hits[i].b;double closing=s->bodies[a].velocity_mps.x-s->bodies[b].velocity_mps.x,j=s->p[i].points[0].accumulated_impulse;
  /* Complementarity: a zero reaction may separate; a positive reaction must close at zero. */
  double residual=j>1e-12?fabs(closing):fmax(0,closing);
  if(!isfinite(residual)||!isfinite(j)||j<0||residual>1e-11){error="three_impulse_residual";break;}
  w->step.normal_residual=fmax(w->step.normal_residual,residual);unsigned slot=ps_event_slot(a,b,PS_PLANE_CAP,3,0);w->active[slot]=1;
  PsRestConstraint *c=&w->step.constraints[slot];c->a=w->step.bodies[a].sphere.id;c->b=w->step.bodies[b].sphere.id;c->normal_impulse+=j;c->closing_after=closing;
  BallRigid3DConvexManifoldSolverResult result;if(!ball_rigid3d_convex_manifold_solver_finish(&s->p[i],&result))error="three_finish";
 }
 if(!error){double after=0,dp=0,scale=1;for(unsigned i=0;i<3;i++){
  PsParticle *p=&w->step.bodies[i].sphere;dp+=p->mass*(s->bodies[i].velocity_mps.x-p->v[0]);scale+=fabs(p->mass*p->v[0]);p->v[0]=s->bodies[i].velocity_mps.x;after+=ps_coulomb_energy(p);
 }
 double loss=before-after;if(!isfinite(loss)||loss< -1e-10*fmax(1,before)||fabs(dp)>1e-10*scale)error="three_balance";else {w->step.dissipation+=fmax(0,loss);w->step.sweeps+=sweeps;}}
 free(s);return error;
}
