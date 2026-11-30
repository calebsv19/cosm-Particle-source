/* Guarded one-projection Ball seam for disjoint central sphere contact events. */
#include "coulomb.h"
#include "event.h"
#include "physics/rigid3d/rigid_convex_manifold_solver_3d.h"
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
typedef struct {BallRigidBody3D bodies[8],fixed[8];BallRigid3DContactCache cache[8];BallRigid3DConvexPreparedManifold prepared[8];BallRigid3DConvexPreparedManifold *group[8];} Impulses;
static BallCollisionVec3 vec(const double a[3]){return V(a[0],a[1],a[2]);}
static BallCollisionVec3 relative(const BallRigid3DConvexPreparedManifold *p){const BallRigid3DConvexPreparedPoint *x=&p->points[0];return sub(add(p->body_a->velocity_mps,ball_collision_geometry_vec3_cross(p->body_a->angular_velocity_radps,x->r_a)),add(p->body_b->velocity_mps,ball_collision_geometry_vec3_cross(p->body_b->angular_velocity_radps,x->r_b)));}
static double tangent_residual(const BallRigid3DConvexPreparedManifold *p){
    const BallRigid3DConvexPreparedPoint *x=&p->points[0];if(p->config.friction_coefficient==0)return 0;
    BallCollisionVec3 u=relative(p);double a=dot(u,x->tangent_1),b=dot(u,x->tangent_2),det=x->tangent_k11*x->tangent_k22-x->tangent_k12*x->tangent_k12;
    if(!(det>0))return INFINITY;
    BallCollisionVec3 correction=add(scale(x->tangent_1,(x->tangent_k22*a-x->tangent_k12*b)/det),scale(x->tangent_2,(-x->tangent_k12*a+x->tangent_k11*b)/det));
    BallCollisionVec3 next=add(x->accumulated_tangent_impulse,correction);double limit=p->config.friction_coefficient*x->accumulated_impulse,length=norm(next);if(length>limit)next=scale(next,limit/length);
    return norm(sub(next,x->accumulated_tangent_impulse))*(fmax(x->tangent_k11,x->tangent_k22)+fabs(x->tangent_k12));
}
const char *ps_coulomb_impulses(PsCoulombWork *w,const PsWorld *world,const PsRestPolicy *policy,const PsCoulombHit *hits,unsigned count){
    if(!count||count>8)return "coulomb_group";
    if(w->step.sweeps==policy->sweeps)return "coulomb_sweep_budget";
    Impulses *work=calloc(1,sizeof(*work));if(!work)return "coulomb_allocation";
    const char *error=NULL;double before=0;
    for(unsigned i=0;i<w->step.count;i++){
        const PsParticle *p=&w->step.bodies[i].sphere;before+=ps_coulomb_energy(p);BallRigidBody3D *b=&work->bodies[i];
        if(!ball_rigid_body_init_dynamic_3d(b,(int)i+1,ball_collision_shape_3d_sphere(p->radius),vec(p->x),vec(p->v),p->mass,ball_rigid_body_material_3d(0,0))){error="coulomb_body";break;}
        b->orientation=(BallCollisionQuat3D){p->orientation[0],p->orientation[1],p->orientation[2],p->orientation[3]};b->angular_velocity_radps=vec(p->omega);
    }
    for(unsigned i=0;!error&&i<count;i++){
        const PsCoulombHit *h=&hits[i];PsParticle *a=&w->step.bodies[h->a].sphere;BallCollisionVec3 n,point;double gap,restitution=policy->restitution;BallRigidBody3D *b;
        if(h->plane<world->plane_count){
            const PsPlane *plane=&world->planes[h->plane];n=scale(vec(plane->normal),-1);point=add(vec(a->x),scale(n,a->radius));gap=ps_plane_gap(plane,a);restitution=plane->restitution;b=&work->fixed[i];
            if(!ball_rigid_body_init_static_3d(b,9+(int)i,ball_collision_shape_3d_sphere(a->radius),point,(BallCollisionQuat3D){1,0,0,0},ball_rigid_body_material_3d(0,0))){error="coulomb_body";break;}
        }else{
            PsParticle *other=&w->step.bodies[h->b].sphere;BallCollisionVec3 delta=sub(vec(other->x),vec(a->x));double length=norm(delta);if(!(length>0)){error="coulomb_geometry";break;}n=scale(delta,1/length);gap=length-a->radius-other->radius;
            point=scale(add(add(vec(a->x),scale(n,a->radius)),sub(vec(other->x),scale(n,other->radius))),.5);b=&work->bodies[h->b];
        }
        if(!isfinite(gap)||fabs(gap)>PS_CONTACT_GAP_TOL){error="coulomb_arrival_geometry";break;}
        BallConvexSupportManifold3D m={0};m.point_count=1;m.normal_from_a_to_b=n;m.feature_kind=BALL_CONVEX_MANIFOLD_FEATURE_3D_SUPPORT_FALLBACK;m.points[0]=(BallConvexManifoldPoint3D){point,fmax(0,-gap),1};m.points_m[0]=point;
        BallRigid3DConvexManifoldSolverConfig cfg=ball_rigid3d_convex_manifold_solver_default_config();cfg.velocity_iterations=1;cfg.restitution=restitution;cfg.restitution_velocity_threshold_mps=.1;cfg.warm_start_factor=0;cfg.enable_friction=policy->friction>0;cfg.friction_coefficient=policy->friction;cfg.tangent_speed_epsilon_mps=PS_CONTACT_SPEED_TOL;cfg.position_correction_fraction=0;cfg.max_position_correction_m=0;cfg.enable_angular_position_correction=false;
        ball_rigid3d_contact_cache_init(&work->cache[i]);work->group[i]=&work->prepared[i];
        if(!ball_rigid3d_convex_manifold_solver_prepare(&work->bodies[h->a],b,&m,&work->cache[i],1,&cfg,work->group[i])||!ball_rigid3d_convex_manifold_solver_apply_warm_start(work->group[i]))error="coulomb_prepare";
    }
    if(!error&&!ball_rigid3d_convex_manifold_solver_solve_coupled_points(work->group,count))error="coulomb_solve";
    for(unsigned i=0;!error&&i<count;i++){
        const PsCoulombHit *h=&hits[i];BallRigid3DConvexPreparedManifold *p=work->group[i];BallRigid3DConvexPreparedPoint *x=&p->points[0];double closing=dot(relative(p),p->normal_from_a_to_b),nr=fabs(closing-x->target_closing_speed),tr=tangent_residual(p),limit=policy->friction*x->accumulated_impulse;
        if(!isfinite(nr)||!isfinite(tr)||nr>PS_REST_VELOCITY_TOL||tr>PS_REST_VELOCITY_TOL||!isfinite(x->accumulated_impulse)||x->accumulated_impulse<0||norm(x->accumulated_tangent_impulse)>limit+1e-10){error="coulomb_impulse_residual";break;}
        w->step.normal_residual=fmax(w->step.normal_residual,nr);w->step.tangent_residual=fmax(w->step.tangent_residual,tr);
        unsigned slot=ps_event_slot(h->a,h->b,h->plane,w->step.count,world->plane_count);w->active[slot]=1;PsRestConstraint *c=&w->step.constraints[slot];c->a=w->step.bodies[h->a].sphere.id;c->b=h->plane<world->plane_count?0:w->step.bodies[h->b].sphere.id;c->plane_id=h->plane<world->plane_count?world->planes[h->plane].id:0;c->normal_impulse+=x->accumulated_impulse;c->target_closing=x->target_closing_speed;c->closing_after=closing;c->slip_after=norm(sub(relative(p),scale(p->normal_from_a_to_b,closing)));
        c->tangent_impulse[0]+=x->accumulated_tangent_impulse.x;c->tangent_impulse[1]+=x->accumulated_tangent_impulse.y;c->tangent_impulse[2]+=x->accumulated_tangent_impulse.z;
        BallRigid3DConvexManifoldSolverResult result;if(!ball_rigid3d_convex_manifold_solver_finish(p,&result))error="coulomb_finish";
    }
    if(!error){double after=0;for(unsigned i=0;i<w->step.count;i++){
        PsParticle *p=&w->step.bodies[i].sphere;BallRigidBody3D *b=&work->bodies[i];const double v[]={b->velocity_mps.x,b->velocity_mps.y,b->velocity_mps.z},om[]={b->angular_velocity_radps.x,b->angular_velocity_radps.y,b->angular_velocity_radps.z};memcpy(p->v,v,sizeof(v));memcpy(p->omega,om,sizeof(om));after+=ps_coulomb_energy(p);
        }
        double loss=before-after;if(!isfinite(loss)||loss< -1e-8*fmax(1,before+after))error="coulomb_energy_creation";else{w->step.dissipation+=fmax(0,loss);w->step.sweeps++;}
    }
    free(work);return error;
}
