#include "../src/contact/rest_internal.h"
#include "../src/runtime/command.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned checks;
static void near(double a,double b){assert(isfinite(a)&&isfinite(b)&&fabs(a-b)<=1e-8*fmax(1,fmax(fabs(a),fabs(b))));checks++;}
static PsContactBody body(uint64_t id,double z){PsContactBody b={0};b.sphere=(PsParticle){.id=id,.material=1,.mass=1,.radius=.125,.x={0,0,z}};b.orientation[0]=1;return b;}
static PsWorld world(void){PsWorld w={0};w.enabled=1;w.gravity[2]=-9.81;for(unsigned k=0;k<3;k++){w.min[k]=-2;w.max[k]=2;}w.plane_count=1;w.planes[0]=(PsPlane){.id=1,.normal={0,0,1}};return w;}
static void step(PsContactBody *b,unsigned n,PsWorld *w,PsRestPolicy *p,PsRestStep *out){const char *e=ps_contact_constrained_step(b,n,w,p,out);if(e)fprintf(stderr,"step: %s\n",e);assert(!e);checks++;}
int main(void){
    PsRestPolicy p={0,0,64,76};PsWorld w=world();PsContactBody b[3]={body(1,.125),body(2,.375),body(UINT64_MAX,.625)},permuted[3]={b[2],b[0],b[1]};PsRestStep a,z;
    step(b,3,&w,&p,&a);double reaction=0;
    for(unsigned i=0;i<a.constraint_count;i++)if(a.constraints[i].plane_id==1)reaction+=a.constraints[i].normal_impulse;near(reaction,3*.00981);
    step(permuted,3,&w,&p,&z);
    for(unsigned i=0;i<3;i++)for(unsigned j=0;j<3;j++)if(a.bodies[i].sphere.id==z.bodies[j].sphere.id)for(unsigned k=0;k<3;k++){near(a.bodies[i].sphere.x[k],z.bodies[j].sphere.x[k]);near(a.bodies[i].sphere.v[k],z.bodies[j].sphere.v[k]);}
    assert(a.constraint_count==z.constraint_count);for(unsigned i=0;i<a.constraint_count;i++){assert(a.constraints[i].a==z.constraints[i].a&&a.constraints[i].b==z.constraints[i].b);near(a.constraints[i].normal_impulse,z.constraints[i].normal_impulse);}
    p.sweeps=1;memset(&z,0xa5,sizeof(z));unsigned char saved[sizeof(z)];memcpy(saved,&z,sizeof(z));const char *e=ps_contact_constrained_step(b,3,&w,&p,&z);assert(e&&!strcmp(e,"rest_convergence")&&!memcmp(saved,&z,sizeof(z)));checks++;
    p.sweeps=64;w.gravity[0]=-1;w.plane_count=2;w.planes[1]=(PsPlane){.id=2,.normal={1,0,0}};b[0]=body(1,.125);b[0].sphere.x[0]=.125;step(b,1,&w,&p,&a);
    for(unsigned i=0;i<a.constraint_count;i++)near(a.constraints[i].normal_impulse,a.constraints[i].plane_id==1?.00981:.001);
    PsPlane swap=w.planes[0];w.planes[0]=w.planes[1];w.planes[1]=swap;step(b,1,&w,&p,&z);for(unsigned i=0;i<a.constraint_count;i++){assert(a.constraints[i].plane_id==z.constraints[i].plane_id);near(a.constraints[i].normal_impulse,z.constraints[i].normal_impulse);}
    w=world();p.friction=.7;b[0]=body(1,.125);b[0].sphere.v[0]=.001;unsigned sweeps[]={1,8,64};
    for(unsigned i=0;i<3;i++){p.sweeps=sweeps[i];step(b,1,&w,&p,&z);near(z.bodies[0].sphere.v[0],.001*5/7);near(z.bodies[0].omega[1],.001*5/(7*.125));}
    /* Symmetry-equivalent relabelled simultaneous impact; no arbitrary relabel invariance claim. */
    w=world();w.gravity[2]=0;w.plane_count=0;p=(PsRestPolicy){0,0,64,76};
    for(unsigned i=0;i<3;i++){b[i]=body(i+1,0);b[i].sphere.x[0]=.25*((int)i-1);b[i].sphere.v[0]=1-(int)i;}
    step(b,3,&w,&p,&a);b[0].sphere.id=UINT64_MAX;b[1].sphere.id=19;b[2].sphere.id=7;step(b,3,&w,&p,&z);for(unsigned i=0;i<3;i++){near(a.bodies[i].sphere.v[0],0);near(z.bodies[i].sphere.v[0],0);}
    size_t bound=3*sizeof(PsSession)+5*sizeof(PsClock)+2*sizeof(PsSnapshot)+PS_REQUEST_BYTES+2*PS_DESCRIPTOR_BYTES+8u*1024u*1024u+sizeof(PsRestWork);
    assert(bound<64u*1024u*1024u);checks++;
    printf("PASS P4f seam: %u checks; support reaction, stable-ID/body/plane permutation, symmetry, 1/8/64-sweep references, convergence rollback; conservative_owned_bytes=%zu rest_work_bytes=%zu\n",checks,bound,sizeof(PsRestWork));return 0;
}
