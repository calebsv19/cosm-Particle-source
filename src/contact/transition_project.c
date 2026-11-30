/* Domain geometry/candidate adapter only. Ball owns coupled Coulomb projection. */
#include "transition.h"
#include "rest_internal.h"
#include "profile.h"
#include "physics/collision3d/collision_geometry_3d.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#define V ball_collision_vec3
#define add ball_collision_geometry_vec3_add
#define sub ball_collision_geometry_vec3_sub
#define scale ball_collision_geometry_vec3_scale
#define dot ball_collision_geometry_vec3_dot
#define norm ball_collision_geometry_vec3_length
static BallCollisionVec3 vec(const double x[3]){return V(x[0],x[1],x[2]);}
static const char *append(PsRestWork *s,unsigned a,unsigned b,unsigned plane,BallCollisionVec3 n,BallCollisionVec3 point,const PsRestPolicy *p,const PsParticle *original,int impact,const PsWorld *world){
 unsigned slot=s->result.constraint_count++;PsRestWorkConstraint *c=&s->constraints[slot];c->a=a;c->b=b;c->plane=plane;
 BallConvexSupportManifold3D m={0};m.point_count=1;m.normal_from_a_to_b=n;m.feature_kind=BALL_CONVEX_MANIFOLD_FEATURE_3D_SUPPORT_FALLBACK;m.points[0]=(BallConvexManifoldPoint3D){point,0,1};m.points_m[0]=point;
 BallRigid3DConvexManifoldSolverConfig cfg=ball_rigid3d_convex_manifold_solver_default_config();cfg.velocity_iterations=1;cfg.restitution=0;cfg.warm_start_factor=0;cfg.enable_friction=p->friction>0;cfg.friction_coefficient=p->friction;cfg.tangent_speed_epsilon_mps=1e-12;cfg.position_correction_fraction=0;cfg.max_position_correction_m=0;cfg.enable_angular_position_correction=false;
 ball_rigid3d_contact_cache_init(&c->cache);if(!ball_rigid3d_convex_manifold_solver_prepare(&s->bodies[a],&s->bodies[b],&m,&c->cache,1,&cfg,&c->prepared))return "transition_prepare";
 double incoming=dot(sub(vec(original[a].v),plane<PS_PLANE_CAP?V(0,0,0):vec(original[b].v)),n);double e=plane<PS_PLANE_CAP?world->planes[plane].restitution:p->restitution;c->prepared.points[0].target_closing_speed=impact&&incoming>.1?-e*incoming:0;
 if(!ball_rigid3d_convex_manifold_solver_apply_warm_start(&c->prepared))return "transition_warm_start";
 PsRestConstraint *out=&s->result.constraints[slot];out->a=original[a].id;out->b=plane<PS_PLANE_CAP?0:original[b].id;out->plane_id=plane<PS_PLANE_CAP?world->planes[plane].id:0;out->target_closing=c->prepared.points[0].target_closing_speed;return NULL;
}
const char *ps_transition_project(PsCoulombWork *w,const PsWorld *world,const PsRestPolicy *policy,const PsParticle *original,const PsParticle *virtual,int impact,double h,PsParticle *out,PsRestStep *diagnostics){
 unsigned n=w->step.count;PsRestWork *s=calloc(1,sizeof(*s));if(!s)return "transition_allocation";PsContactBody input[8];PsWorld zero=*world;memset(zero.gravity,0,sizeof(zero.gravity));
 for(unsigned i=0;i<n;i++){input[i].sphere=virtual[i];memcpy(input[i].omega,virtual[i].omega,sizeof(input[i].omega));memcpy(input[i].orientation,virtual[i].orientation,sizeof(input[i].orientation));}
 const char *e=ps_rest_initialize(s,input,n,&zero);
 for(unsigned a=0;!e&&a<n;a++)for(unsigned b=a+1;!e&&b<n;b++){
  BallCollisionVec3 d=sub(vec(original[b].x),vec(original[a].x));double length=norm(d),gap=length-original[a].radius-original[b].radius;double closing=dot(sub(vec(original[a].v),vec(original[b].v)),scale(d,1/length));
  if(gap>PS_CONTACT_GAP_TOL||closing< -PS_REST_VELOCITY_TOL||(!impact&&closing>PS_REST_VELOCITY_TOL))continue;
  d=sub(s->bodies[b].position_m,s->bodies[a].position_m);BallCollisionVec3 normal=scale(d,1/norm(d));BallCollisionVec3 point=scale(add(add(s->bodies[a].position_m,scale(normal,original[a].radius)),sub(s->bodies[b].position_m,scale(normal,original[b].radius))),.5);e=append(s,a,b,PS_PLANE_CAP,normal,point,policy,original,impact,world);
 }
 for(unsigned a=0;!e&&a<n;a++)for(unsigned plane=0;!e&&plane<world->plane_count;plane++){
  const PsPlane *p=&world->planes[plane];double closing=-dot(vec(original[a].v),vec(p->normal));if(ps_plane_gap(p,&original[a])>PS_CONTACT_GAP_TOL||closing< -PS_REST_VELOCITY_TOL||(!impact&&closing>PS_REST_VELOCITY_TOL))continue;
  unsigned b=n;while(s->plane_order[b-n]!=plane)b++;BallCollisionVec3 normal=scale(vec(p->normal),-1);e=append(s,a,b,plane,normal,add(s->bodies[a].position_m,scale(normal,original[a].radius)),policy,original,impact,world);
 }
 if(!e&&s->result.constraint_count>2)e="transition_contact_graph_unqualified";
 unsigned used[8]={0},shared=0,count=s->result.constraint_count;for(unsigned i=0;i<count;i++){PsRestWorkConstraint *c=&s->constraints[i];if(used[c->a]++)shared=1;if(c->plane>=PS_PLANE_CAP&&used[c->b]++)shared=1;}
 unsigned cost=count?(shared?(impact?16:12):1):0;
 if(!e&&cost>policy->sweeps-w->step.sweeps)e="transition_sweep_budget";
 if(!e&&count){BallRigid3DConvexPreparedManifold *group[76];for(unsigned i=0;i<count;i++){s->constraints[i].prepared.config.velocity_iterations=(int)cost;group[i]=&s->constraints[i].prepared;}w->step.sweeps+=cost;if(!ball_rigid3d_convex_manifold_solver_solve_coupled_points(group,count))e="transition_solve";if(!e){e=ps_rest_residuals(s);if(e)e=impact?"transition_impact_residual":"transition_support_residual";}
  if(!e)for(unsigned i=0;i<count;i++){BallRigid3DConvexManifoldSolverResult z;if(!ball_rigid3d_convex_manifold_solver_finish(group[i],&z)){e="transition_finish";break;}}
 }
 if(!e){
  for(unsigned i=0;i<n;i++){out[i]=virtual[i];const BallRigidBody3D *b=&s->bodies[i];const double v[]={b->velocity_mps.x,b->velocity_mps.y,b->velocity_mps.z},om[]={b->angular_velocity_radps.x,b->angular_velocity_radps.y,b->angular_velocity_radps.z};memcpy(out[i].v,v,sizeof(v));memcpy(out[i].omega,om,sizeof(om));}
  *diagnostics=s->result;diagnostics->dissipation=0;
  if(!impact)for(unsigned i=0;i<count;i++){const PsRestConstraint *c=&s->result.constraints[i];const BallRigid3DConvexPreparedManifold *p=&s->constraints[i].prepared;const BallRigid3DConvexPreparedPoint *x=&p->points[0];BallCollisionVec3 relative=sub(add(p->body_a->velocity_mps,ball_collision_geometry_vec3_cross(p->body_a->angular_velocity_radps,x->r_a)),add(p->body_b->velocity_mps,ball_collision_geometry_vec3_cross(p->body_b->angular_velocity_radps,x->r_b)));diagnostics->dissipation+=2*dot(vec(c->tangent_impulse),relative);}
 }
 (void)h;free(s);return e;
}
