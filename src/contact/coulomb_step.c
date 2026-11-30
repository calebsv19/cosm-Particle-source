#include "coulomb.h"
#include "profile.h"
#include "world.h"
#include "physics/rigid3d/rigid_body_3d.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>
double ps_coulomb_energy(const PsParticle *p){double v=0;for(unsigned k=0;k<3;k++)v+=.5*p->mass*p->v[k]*p->v[k]+.2*p->mass*p->radius*p->radius*p->omega[k]*p->omega[k];return v;}
const char *ps_coulomb_flight(PsParticle *p,const double g[3],double dt){
    BallRigidBody3D body;
    if(!ball_rigid_body_init_dynamic_3d(&body,1,ball_collision_shape_3d_sphere(p->radius),ball_collision_vec3(p->x[0],p->x[1],p->x[2]),ball_collision_vec3(p->v[0],p->v[1],p->v[2]),p->mass,ball_rigid_body_material_3d(0,0)))return "coulomb_body";
    body.orientation=(BallCollisionQuat3D){p->orientation[0],p->orientation[1],p->orientation[2],p->orientation[3]};body.angular_velocity_radps=ball_collision_vec3(p->omega[0],p->omega[1],p->omega[2]);
    if(!ball_rigid_body_integrate_orientation_3d(&body,dt))return "coulomb_orientation";
    const double q[]={body.orientation.w,body.orientation.x,body.orientation.y,body.orientation.z};memcpy(p->orientation,q,sizeof(q));ps_gravity_flight(p,g,dt);return NULL;
}
const char *ps_contact_coulomb_step(const PsContactBody *input,unsigned count,const PsWorld *world,const PsRestPolicy *policy,PsRestStep *out,PsCoulombTrace *trace){
    if(!world||!policy||!out||(count&&!input))return "coulomb_argument";
    if(count>PS_REST_BODY_CAP)return "rest_body_capacity";
    if(!isfinite(policy->restitution)||policy->restitution<0||policy->restitution>1||!isfinite(policy->friction)||policy->friction<0||policy->friction>1||policy->sweeps<1||policy->sweeps>64||policy->constraint_capacity>76)return "coulomb_policy";
    unsigned slots=(count?count*(count-1)/2:0)+count*world->plane_count;if(slots>policy->constraint_capacity)return "rest_contact_capacity";
    const char *error=ps_contact_world_valid(world);if(error)return error;
    PsCoulombWork *w=calloc(1,sizeof(*w));if(!w)return "coulomb_allocation";
    w->step.count=count;w->step.constraint_count=slots;
    PsParticle particles[PS_REST_BODY_CAP];
    for(unsigned i=0;i<count;i++){w->step.bodies[i]=input[i];memcpy(w->step.bodies[i].sphere.omega,input[i].omega,sizeof(input[i].omega));memcpy(w->step.bodies[i].sphere.orientation,input[i].orientation,sizeof(input[i].orientation));particles[i]=w->step.bodies[i].sphere;w->step.energy_before+=ps_coulomb_energy(&particles[i]);}
    error=ps_contact_state_valid(world,particles,count);
    if(!error)error=ps_coulomb_events(w,world,policy);
    double after=0;
    if(!error){for(unsigned i=0;i<count;i++){
        PsContactBody *b=&w->step.bodies[i];particles[i]=b->sphere;memcpy(b->omega,b->sphere.omega,sizeof(b->omega));memcpy(b->orientation,b->sphere.orientation,sizeof(b->orientation));after+=ps_coulomb_energy(&b->sphere);
        for(unsigned k=0;k<3;k++)w->step.gravity_position_work+=input[i].sphere.mass*world->gravity[k]*(b->sphere.x[k]-input[i].sphere.x[k]);
        for(unsigned j=0;j<world->plane_count;j++)w->step.penetration=fmax(w->step.penetration,-ps_plane_gap(&world->planes[j],&b->sphere));
        for(unsigned j=0;j<i;j++){double d=0;for(unsigned k=0;k<3;k++){double x=b->sphere.x[k]-particles[j].x[k];d+=x*x;}w->step.penetration=fmax(w->step.penetration,b->sphere.radius+particles[j].radius-sqrt(d));}
    }
    error=ps_contact_state_valid(world,particles,count);
    double scale=fmax(1,w->step.energy_before+after+fabs(w->step.gravity_position_work)+w->step.dissipation);
    if(!error&&(!isfinite(after)||!isfinite(scale)||fabs(after-w->step.energy_before-w->step.gravity_position_work+w->step.dissipation)>1e-8*scale))error="coulomb_energy_residual";
    w->step.gravity_kick_work=w->step.gravity_position_work;
    }
    if(!error){for(unsigned i=0;i<slots;i++)w->step.active_constraints+=w->active[i]!=0;*out=w->step;if(trace)*trace=w->trace;}free(w);return error;
}
