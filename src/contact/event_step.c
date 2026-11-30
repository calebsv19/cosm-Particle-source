/* Arrival-law adapter: exact flight plus existing Ball responses/orientation. */
#include "event.h"
#include "profile.h"
#include "physics/rigid3d/rigid_body_3d.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
const char *ps_contact_event_step(const PsContactBody *input,unsigned count,const PsWorld *world,const PsRestPolicy *policy,PsRestStep *out){
    if(!world||!policy||!out||(count&&!input))return "event_argument";
    if(count>PS_REST_BODY_CAP)return "rest_body_capacity";
    if(!isfinite(policy->restitution)||policy->restitution<0||policy->restitution>1||policy->friction!=0||policy->sweeps<1||policy->sweeps>64||policy->constraint_capacity>PS_REST_CONSTRAINT_CAP)return "event_policy";
    unsigned constraints=(count?count*(count-1)/2:0)+count*world->plane_count;
    if(constraints>policy->constraint_capacity)return "rest_contact_capacity";
    PsParticle bodies[PS_REST_BODY_CAP];for(unsigned i=0;i<count;i++){
        bodies[i]=input[i].sphere;memcpy(bodies[i].omega,input[i].omega,sizeof(bodies[i].omega));memcpy(bodies[i].orientation,input[i].orientation,sizeof(bodies[i].orientation));
    }
    const char *e=ps_contact_state_valid(world,bodies,count);if(e)return e;
    PsContactStep *step=calloc(1,sizeof(*step));if(!step)return "event_allocation";
    PsRestStep result={0};PsEventDiagnostics diag={0};
    PsContactPolicy p={policy->restitution,PS_CONTACT_PAIR_CAP,PS_CONTACT_PAIR_CAP,PS_CONTACT_EVENT_CAP,PS_CONTACT_ROOT_CAP};
    e=ps_contact_advance_event(bodies,count,world,&p,policy->sweeps,step,&diag);
    if(!e){
        result.count=count;result.constraint_count=constraints;result.sweeps=diag.sweeps;result.normal_residual=diag.residual;
        result.dissipation=step->pair_loss+step->plane_loss;
        for(unsigned i=0;i<constraints;i++)result.active_constraints+=diag.active[i];
        for(unsigned i=0;i<count;i++){
            PsContactBody *b=&result.bodies[i];*b=input[i];b->sphere=step->bodies[i];
            BallRigidBody3D rigid;
            if(!ball_rigid_body_init_dynamic_3d(&rigid,(int)i+1,ball_collision_shape_3d_sphere(b->sphere.radius),ball_collision_vec3(b->sphere.x[0],b->sphere.x[1],b->sphere.x[2]),ball_collision_vec3(b->sphere.v[0],b->sphere.v[1],b->sphere.v[2]),b->sphere.mass,ball_rigid_body_material_3d(0,0))){e="event_body";break;}
            rigid.orientation=(BallCollisionQuat3D){input[i].orientation[0],input[i].orientation[1],input[i].orientation[2],input[i].orientation[3]};rigid.angular_velocity_radps=ball_collision_vec3(input[i].omega[0],input[i].omega[1],input[i].omega[2]);
            if(!ball_rigid_body_integrate_orientation_3d(&rigid,PS_REST_DT)){e="rest_orientation";break;}
            const double q[]={rigid.orientation.w,rigid.orientation.x,rigid.orientation.y,rigid.orientation.z};memcpy(b->orientation,q,sizeof(q));memcpy(b->sphere.orientation,q,sizeof(q));
            for(unsigned k=0;k<3;k++){
                result.energy_before+=.5*input[i].sphere.mass*input[i].sphere.v[k]*input[i].sphere.v[k]+.2*input[i].sphere.mass*input[i].sphere.radius*input[i].sphere.radius*input[i].omega[k]*input[i].omega[k];
                result.gravity_position_work+=input[i].sphere.mass*world->gravity[k]*(b->sphere.x[k]-input[i].sphere.x[k]);
            }
            bodies[i]=b->sphere;
        }
        if(!e)e=ps_contact_state_valid(world,bodies,count);
        /* Versioned event law uses continuous gravity work in both work fields;
           zero integration defect, impact losses only. Legacy v6 is unchanged. */
        result.gravity_kick_work=result.gravity_position_work;
        for(unsigned i=0;i<count;i++){
            for(unsigned q=0;q<world->plane_count;q++)result.penetration=fmax(result.penetration,-ps_plane_gap(&world->planes[q],&bodies[i]));
            for(unsigned j=0;j<i;j++){double d=0;for(unsigned k=0;k<3;k++){double x=bodies[i].x[k]-bodies[j].x[k];d+=x*x;}result.penetration=fmax(result.penetration,bodies[i].radius+bodies[j].radius-sqrt(d));}
        }
        if(!e)*out=result;
    }
    free(step);return e;
}
