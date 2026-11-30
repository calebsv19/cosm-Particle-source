#include "rest_internal.h"
#include "physics/collision3d/collision_geometry_3d.h"
#include <math.h>
#define V ball_collision_vec3
static BallCollisionVec3 point_velocity(const BallRigidBody3D *b,BallCollisionVec3 r){return ball_collision_geometry_vec3_add(b->velocity_mps,ball_collision_geometry_vec3_cross(b->angular_velocity_radps,r));}
static const char *constraint(PsRestWork *w,unsigned a,unsigned b,unsigned plane,BallCollisionVec3 n,BallCollisionVec3 point,double gap,const PsRestPolicy *policy,const PsContactBody *input,const PsWorld *world,int support){
    if(!isfinite(gap)||gap< -PS_CONTACT_GAP_TOL)return "rest_initial_overlap";
    if(support){
        if(gap>PS_CONTACT_GAP_TOL)return NULL;
        unsigned ai=w->keys.slots[a].source_index;double closing=0;const double normal[]={n.x,n.y,n.z};
        for(unsigned k=0;k<3;k++)closing+=(input[ai].sphere.v[k]-(plane<PS_PLANE_CAP?0:input[w->keys.slots[b].source_index].sphere.v[k]))*normal[k];
        if(fabs(closing)>PS_CONTACT_SPEED_TOL)return NULL;
    }
    if(w->result.constraint_count==policy->constraint_capacity)return "rest_contact_capacity";
    unsigned slot=w->result.constraint_count++;PsRestWorkConstraint *c=&w->constraints[slot];c->a=a;c->b=b;c->plane=plane;c->gap=gap;
    BallConvexSupportManifold3D m={0};m.point_count=1;m.normal_from_a_to_b=n;m.feature_kind=BALL_CONVEX_MANIFOLD_FEATURE_3D_SUPPORT_FALLBACK;
    m.points[0]=(BallConvexManifoldPoint3D){point,fmax(0,-gap),1};m.points_m[0]=point;
    BallRigid3DConvexManifoldSolverConfig cfg=ball_rigid3d_convex_manifold_solver_default_config();
    cfg.velocity_iterations=(int)policy->sweeps;cfg.restitution=0;cfg.warm_start_factor=0;
    cfg.enable_friction=gap<=PS_CONTACT_GAP_TOL&&policy->friction>0;cfg.friction_coefficient=policy->friction;
    cfg.tangent_speed_epsilon_mps=PS_REST_VELOCITY_TOL;cfg.position_slop_m=PS_CONTACT_GAP_TOL;
    cfg.position_correction_fraction=0;cfg.max_position_correction_m=0;cfg.enable_angular_position_correction=false;
    ball_rigid3d_contact_cache_init(&c->cache);
    if(!ball_rigid3d_convex_manifold_solver_prepare(&w->bodies[a],&w->bodies[b],&m,&c->cache,1,&cfg,&c->prepared))return "rest_prepare";
    /* Time-discrete owner supplies the gap velocity bound. Actual contact uses a
       Newton target only for a pre-kick impact >0.1m/s; gravity cannot bounce rest. */
    double incoming=0;unsigned source=w->keys.slots[a].source_index;
    for(unsigned k=0;k<3;k++){
        double vb=plane<PS_PLANE_CAP?0:input[w->keys.slots[b].source_index].sphere.v[k];
        const double normal[]={n.x,n.y,n.z};incoming+=(input[source].sphere.v[k]-vb)*normal[k];
    }
    double e=plane<PS_PLANE_CAP?world->planes[plane].restitution:policy->restitution;
    double closing=c->prepared.result.max_closing_speed_before_mps;
    c->prepared.points[0].target_closing_speed=gap>PS_CONTACT_GAP_TOL?gap/PS_REST_DT:incoming>.1?-e*fmax(0,closing):0;
    if(!ball_rigid3d_convex_manifold_solver_apply_warm_start(&c->prepared))return "rest_warm_start";
    PsRestConstraint *out=&w->result.constraints[slot];out->a=input[source].sphere.id;
    out->b=plane<PS_PLANE_CAP?0:input[w->keys.slots[b].source_index].sphere.id;
    out->plane_id=plane<PS_PLANE_CAP?world->planes[plane].id:0;out->gap=gap;out->target_closing=c->prepared.points[0].target_closing_speed;
    return NULL;
}
static const char *assemble(PsRestWork *w,const PsContactBody *input,const PsWorld *world,const PsRestPolicy *policy,int support){
    unsigned count=w->result.count;
    for(unsigned a=0;a<count;a++)for(unsigned b=a+1;b<count;b++){
        BallRigidBody3D *aa=&w->bodies[a],*bb=&w->bodies[b];
        BallCollisionVec3 d=ball_collision_geometry_vec3_sub(bb->position_m,aa->position_m);double dist=ball_collision_geometry_vec3_length(d);
        if(!(dist>0)||!isfinite(dist))return "rest_initial_overlap";
        BallCollisionVec3 n=ball_collision_geometry_vec3_scale(d,1/dist);
        double ra=aa->shape.data.sphere.radius_m,rb=bb->shape.data.sphere.radius_m;
        BallCollisionVec3 pa=ball_collision_geometry_vec3_add(aa->position_m,ball_collision_geometry_vec3_scale(n,ra));
        BallCollisionVec3 pb=ball_collision_geometry_vec3_sub(bb->position_m,ball_collision_geometry_vec3_scale(n,rb));
        BallCollisionVec3 point=ball_collision_geometry_vec3_scale(ball_collision_geometry_vec3_add(pa,pb),.5);
        const char *e=constraint(w,a,b,PS_PLANE_CAP,n,point,dist-ra-rb,policy,input,world,support);if(e)return e;
    }
    for(unsigned a=0;a<count;a++)for(unsigned q=0;q<world->plane_count;q++){
        unsigned original=w->plane_order[q],source=w->keys.slots[a].source_index;const PsPlane *plane=&world->planes[original];
        BallCollisionVec3 n=V(-plane->normal[0],-plane->normal[1],-plane->normal[2]);
        BallCollisionVec3 point=ball_collision_geometry_vec3_add(w->bodies[a].position_m,ball_collision_geometry_vec3_scale(n,input[source].sphere.radius));
        const char *e=constraint(w,a,count+q,original,n,point,ps_plane_gap(plane,&input[source].sphere),policy,input,world,support);if(e)return e;
    }
    return NULL;
}
const char *ps_rest_assemble(PsRestWork *w,const PsContactBody *input,const PsWorld *world,const PsRestPolicy *policy){return assemble(w,input,world,policy,0);}
const char *ps_rest_assemble_support(PsRestWork *w,const PsContactBody *input,const PsWorld *world,const PsRestPolicy *policy){return assemble(w,input,world,policy,1);}
const char *ps_rest_residuals(PsRestWork *w){
    for(unsigned i=0;i<w->result.constraint_count;i++){
        PsRestWorkConstraint *c=&w->constraints[i];BallRigid3DConvexPreparedManifold *p=&c->prepared;BallRigid3DConvexPreparedPoint *x=&p->points[0];
        BallCollisionVec3 relative=ball_collision_geometry_vec3_sub(point_velocity(p->body_a,x->r_a),point_velocity(p->body_b,x->r_b));
        double closing=ball_collision_geometry_vec3_dot(relative,p->normal_from_a_to_b),lambda=x->accumulated_impulse;
        double nr=fabs(fmax(0,lambda+(closing-x->target_closing_speed)*x->effective_mass)-lambda)/x->effective_mass;
        w->result.normal_residual=fmax(w->result.normal_residual,nr);
        BallCollisionVec3 tangent=ball_collision_geometry_vec3_sub(relative,ball_collision_geometry_vec3_scale(p->normal_from_a_to_b,closing));
        double slip=ball_collision_geometry_vec3_length(tangent),tr=0;
        if(p->config.enable_friction){
            double u=ball_collision_geometry_vec3_dot(relative,x->tangent_1),v=ball_collision_geometry_vec3_dot(relative,x->tangent_2);
            double det=x->tangent_k11*x->tangent_k22-x->tangent_k12*x->tangent_k12;
            BallCollisionVec3 delta=ball_collision_geometry_vec3_add(ball_collision_geometry_vec3_scale(x->tangent_1,(x->tangent_k22*u-x->tangent_k12*v)/det),ball_collision_geometry_vec3_scale(x->tangent_2,(-x->tangent_k12*u+x->tangent_k11*v)/det));
            BallCollisionVec3 proposed=ball_collision_geometry_vec3_add(x->accumulated_tangent_impulse,delta);double len=ball_collision_geometry_vec3_length(proposed),limit=p->config.friction_coefficient*lambda;
            if(len>limit&&len>0)proposed=ball_collision_geometry_vec3_scale(proposed,limit/len);
            tr=ball_collision_geometry_vec3_length(ball_collision_geometry_vec3_sub(proposed,x->accumulated_tangent_impulse))*(fmax(x->tangent_k11,x->tangent_k22)+fabs(x->tangent_k12));
            if(ball_collision_geometry_vec3_length(x->accumulated_tangent_impulse)>limit+1e-10)return "rest_friction_cone";
        }
        w->result.tangent_residual=fmax(w->result.tangent_residual,tr);
        if(!isfinite(nr)||!isfinite(tr)||lambda<0||nr>PS_REST_VELOCITY_TOL||tr>PS_REST_VELOCITY_TOL)return "rest_convergence";
        if(lambda>1e-10)w->result.active_constraints++;
        PsRestConstraint *out=&w->result.constraints[i];out->normal_impulse=lambda;out->closing_after=closing;out->slip_after=slip;
        out->tangent_impulse[0]=x->accumulated_tangent_impulse.x;out->tangent_impulse[1]=x->accumulated_tangent_impulse.y;out->tangent_impulse[2]=x->accumulated_tangent_impulse.z;
    }
    return NULL;
}
