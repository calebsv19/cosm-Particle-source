/* Endpoint velocity retraction for a smooth constrained integration segment.
 * Opposite virtual rows express bilateral kinematics through the existing Ball
 * projector. They are not physical impulses and never enter the loss ledger.
 * Pose is untouched; the independent physical work/energy gate includes error. */
#include "transition.h"
#include "rest_internal.h"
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
static const char *axis(PsRestWork *s,unsigned a,unsigned b,BallCollisionVec3 point,BallCollisionVec3 n){
 for(unsigned sign=0;sign<2;sign++){
  if(s->result.constraint_count==76)return "transition_retraction_capacity";PsRestWorkConstraint *c=&s->constraints[s->result.constraint_count++];BallConvexSupportManifold3D m={0};m.point_count=1;m.normal_from_a_to_b=scale(n,sign?-1:1);m.feature_kind=BALL_CONVEX_MANIFOLD_FEATURE_3D_SUPPORT_FALLBACK;m.points[0]=(BallConvexManifoldPoint3D){point,0,1};m.points_m[0]=point;
  BallRigid3DConvexManifoldSolverConfig cfg=ball_rigid3d_convex_manifold_solver_default_config();cfg.velocity_iterations=8;cfg.restitution=0;cfg.warm_start_factor=0;cfg.enable_friction=false;cfg.position_correction_fraction=0;cfg.max_position_correction_m=0;cfg.enable_angular_position_correction=false;ball_rigid3d_contact_cache_init(&c->cache);
  if(!ball_rigid3d_convex_manifold_solver_prepare(&s->bodies[a],&s->bodies[b],&m,&c->cache,1,&cfg,&c->prepared)||!ball_rigid3d_convex_manifold_solver_apply_warm_start(&c->prepared))return "transition_retraction_prepare";
 }
 return NULL;
}
static const char *contact(PsRestWork *s,unsigned a,unsigned b,BallCollisionVec3 point,BallCollisionVec3 n,const PsRestConstraint *impulse,double mu){
 unsigned first=s->result.constraint_count;const char *e=axis(s,a,b,point,n);if(e)return e;
 if(norm(vec(impulse->tangent_impulse))<mu*impulse->normal_impulse-1e-12){BallRigid3DConvexPreparedPoint *p=&s->constraints[first].prepared.points[0];BallCollisionVec3 t1=p->tangent_1,t2=p->tangent_2;e=axis(s,a,b,point,t1);if(!e)e=axis(s,a,b,point,t2);}
 return e;
}
const char *ps_transition_retract(PsCoulombWork *w,const PsCoulombWork *before,const PsWorld *world,const PsRestPolicy *policy){
 PsRestWork *s=calloc(1,sizeof(*s));if(!s)return "transition_allocation";PsContactBody input[8];PsWorld zero=*world;memset(zero.gravity,0,sizeof(zero.gravity));unsigned n=w->step.count;
 for(unsigned i=0;i<n;i++){input[i]=w->step.bodies[i];memcpy(input[i].omega,input[i].sphere.omega,sizeof(input[i].omega));memcpy(input[i].orientation,input[i].sphere.orientation,sizeof(input[i].orientation));}
 const char *e=ps_rest_initialize(s,input,n,&zero);double initial=0;for(unsigned i=0;i<n;i++)initial+=ps_coulomb_energy(&input[i].sphere);
 if(!e&&n==2){BallCollisionVec3 delta=sub(vec(input[1].sphere.x),vec(input[0].sphere.x));double length=norm(delta);const PsRestConstraint *c=&w->step.constraints[0];if(length-input[0].sphere.radius-input[1].sphere.radius<=PS_CONTACT_GAP_TOL&&c->normal_impulse>before->step.constraints[0].normal_impulse){BallCollisionVec3 normal=scale(delta,1/length),point=scale(add(add(vec(input[0].sphere.x),scale(normal,input[0].sphere.radius)),sub(vec(input[1].sphere.x),scale(normal,input[1].sphere.radius))),.5);e=contact(s,0,1,point,normal,c,policy->friction);}}
 for(unsigned a=0;!e&&a<n;a++)for(unsigned q=0;!e&&q<world->plane_count;q++){unsigned slot=n*(n-1)/2+a*world->plane_count+q;const PsRestConstraint *c=&w->step.constraints[slot];if(ps_plane_gap(&world->planes[q],&input[a].sphere)>PS_CONTACT_GAP_TOL||c->normal_impulse<=before->step.constraints[slot].normal_impulse)continue;unsigned b=n;while(s->plane_order[b-n]!=q)b++;BallCollisionVec3 normal=scale(vec(world->planes[q].normal),-1);e=contact(s,a,b,add(vec(input[a].sphere.x),scale(normal,input[a].sphere.radius)),normal,c,policy->friction);}
 unsigned count=s->result.constraint_count;if(!e&&count){if(policy->sweeps-w->step.sweeps<8)e="transition_sweep_budget";else{w->step.sweeps+=8;BallRigid3DConvexPreparedManifold *group[76];for(unsigned i=0;i<count;i++)group[i]=&s->constraints[i].prepared;if(!ball_rigid3d_convex_manifold_solver_solve_coupled_points(group,count))e="transition_retraction_solve";
  for(unsigned i=0;!e&&i<count;i++){BallRigid3DConvexPreparedManifold *p=group[i];BallRigid3DConvexPreparedPoint *x=&p->points[0];BallCollisionVec3 u=sub(add(p->body_a->velocity_mps,ball_collision_geometry_vec3_cross(p->body_a->angular_velocity_radps,x->r_a)),add(p->body_b->velocity_mps,ball_collision_geometry_vec3_cross(p->body_b->angular_velocity_radps,x->r_b)));double residual=fabs(dot(u,p->normal_from_a_to_b));w->step.normal_residual=fmax(w->step.normal_residual,residual);w->step.tangent_residual=fmax(w->step.tangent_residual,residual);if(residual>1e-10)e="transition_retraction_residual";BallRigid3DConvexManifoldSolverResult result;if(!e&&!ball_rigid3d_convex_manifold_solver_finish(p,&result))e="transition_retraction_finish";}
 }}
 if(!e){double final=0;for(unsigned i=0;i<n;i++){PsParticle p=input[i].sphere;BallRigidBody3D *b=&s->bodies[i];const double v[]={b->velocity_mps.x,b->velocity_mps.y,b->velocity_mps.z},om[]={b->angular_velocity_radps.x,b->angular_velocity_radps.y,b->angular_velocity_radps.z};memcpy(p.v,v,sizeof(v));memcpy(p.omega,om,sizeof(om));final+=ps_coulomb_energy(&p);w->step.bodies[i].sphere=p;}if(fabs(final-initial)>1e-10*fmax(1,initial+final))e="transition_retraction_energy";}
 free(s);return e;
}
