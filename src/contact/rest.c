#include "rest_internal.h"
#include "world.h"
#include "physics/collision3d/collision_geometry_3d.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
static BallCollisionVec3 vector(const double v[3]){return ball_collision_vec3(v[0],v[1],v[2]);}
static double kinetic(const BallRigidBody3D *b){return .5*b->mass_kg*ball_collision_geometry_vec3_dot(b->velocity_mps,b->velocity_mps)+.5*b->inertia_kg_m2.x*ball_collision_geometry_vec3_dot(b->angular_velocity_radps,b->angular_velocity_radps);}
static int angular_valid(const PsContactBody *p){
    double norm=0;for(unsigned k=0;k<4;k++){if(!isfinite(p->orientation[k]))return 0;norm+=p->orientation[k]*p->orientation[k];}
    for(unsigned k=0;k<3;k++)if(!isfinite(p->omega[k])||fabs(p->omega[k])>100)return 0;
    return isfinite(norm)&&fabs(norm-1)<=1e-10;
}
static const char *initialize(PsRestWork *w,const PsContactBody *input,unsigned count,const PsWorld *world){
    PsParticle particles[PS_REST_BODY_CAP];for(unsigned i=0;i<count;i++){if(!angular_valid(&input[i]))return "rest_angular_state";particles[i]=input[i].sphere;}
    const char *error=ps_contact_pairs_discover(particles,count,0,PS_CONTACT_PAIR_CAP,PS_CONTACT_PAIR_CAP,&w->keys);if(error)return error;
    w->result.count=count;
    for(unsigned slot=0;slot<count;slot++){
        unsigned i=w->keys.slots[slot].source_index;const PsContactBody *p=&input[i];
        if(!ps_particle_inside(world,&p->sphere))return "rest_domain_exit";
        BallRigidBody3D *b=&w->bodies[slot];
        if(!ball_rigid_body_init_dynamic_3d(b,(int)slot+1,ball_collision_shape_3d_sphere(p->sphere.radius),vector(p->sphere.x),vector(p->sphere.v),p->sphere.mass,ball_rigid_body_material_3d(0,0)))return "rest_body";
        b->orientation=(BallCollisionQuat3D){p->orientation[0],p->orientation[1],p->orientation[2],p->orientation[3]};b->angular_velocity_radps=vector(p->omega);
        w->result.energy_before+=kinetic(b);w->result.bodies[i]=*p;
        for(unsigned k=0;k<3;k++)particles[i].v[k]+=world->gravity[k]*PS_REST_DT;
        b->velocity_mps=vector(particles[i].v);
        w->result.gravity_kick_work+=kinetic(b); /* subtract stable initial sum below */
    }
    w->result.gravity_kick_work-=w->result.energy_before;
    for(unsigned i=0;i<world->plane_count;i++){
        unsigned pos=i;while(pos&&world->planes[w->plane_order[pos-1]].id>world->planes[i].id){w->plane_order[pos]=w->plane_order[pos-1];pos--;}w->plane_order[pos]=i;
    }
    for(unsigned q=0;q<world->plane_count;q++){
        const PsPlane *p=&world->planes[w->plane_order[q]];
        if(!ball_rigid_body_init_static_3d(&w->bodies[count+q],(int)(PS_REST_BODY_CAP+q+1),ball_collision_shape_3d_plane(vector(p->normal),p->offset),ball_collision_vec3(0,0,0),ball_collision_quat3d_identity(),ball_rigid_body_material_3d(0,0)))return "rest_plane_body";
    }
    return NULL;
}
const char *ps_rest_initialize(PsRestWork *w,const PsContactBody *input,unsigned count,const PsWorld *world){return initialize(w,input,count,world);}
static const char *finish(PsRestWork *w,const PsContactBody *input,const PsWorld *world){
    double after=0;
    for(unsigned slot=0;slot<w->result.count;slot++){
        unsigned i=w->keys.slots[slot].source_index;BallRigidBody3D *b=&w->bodies[slot];PsContactBody *out=&w->result.bodies[i];
        if(!ball_rigid_body_integrate_orientation_3d(b,PS_REST_DT))return "rest_orientation";
        const double v[]={b->velocity_mps.x,b->velocity_mps.y,b->velocity_mps.z},omega[]={b->angular_velocity_radps.x,b->angular_velocity_radps.y,b->angular_velocity_radps.z};
        for(unsigned k=0;k<3;k++){
            if(!isfinite(v[k])||fabs(v[k])>100||!isfinite(omega[k])||fabs(omega[k])>100)return "rest_state_range";
            out->sphere.v[k]=v[k];out->sphere.x[k]+=v[k]*PS_REST_DT;out->omega[k]=omega[k];
            w->result.gravity_position_work+=out->sphere.mass*world->gravity[k]*(out->sphere.x[k]-input[i].sphere.x[k]);
        }
        out->orientation[0]=b->orientation.w;out->orientation[1]=b->orientation.x;out->orientation[2]=b->orientation.y;out->orientation[3]=b->orientation.z;
        if(!angular_valid(out)||!ps_particle_inside(world,&out->sphere))return "rest_domain_exit";
        after+=kinetic(b);
        for(unsigned q=0;q<world->plane_count;q++){double gap=ps_plane_gap(&world->planes[q],&out->sphere);if(!isfinite(gap))return "rest_geometry";w->result.penetration=fmax(w->result.penetration,-gap);}
    }
    for(unsigned a=0;a<w->result.count;a++)for(unsigned b=a+1;b<w->result.count;b++){
        const PsParticle *pa=&w->result.bodies[a].sphere,*pb=&w->result.bodies[b].sphere;double d=0;for(unsigned k=0;k<3;k++){double r=pa->x[k]-pb->x[k];d+=r*r;}
        w->result.penetration=fmax(w->result.penetration,pa->radius+pb->radius-sqrt(d));
    }
    if(w->result.penetration>PS_CONTACT_GAP_TOL)return "rest_penetration";
    /* A speculative normal bound may brake a geometric near miss. Do not publish
       that as physical contact: an active positive-gap impulse must actually arrive. */
    for(unsigned i=0;i<w->result.constraint_count;i++){
        const PsRestWorkConstraint *c=&w->constraints[i];if(c->gap<=PS_CONTACT_GAP_TOL||c->prepared.points[0].accumulated_impulse<=1e-10)continue;
        const PsParticle *a=&w->result.bodies[w->keys.slots[c->a].source_index].sphere;double gap;
        if(c->plane<PS_PLANE_CAP)gap=ps_plane_gap(&world->planes[c->plane],a);
        else{const PsParticle *b=&w->result.bodies[w->keys.slots[c->b].source_index].sphere;double d=0;for(unsigned k=0;k<3;k++){double x=b->x[k]-a->x[k];d+=x*x;}gap=sqrt(d)-a->radius-b->radius;}
        if(!isfinite(gap)||fabs(gap)>PS_CONTACT_GAP_TOL)return "rest_arrival_unresolved";
    }
    double free_energy=w->result.energy_before+w->result.gravity_kick_work;
    double scale=fmax(1,free_energy+after+w->result.energy_before+fabs(w->result.gravity_position_work));
    if(!isfinite(after)||!isfinite(scale)||after>free_energy+1e-8*scale||after-w->result.energy_before-w->result.gravity_position_work>1e-8*scale)return "rest_energy_creation";
    w->result.dissipation=fmax(0,free_energy-after);
    w->result.integration_defect=w->result.gravity_kick_work-w->result.gravity_position_work;
    return NULL;
}
const char *ps_contact_constrained_step(const PsContactBody *bodies,unsigned count,const PsWorld *world,const PsRestPolicy *policy,PsRestStep *out){
    if(!world||!policy||!out||(count&&!bodies))return "rest_argument";
    if(count>PS_REST_BODY_CAP)return "rest_body_capacity";
    if(!isfinite(policy->restitution)||policy->restitution<0||policy->restitution>1||!isfinite(policy->friction)||policy->friction<0||policy->friction>1||policy->sweeps<1||policy->sweeps>64||policy->constraint_capacity>PS_REST_CONSTRAINT_CAP)return "rest_policy";
    const char *e=ps_contact_world_valid(world);if(e)return e;
    PsRestWork *w=calloc(1,sizeof(*w));if(!w)return "rest_allocation";
    e=initialize(w,bodies,count,world);
    if(!e)e=ps_rest_assemble(w,bodies,world,policy);
    if(!e){
        /* This owner assembles single-point manifolds and commits only after its
           unchanged world residual, geometry and energy gates. */
        BallRigid3DConvexPreparedManifold *group[PS_REST_CONSTRAINT_CAP];
        for(unsigned i=0;i<w->result.constraint_count;i++)group[i]=&w->constraints[i].prepared;
        if(!ball_rigid3d_convex_manifold_solver_solve_coupled_points(group,w->result.constraint_count))e="rest_solve";
        else w->result.sweeps=policy->sweeps;
    }
    if(!e)e=ps_rest_residuals(w);
    if(!e)for(unsigned i=0;i<w->result.constraint_count;i++){
        BallRigid3DConvexManifoldSolverResult result;
        if(!ball_rigid3d_convex_manifold_solver_finish(&w->constraints[i].prepared,&result)){e="rest_finish";break;}
    }
    if(!e)e=finish(w,bodies,world);
    if(!e)memcpy(out,&w->result,sizeof(*out));free(w);return e;
}
