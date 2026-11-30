#include "step.h"
#include "physics/collision3d/collision_contacts_3d.h"
#include "physics/rigid3d/rigid_contact_point_solver_3d.h"
#include <math.h>
static BallCollisionVec3 vec(const double a[3]){return ball_collision_vec3(a[0],a[1],a[2]);}
static double energy(const PsParticle *p){double s=0;for(unsigned k=0;k<3;k++)s+=p->v[k]*p->v[k];return .5*p->mass*s;}
static int close(double a,double b){return isfinite(a)&&isfinite(b)&&fabs(a-b)<=1e-9*fmax(1,fmax(fabs(a),fabs(b)));}
const char *ps_contact_pair_response(PsParticle *a,PsParticle *b,double e,double *loss){
    if(!a||!b||!loss||a==b||a->id>=b->id||!isfinite(e)||e<0||e>1)return "contact_response_argument";
    PsParticle inputs[2]={*a,*b};PsContactPairs keys;
    const char *error=ps_contact_pairs_discover(inputs,2,0,1,1,&keys);if(error)return error;
    double r2=0;for(unsigned k=0;k<3;k++){double r=b->x[k]-a->x[k];r2+=r*r;}
    double distance=sqrt(r2),gap=distance-a->radius-b->radius;
    if(!(distance>0)||!isfinite(gap)||gap< -PS_CONTACT_GAP_TOL||gap>PS_CONTACT_GAP_TOL)return "contact_response_geometry";
    BallCollisionShape3D sa=ball_collision_shape_3d_sphere(a->radius),sb=ball_collision_shape_3d_sphere(b->radius);
    BallContactManifold3D manifold;
    if(!ball_contact_sphere_sphere_3d(1,&sa,vec(a->x),2,&sb,vec(b->x),&manifold))return "contact_response_geometry";
    BallRigidBody3D da,db;BallRigidBodyMaterial3D material=ball_rigid_body_material_3d(e,0);
    if(!ball_rigid_body_init_dynamic_3d(&da,1,sa,vec(a->x),vec(a->v),a->mass,material)||
       !ball_rigid_body_init_dynamic_3d(&db,2,sb,vec(b->x),vec(b->v),b->mass,material))return "contact_response_body";
    /* P4a measured: generated normal is B->A despite the field name. */
    BallRigid3DDynamicPairContact contact={.point_m=manifold.contact_points_m[0],
        .normal_from_a_to_b={-manifold.normal_from_a_to_b.x,-manifold.normal_from_a_to_b.y,-manifold.normal_from_a_to_b.z},
        .restitution=e,.position_correction_fraction=0};
    BallRigid3DDynamicPairContactResult result;
    if(!ball_rigid3d_solve_dynamic_pair_contact_point(&da,&db,&contact,&result)||!result.response_applied||
       !isfinite(result.normal_impulse_kg_mps)||result.normal_impulse_kg_mps<0||
       !close(result.normal_speed_after_mps,-e*result.normal_speed_before_mps))return "contact_response_unresolved";
    const double va[]={da.velocity_mps.x,da.velocity_mps.y,da.velocity_mps.z},vb[]={db.velocity_mps.x,db.velocity_mps.y,db.velocity_mps.z};
    const double wa[]={da.angular_velocity_radps.x,da.angular_velocity_radps.y,da.angular_velocity_radps.z},wb[]={db.angular_velocity_radps.x,db.angular_velocity_radps.y,db.angular_velocity_radps.z};
    PsParticle na=*a,nb=*b;
    for(unsigned k=0;k<3;k++){
        if(!isfinite(va[k])||!isfinite(vb[k])||fabs(va[k])>100||fabs(vb[k])>100||
           !isfinite(wa[k])||!isfinite(wb[k])||fabs(wa[k])>1e-10||fabs(wb[k])>1e-10||
           !close(a->mass*a->v[k]+b->mass*b->v[k],a->mass*va[k]+b->mass*vb[k]))return "contact_response_residual";
        na.v[k]=va[k];nb.v[k]=vb[k];
    }
    double dissipated=energy(a)+energy(b)-energy(&na)-energy(&nb);
    double mu=a->mass*b->mass/(a->mass+b->mass),u=result.normal_speed_before_mps;
    double expected=.5*mu*(1-e*e)*u*u;
    if(!close(dissipated,expected)||dissipated< -1e-9*fmax(1,energy(a)+energy(b)))return "contact_response_energy";
    *a=na;*b=nb;*loss=fmax(0,dissipated);return NULL;
}
