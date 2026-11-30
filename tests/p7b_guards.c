/* Explicit unsupported composition and budget refusals leave every byte copied. */
#define main ps_p7b_case_main
#include "p7b_native.c"
#undef main
static unsigned checks;
static void refuse(PsContactBody *b,unsigned n,PsWorld *w,PsRestPolicy *p,const char *expected){
 PsRestStep out,saved;PsCoulombTrace t,ts;PsContactBody before[8];memcpy(before,b,sizeof(before));memset(&out,0xa5,sizeof(out));memcpy(&saved,&out,sizeof(out));memset(&t,0xa5,sizeof(t));memcpy(&ts,&t,sizeof(t));const char *e=ps_contact_coulomb_step(b,n,w,p,&out,&t);assert(e&&(!expected||!strcmp(e,expected)));assert(!memcmp(&out,&saved,sizeof(out))&&!memcmp(&t,&ts,sizeof(t))&&!memcmp(b,before,sizeof(before)));checks++;
}
int main(int argc,char **argv){
 assert(argc==2);char *raw=NULL;size_t length=0;assert(!ps_file_read(argv[1],&raw,&length));PsJson j;assert(ps_json_parse_physical(&j,raw,length,-1));PsExperiment *e=calloc(1,sizeof(*e));assert(e&&!ps_experiment_admit(j.root,e));ps_json_close(&j);free(raw);PsContactBody b[8]={0};unsigned n=e->physical.count;
 for(unsigned i=0;i<n;i++){b[i].sphere=e->physical.initial[i];memcpy(b[i].omega,b[i].sphere.omega,sizeof(b[i].omega));memcpy(b[i].orientation,b[i].sphere.orientation,sizeof(b[i].orientation));}PsWorld w=e->physical.world;PsRestPolicy p={.5,.1,64,76},bad=p;
 bad.friction=NAN;refuse(b,n,&w,&bad,"coulomb_policy");bad=p;bad.friction=-.1;refuse(b,n,&w,&bad,"coulomb_policy");bad=p;bad.sweeps=0;refuse(b,n,&w,&bad,"coulomb_policy");bad=p;bad.sweeps=65;refuse(b,n,&w,&bad,"coulomb_policy");bad=p;bad.constraint_capacity=0;refuse(b,n,&w,&bad,"rest_contact_capacity");refuse(b,9,&w,&p,"rest_body_capacity");b[0].orientation[0]=.5;refuse(b,n,&w,&p,"rest_angular_state");b[0].orientation[0]=1;
 b[1].sphere.x[0]=.24;refuse(b,2,&w,&p,"rest_penetration");
 /* Simultaneous shared-body triple remains outside the isolated envelope. */
 b[2]=b[1];b[2].sphere.id=3;for(unsigned i=0;i<3;i++){b[i].sphere.x[0]=((double)i-1)*.2504;b[i].sphere.x[1]=0;b[i].sphere.v[0]=1-(double)i;b[i].sphere.v[1]=0;}refuse(b,3,&w,&p,"contact_simultaneous_shared_body");
 /* A second, disjoint arrival uses the same per-tick sweep budget. */
 b[3]=b[1];b[3].sphere.id=4;for(unsigned i=0;i<4;i++){b[i].sphere.x[0]=(i%2)*.25+(i/2)*2;b[i].sphere.x[1]=0;b[i].sphere.v[0]=(i%2)?-1:1;b[i].sphere.v[1]=0;}b[3].sphere.x[0]+=.0008;bad=p;bad.sweeps=1;refuse(b,4,&w,&bad,"coulomb_sweep_budget");PsRestStep ok;PsCoulombTrace t;assert(!ps_contact_coulomb_step(b,4,&w,&p,&ok,&t)&&t.count==2&&ok.sweeps==2);checks++;
 w.gravity[2]=-9.81;w.plane_count=1;w.planes[0]=(PsPlane){0};w.planes[0].id=1;w.planes[0].normal[2]=1;b[0].sphere.x[2]=.125;b[0].sphere.v[2]=0;refuse(b,1,&w,&p,"coulomb_support_unqualified");w.gravity[2]=0;assert(!ps_contact_coulomb_step(b,1,&w,&p,&ok,&t));checks++;
 printf("{\"passed\":true,\"checks\":%u,\"input_output_trace_atomic\":true,\"ordinary_recovery\":true}\n",checks);free(e);return 0;
}
