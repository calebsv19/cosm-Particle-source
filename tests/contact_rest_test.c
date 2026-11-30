#include "../src/contact/rest.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned checks;
#define CHECK(x) do{checks++;if(!(x)){fprintf(stderr,"FAIL %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static int near(double a,double b){return isfinite(a)&&isfinite(b)&&fabs(a-b)<=1e-8*fmax(1,fmax(fabs(a),fabs(b)));}
static PsContactBody body(uint64_t id,double x,double y,double z){PsContactBody b={0};b.sphere.id=id;b.sphere.mass=1;b.sphere.radius=.125;b.sphere.x[0]=x;b.sphere.x[1]=y;b.sphere.x[2]=z;b.orientation[0]=1;return b;}
static PsWorld world(int floor){PsWorld w={0};w.enabled=1;for(unsigned k=0;k<3;k++){w.min[k]=-1000;w.max[k]=1000;}if(floor){w.gravity[2]=-9.81;w.plane_count=1;w.planes[0].id=3;w.planes[0].normal[2]=1;}return w;}
static PsRestPolicy policy(void){return (PsRestPolicy){0,.5,64,76};}
static void step(const PsContactBody *b,unsigned n,const PsWorld *w,const PsRestPolicy *p,PsRestStep *out){
    const char *e=ps_contact_constrained_step(b,n,w,p,out);if(e){fprintf(stderr,"unexpected step %s\n",e);exit(1);}checks++;
    CHECK(out->normal_residual<=PS_REST_VELOCITY_TOL&&out->tangent_residual<=PS_REST_VELOCITY_TOL&&out->penetration<=PS_CONTACT_GAP_TOL);
    CHECK(out->dissipation>=0&&isfinite(out->integration_defect));
}
static void refuse(const PsContactBody *b,unsigned n,const PsWorld *w,const PsRestPolicy *p,const char *want){
    PsRestStep out;memset(&out,0xa5,sizeof out);unsigned char saved[sizeof out];memcpy(saved,&out,sizeof out);
    const char *e=ps_contact_constrained_step(b,n,w,p,&out);CHECK(e!=NULL);if(want&&strcmp(e,want)){fprintf(stderr,"wanted %s got %s\n",want,e);exit(1);}CHECK(!memcmp(saved,&out,sizeof out));
}
static void single_support(void){
    PsWorld w=world(1);PsRestPolicy p=policy();PsContactBody b=body(UINT64_MAX,0,0,.125),saved=b;PsRestStep out;
    step(&b,1,&w,&p,&out);CHECK(!memcmp(&b,&saved,sizeof b));CHECK(out.constraint_count==1&&near(out.constraints[0].normal_impulse,.00981));
    CHECK(near(out.bodies[0].sphere.x[2],.125)&&near(out.bodies[0].sphere.v[2],0));
    CHECK(near(out.gravity_kick_work,.5*9.81*9.81e-6)&&near(out.dissipation,out.gravity_kick_work)&&near(out.gravity_position_work,0));
    for(unsigned i=0;i<1000;i++){b=out.bodies[0];step(&b,1,&w,&p,&out);}
    CHECK(fabs(out.bodies[0].sphere.x[2]-.125)<1e-10&&fabs(out.bodies[0].sphere.v[2])<1e-10);
    w=world(0);w.gravity[2]=-9.81;b=body(1,0,0,1);step(&b,1,&w,&p,&out);
    CHECK(near(out.bodies[0].sphere.x[2],1-9.81e-6)&&near(out.bodies[0].sphere.v[2],-.00981));
    CHECK(near(out.integration_defect,-.5*9.81*9.81e-6));
}
static void friction(void){
    PsWorld w=world(1);PsRestPolicy p=policy();PsContactBody b=body(1,0,0,.125);PsRestStep out;
    b.sphere.v[0]=.001;step(&b,1,&w,&p,&out);
    CHECK(near(out.bodies[0].sphere.v[0],.001*5/7)&&near(out.bodies[0].omega[1],.001*5/(7*.125)));
    CHECK(out.constraints[0].slip_after<1e-8);
    /* Cold restart: identical copied governing state yields identical full pose. */
    PsRestStep branch;step(out.bodies,1,&w,&p,&branch);PsRestStep repeat;step(out.bodies,1,&w,&p,&repeat);
    for(unsigned k=0;k<3;k++){CHECK(branch.bodies[0].sphere.x[k]==repeat.bodies[0].sphere.x[k]);CHECK(branch.bodies[0].sphere.v[k]==repeat.bodies[0].sphere.v[k]);CHECK(branch.bodies[0].omega[k]==repeat.bodies[0].omega[k]);}
    for(unsigned k=0;k<4;k++)CHECK(branch.bodies[0].orientation[k]==repeat.bodies[0].orientation[k]);
    PsContactBody copied=branch.bodies[0],other=copied;
    for(unsigned i=0;i<12;i++){step(&copied,1,&w,&p,&branch);copied=branch.bodies[0];}
    for(unsigned i=0;i<12;i++){step(&other,1,&w,&p,&repeat);other=repeat.bodies[0];}
    for(unsigned k=0;k<3;k++){CHECK(copied.sphere.x[k]==other.sphere.x[k]);CHECK(copied.sphere.v[k]==other.sphere.v[k]);CHECK(copied.omega[k]==other.omega[k]);}
    for(unsigned k=0;k<4;k++)CHECK(copied.orientation[k]==other.orientation[k]);
    p.friction=.1;b.sphere.v[0]=1;step(&b,1,&w,&p,&out);
    CHECK(near(out.bodies[0].sphere.v[0],1-.000981)&&near(out.bodies[0].omega[1],20*.000981));
    CHECK(out.constraints[0].slip_after>.9&&near(fabs(out.constraints[0].tangent_impulse[0]),.000981));
    b.sphere.v[0]=3;b.sphere.v[1]=4;step(&b,1,&w,&p,&out);
    CHECK(near(out.bodies[0].sphere.v[0],3-.6*.000981)&&near(out.bodies[0].sphere.v[1],4-.8*.000981));
    CHECK(near(hypot(out.constraints[0].tangent_impulse[0],out.constraints[0].tangent_impulse[1]),.000981));
    b=body(1,0,0,.125);b.omega[1]=1;p.friction=1;step(&b,1,&w,&p,&out);
    CHECK(near(out.bodies[0].sphere.v[0],.00981)&&near(out.bodies[0].omega[1],1-20*.00981));
    /* Incline rolls with 5/7 g_t, rather than freezing the center of mass. */
    w.planes[0].normal[1]=.6;w.planes[0].normal[2]=.8;b=body(1,0,.125*.6,.125*.8);p.friction=.8;
    step(&b,1,&w,&p,&out);
    CHECK(near(out.bodies[0].sphere.v[1],(5./7)*4.7088*.001)&&near(out.bodies[0].sphere.v[2],(5./7)*-3.5316*.001));
    CHECK(out.constraints[0].slip_after<1e-8);
    for(unsigned i=0;i<99;i++){b=out.bodies[0];step(&b,1,&w,&p,&out);}
    CHECK(near(out.bodies[0].sphere.v[1],(5./7)*4.7088*.1)&&near(out.bodies[0].sphere.v[2],(5./7)*-3.5316*.1)&&out.constraints[0].slip_after<1e-8);
    /* Central oblique pair: linear and spin angular momentum share one impulse. */
    w=world(0);p.friction=1;PsContactBody pair[2]={body(UINT64_C(4294967297),0,0,0),body(UINT64_MAX,.25,0,0)};
    pair[0].sphere.v[0]=1;pair[0].sphere.v[1]=1;pair[1].sphere.v[0]=-1;step(pair,2,&w,&p,&out);
    CHECK(near(out.bodies[0].sphere.v[0],0)&&near(out.bodies[1].sphere.v[0],0));
    CHECK(near(out.bodies[0].sphere.v[1],6./7)&&near(out.bodies[1].sphere.v[1],1./7));
    CHECK(near(out.bodies[0].omega[2],-20./7)&&near(out.bodies[1].omega[2],-20./7));
    double angular=0;for(unsigned i=0;i<2;i++){const PsContactBody *q=&out.bodies[i];angular+=q->sphere.mass*(q->sphere.x[0]*q->sphere.v[1]-q->sphere.x[1]*q->sphere.v[0])+.00625*q->omega[2];}
    CHECK(fabs(angular)<1e-9&&near(out.dissipation,15./14));
    b=body(1,0,0,0);b.omega[2]=10;step(&b,1,&w,&p,&out);
    CHECK(near(out.bodies[0].orientation[0],cos(.005))&&near(out.bodies[0].orientation[3],sin(.005))&&near(out.bodies[0].omega[2],10));
}
static void coupled(void){
    PsWorld w=world(1);PsRestPolicy p=policy();p.friction=0;PsRestStep out;
    PsContactBody stack[3]={body(1,0,0,.125),body(2,0,0,.375),body(3,0,0,.625)};
    step(stack,3,&w,&p,&out);CHECK(out.constraint_count==6&&out.active_constraints==3);
    CHECK(near(out.constraints[0].normal_impulse,2*.00981)&&near(out.constraints[2].normal_impulse,.00981)&&near(out.constraints[3].normal_impulse,3*.00981));
    for(unsigned i=0;i<3;i++)CHECK(fabs(out.bodies[i].sphere.v[2])<1e-8);
    PsContactBody reversed[3]={stack[2],stack[0],stack[1]};PsRestStep other;step(reversed,3,&w,&p,&other);
    CHECK(near(other.bodies[1].sphere.v[2],out.bodies[0].sphere.v[2])&&near(other.bodies[0].sphere.v[2],out.bodies[2].sphere.v[2]));
    for(unsigned i=0;i<500;i++){memcpy(stack,out.bodies,sizeof stack);step(stack,3,&w,&p,&out);}
    for(unsigned i=0;i<3;i++)CHECK(fabs(out.bodies[i].sphere.x[2]-(.125+.25*i))<PS_CONTACT_GAP_TOL);
    p.sweeps=1;refuse(stack,3,&w,&p,"rest_convergence");p=policy();
    PsContactBody b=body(1,.125,0,.125);w.gravity[0]=-1;w.plane_count=2;w.planes[1]=w.planes[0];w.planes[1].id=7;w.planes[1].normal[0]=1;w.planes[1].normal[2]=0;
    step(&b,1,&w,&p,&out);CHECK(near(out.bodies[0].sphere.v[0],0)&&near(out.bodies[0].sphere.v[2],0));
    PsWorld permuted_world=w;PsPlane swap=permuted_world.planes[0];permuted_world.planes[0]=permuted_world.planes[1];permuted_world.planes[1]=swap;
    PsRestStep permuted;step(&b,1,&permuted_world,&p,&permuted);CHECK(near(permuted.bodies[0].sphere.v[0],out.bodies[0].sphere.v[0])&&near(permuted.bodies[0].sphere.v[2],out.bodies[0].sphere.v[2]));
    CHECK(permuted.constraints[0].plane_id==out.constraints[0].plane_id);
    /* Positive fixed steps settle a lossy falling sphere without a zero-time loop. */
    w=world(1);w.planes[0].restitution=.5;b=body(1,0,0,.13);b.sphere.v[2]=-.2;
    for(unsigned i=0;i<1000;i++){step(&b,1,&w,&p,&out);b=out.bodies[0];}
    CHECK(fabs(b.sphere.x[2]-.125)<PS_CONTACT_GAP_TOL&&fabs(b.sphere.v[2])<1e-8);
}
static void limits(void){
    PsWorld w=world(0);PsRestPolicy p=policy();PsRestStep out;PsContactBody bodies[8];
    w.plane_count=6;for(unsigned k=0;k<3;k++)for(unsigned side=0;side<2;side++){unsigned q=2*k+side;w.planes[q].id=q+1;w.planes[q].normal[k]=side?-1:1;w.planes[q].offset=side?-2:0;}
    for(unsigned i=0;i<8;i++)bodies[i]=body(UINT64_MAX-i,.5+.5*(i&1),.5+.5*((i>>1)&1),.5+.5*((i>>2)&1));
    step(bodies,8,&w,&p,&out);CHECK(out.constraint_count==76&&out.active_constraints==0);p.constraint_capacity=75;refuse(bodies,8,&w,&p,"rest_contact_capacity");p=policy();
    refuse(bodies,9,&w,&p,"rest_body_capacity");p.sweeps=0;refuse(bodies,1,&w,&p,"rest_policy");p=policy();p.friction=2;refuse(bodies,1,&w,&p,"rest_policy");p=policy();
    bodies[0].orientation[0]=0;refuse(bodies,1,&w,&p,"rest_angular_state");bodies[0].orientation[0]=1;
    bodies[0].omega[0]=NAN;refuse(bodies,1,&w,&p,"rest_angular_state");bodies[0].omega[0]=0;
    w=world(1);bodies[0]=body(1,0,0,.125);bodies[0].sphere.v[2]=-2;w.planes[0].restitution=1;
    refuse(bodies,1,&w,&p,"rest_energy_creation");
    w=world(0);PsContactBody miss[2]={body(1,0,0,0),body(2,.2501,0,0)};miss[0].sphere.v[0]=1;miss[0].sphere.v[1]=1;miss[1].sphere.v[0]=-1;
    refuse(miss,2,&w,&p,"rest_arrival_unresolved");
    bodies[0]=body(1,0,0,0);bodies[0].omega[0]=101;refuse(bodies,1,&w,&p,"rest_angular_state");
    step(NULL,0,&w,&p,&out);CHECK(out.count==0&&out.constraint_count==0);
}
int main(void){single_support();friction();coupled();limits();printf("PASS P4d: %u checks; support/stick/slide/spin/coupling/settling/cold restart/refusal\n",checks);return 0;}
