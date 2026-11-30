/* Bounded transition refusals retain caller input, complete output and trace. */
#define main ps_p7c_case_main
#include "p7c_native.c"
#undef main
static unsigned checks;
static void refuse(PsContactBody *b,unsigned n,PsWorld *w,PsRestPolicy *p,const char *expected){
 PsRestStep out,saved;PsCoulombTrace t,ts;PsContactBody before[8];memcpy(before,b,sizeof(before));memset(&out,0xa5,sizeof(out));memcpy(&saved,&out,sizeof(out));memset(&t,0xa5,sizeof(t));memcpy(&ts,&t,sizeof(t));const char *e=ps_contact_transition_step(b,n,w,p,&out,&t);assert(e&&(!expected||!strcmp(e,expected)));assert(!memcmp(&out,&saved,sizeof(out))&&!memcmp(&t,&ts,sizeof(t))&&!memcmp(b,before,sizeof(before)));checks++;
}
int main(int argc,char **argv){
 assert(argc==2);char *raw=NULL;size_t bytes=0;assert(!ps_file_read(argv[1],&raw,&bytes));PsJson j;assert(ps_json_parse_physical(&j,raw,bytes,-1));PsExperiment *e=calloc(1,sizeof(*e));assert(e&&!ps_experiment_admit(j.root,e));ps_json_close(&j);free(raw);PsContactBody b[8]={0};for(unsigned i=0;i<2;i++){b[i].sphere=e->physical.initial[i];memcpy(b[i].omega,b[i].sphere.omega,sizeof(b[i].omega));memcpy(b[i].orientation,b[i].sphere.orientation,sizeof(b[i].orientation));}PsWorld w=e->physical.world;PsRestPolicy p={0,.5,64,76},bad=p;
 bad.friction=NAN;refuse(b,2,&w,&bad,"transition_policy");bad=p;bad.friction=-.1;refuse(b,2,&w,&bad,"transition_policy");bad=p;bad.sweeps=0;refuse(b,2,&w,&bad,"transition_policy");bad=p;bad.constraint_capacity=0;refuse(b,2,&w,&bad,"rest_contact_capacity");refuse(b,3,&w,&p,"transition_body_capacity");b[0].orientation[0]=.5;refuse(b,2,&w,&p,"rest_angular_state");b[0].orientation[0]=1;
 bad=p;bad.sweeps=2;PsRestStep ok;for(unsigned i=0;i<140;i++){assert(!ps_contact_transition_step(b,2,&w,&bad,&ok,NULL));memcpy(b,ok.bodies,2*sizeof(*b));}refuse(b,2,&w,&bad,"transition_sweep_budget");assert(!ps_contact_transition_step(b,2,&w,&p,&ok,NULL));checks++;
 for(unsigned i=0;i<2;i++){memset(b[i].sphere.v,0,sizeof(b[i].sphere.v));memset(b[i].omega,0,sizeof(b[i].omega));b[i].sphere.x[0]=i?2:0;b[i].sphere.x[2]=.1251;b[i].sphere.v[2]=-1;}
 refuse(b,2,&w,&p,"contact_simultaneous_shared_body");for(unsigned i=0;i<2;i++){b[i].sphere.x[0]=i*.25;b[i].sphere.x[2]=.125;b[i].sphere.v[2]=0;}refuse(b,2,&w,&p,"transition_contact_graph_unqualified");b[1].sphere.x[0]=2;assert(!ps_contact_transition_step(b,2,&w,&p,&ok,NULL));checks++;
 /* A new plane arrival during curved support is deliberately uncertified. */
 w.plane_count=2;w.planes[1]=(PsPlane){0};w.planes[1].id=2;w.planes[1].normal[0]=-1;w.planes[1].offset=-.1252;
 for(unsigned i=0;i<2;i++){b[i].sphere.x[0]=0;b[i].sphere.x[2]=.125+i*.25;memset(b[i].sphere.v,0,sizeof(b[i].sphere.v));memset(b[i].omega,0,sizeof(b[i].omega));}b[1].sphere.v[0]=.5;refuse(b,2,&w,&p,"transition_curved_arrival_unqualified");
 printf("{\"passed\":true,\"checks\":%u,\"input_output_trace_atomic\":true,\"ordinary_recovery\":true}\n",checks);free(e);return 0;
}
