/* Native budget/refusal proof shares only the fixture reader with the corpus. */
#define main ps_p6b_case_main
#include "p6b_native.c"
#undef main
static unsigned checks;
static void refuse(const PsContactBody *b,unsigned n,const PsWorld *w,const PsRestPolicy *p,const char *expected){
 PsRestStep out,saved;memset(&out,0xa5,sizeof(out));saved=out;PsContactBody before[PS_REST_BODY_CAP];memcpy(before,b,sizeof(before));
 const char *e=ps_contact_event_step(b,n,w,p,&out);assert(e&&(!expected||!strcmp(e,expected)));assert(!memcmp(&out,&saved,sizeof(out))&&!memcmp(before,b,sizeof(before)));checks++;
}
int main(int argc,char **argv){
 assert(argc==2);char *raw=NULL;size_t length=0;assert(!ps_file_read(argv[1],&raw,&length));PsJson j;assert(ps_json_parse_physical(&j,raw,length,-1));PsExperiment *e=calloc(1,sizeof(*e));assert(e&&!ps_experiment_admit(j.root,e));ps_json_close(&j);free(raw);
 PsContactBody b[PS_REST_BODY_CAP]={0};unsigned n=e->physical.count;for(unsigned i=0;i<n;i++){b[i].sphere=e->physical.initial[i];memcpy(b[i].omega,b[i].sphere.omega,sizeof(b[i].omega));memcpy(b[i].orientation,b[i].sphere.orientation,sizeof(b[i].orientation));}
 PsWorld world=e->physical.world;PsRestPolicy p={1,0,64,76},bad=p;bad.friction=.1;refuse(b,n,&world,&bad,"event_policy");bad=p;bad.restitution=NAN;refuse(b,n,&world,&bad,"event_policy");bad=p;bad.sweeps=0;refuse(b,n,&world,&bad,"event_policy");bad=p;bad.constraint_capacity=0;refuse(b,n,&world,&bad,"rest_contact_capacity");refuse(b,9,&world,&p,"rest_body_capacity");
 b[0].orientation[0]=.5;refuse(b,n,&world,&p,"rest_angular_state");b[0].orientation[0]=1;
 PsContactStep out,saved;PsEventDiagnostics diag,ds;PsParticle particles[PS_REST_BODY_CAP];for(unsigned i=0;i<n;i++)particles[i]=b[i].sphere;
 PsContactPolicy cp={1,PS_CONTACT_PAIR_CAP,PS_CONTACT_PAIR_CAP,256,64};
 for(unsigned guard=0;guard<2;guard++){
  PsContactPolicy weak=cp;if(guard==0)weak.root_budget=0;else weak.event_budget=0;memset(&out,0xa5,sizeof(out));saved=out;memset(&diag,0xa5,sizeof(diag));ds=diag;
  const char *error=ps_contact_advance_event(particles,n,&world,&weak,64,&out,&diag);assert(error&&!strcmp(error,guard?"contact_event_budget":"contact_root_budget"));assert(!memcmp(&out,&saved,sizeof(out))&&!memcmp(&diag,&ds,sizeof(diag)));checks++;
 }
 assert(!ps_contact_advance_event(particles,n,&world,&cp,64,&out,&diag));assert(out.events==1&&out.max_time_width<=1e-12);checks++;
 /* Two supports and one arrival need a second evaluation; total support sweeps
    are bounded over the complete outer tick, not renewed at each event. */
 world.gravity[2]=-9.81;world.plane_count=1;world.planes[0]=(PsPlane){0};world.planes[0].id=1;world.planes[0].normal[2]=1;
 for(unsigned i=0;i<n;i++)b[i].sphere.x[2]=b[i].sphere.radius;
 bad=p;bad.sweeps=1;refuse(b,n,&world,&bad,"event_support_budget");PsRestStep ok;assert(!ps_contact_event_step(b,n,&world,&p,&ok)&&ok.sweeps<=64);checks++;
 b[1].sphere.x[2]=1;refuse(b,n,&world,&p,"event_nonuniform_acceleration");b[1].sphere.x[2]=b[1].sphere.radius;
 /* A shared-body simultaneous triple arrival remains an explicit refusal. */
 world.gravity[2]=0;world.plane_count=0;b[2]=b[1];b[2].sphere.id=3;for(unsigned i=0;i<3;i++){b[i].sphere.x[0]=((double)i-1)*.2504;b[i].sphere.x[1]=0;b[i].sphere.x[2]=0;b[i].sphere.v[0]=1-(double)i;}
 refuse(b,3,&world,&p,"contact_simultaneous_shared_body");
 /* Ordinary success after refusal; frictionless spin uses Ball orientation. */
 for(unsigned i=0;i<2;i++){b[i].sphere.x[0]=i?.1252:-.1252;b[i].sphere.v[0]=i?-1:1;b[i].omega[2]=2;}
 assert(!ps_contact_event_step(b,2,&world,&p,&ok)&&ok.bodies[0].orientation[3]>0&&ok.bodies[0].omega[2]==2);checks++;
 printf("{\"passed\":true,\"checks\":%u,\"budget_and_refusal_output_atomic\":true,\"ordinary_recovery\":true}\n",checks);free(e);return 0;
}
