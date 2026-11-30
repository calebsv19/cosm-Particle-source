/* Exact event-law qualification; no diagnostic copies of production math. */
#include "../src/contact/event.h"
#include "../src/document/json.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "../src/document/schema.h"
#include "../src/experiment/store.h"
#include <assert.h>
#include <stdio.h>
static void vector_json(const double *v,unsigned n){putchar('[');for(unsigned i=0;i<n;i++)printf("%s%.17g",i?",":"",v[i]);putchar(']');}
static void body_json(const PsContactBody *p){printf("{\"id\":\"%llu\",\"mass\":%.17g,\"radius\":%.17g,\"position\":",(unsigned long long)p->sphere.id,p->sphere.mass,p->sphere.radius);vector_json(p->sphere.x,3);printf(",\"velocity\":");vector_json(p->sphere.v,3);printf(",\"omega\":");vector_json(p->omega,3);printf(",\"orientation\":");vector_json(p->orientation,4);putchar('}');}
static void bodies_json(const PsContactBody *p,unsigned n){putchar('[');for(unsigned i=0;i<n;i++){if(i)putchar(',');body_json(p+i);}putchar(']');}
int main(int argc,char **argv){
 assert(argc==2);char *raw=NULL;size_t length=0;assert(!ps_file_read(argv[1],&raw,&length));PsJson parsed;assert(ps_json_parse_physical(&parsed,raw,length,-1));PsExperiment *e=calloc(1,sizeof(*e));assert(e);const char *error=ps_experiment_admit(parsed.root,e);if(error)fprintf(stderr,"admission:%s\n",error);assert(!error);ps_json_close(&parsed);free(raw);
 unsigned n=e->physical.count;PsContactBody b[PS_REST_BODY_CAP]={0},saved[PS_REST_BODY_CAP];for(unsigned i=0;i<n;i++){b[i].sphere=e->physical.initial[i];memcpy(b[i].omega,b[i].sphere.omega,sizeof(b[i].omega));memcpy(b[i].orientation,b[i].sphere.orientation,sizeof(b[i].orientation));}
 PsRestPolicy policy={e->physical.world.contact.restitution,e->physical.world.contact.friction,e->physical.world.contact.sweeps,e->physical.world.contact.capacity};PsRestStep *out=malloc(sizeof(*out)),*poison=malloc(sizeof(*poison));assert(out&&poison);memset(poison,0xa5,sizeof(*poison));unsigned long long completed=0,first_active=0;double bracket=0;unsigned events=0;double nr=0,tr=0,pen=0,qe=0,work=0,loss=0,defect=0,energy_error=0,k0=0;
 for(unsigned i=0;i<n;i++){double v2=0,w2=0;for(unsigned j=0;j<3;j++){v2+=b[i].sphere.v[j]*b[i].sphere.v[j];w2+=b[i].omega[j]*b[i].omega[j];}k0+=.5*b[i].sphere.mass*v2+.2*b[i].sphere.mass*b[i].sphere.radius*b[i].sphere.radius*w2;}
 printf("{\"stage_traces\":[");
 for(;completed<e->total_steps;completed++){
  memcpy(saved,b,sizeof(b));memcpy(out,poison,sizeof(*out));error=ps_contact_event_step(b,n,&e->physical.world,&policy,out);assert(!memcmp(saved,b,sizeof(b)));
  if(error){assert(!memcmp(out,poison,sizeof(*out)));break;}
  PsParticle particles[PS_REST_BODY_CAP];for(unsigned i=0;i<n;i++)particles[i]=b[i].sphere;
  PsContactStep event;PsEventDiagnostics diag;PsContactPolicy cp={policy.restitution,PS_CONTACT_PAIR_CAP,PS_CONTACT_PAIR_CAP,256,64};
  assert(!ps_contact_advance_event(particles,n,&e->physical.world,&cp,policy.sweeps,&event,&diag));
  bracket=fmax(bracket,event.max_time_width);events+=event.events;assert(bracket<=1e-12&&diag.sweeps<=policy.sweeps);
  for(unsigned i=0;i<n;i++)for(unsigned k=0;k<3;k++)assert(event.bodies[i].x[k]==out->bodies[i].sphere.x[k]&&event.bodies[i].v[k]==out->bodies[i].sphere.v[k]);
  if(out->active_constraints&&!first_active){first_active=completed+1;}
  nr=fmax(nr,out->normal_residual);tr=fmax(tr,out->tangent_residual);pen=fmax(pen,out->penetration);work+=out->gravity_position_work;loss+=out->dissipation;defect+=out->integration_defect;double k=0;
  for(unsigned i=0;i<n;i++){double v2=0,w2=0,q=0;for(unsigned j=0;j<3;j++){v2+=out->bodies[i].sphere.v[j]*out->bodies[i].sphere.v[j];w2+=out->bodies[i].omega[j]*out->bodies[i].omega[j];}for(unsigned j=0;j<4;j++)q+=out->bodies[i].orientation[j]*out->bodies[i].orientation[j];qe=fmax(qe,fabs(sqrt(q)-1));k+=.5*b[i].sphere.mass*v2+.2*b[i].sphere.mass*b[i].sphere.radius*b[i].sphere.radius*w2;}
  energy_error=fmax(energy_error,fabs(k-k0-work+loss-defect)/fmax(1,k+k0+fabs(work)+loss+fabs(defect)));assert(nr<=1e-8&&tr<=1e-8&&pen<=1e-9&&qe<=1e-10&&energy_error<=1e-8);memcpy(b,out->bodies,n*sizeof(*b));
 }
 printf("],\"completed_steps\":\"%llu\",\"failed_step\":\"%llu\",\"error\":\"%s\",\"first_active_step\":\"%llu\",\"input_and_refusal_output_preserved\":true,\"events\":%u,\"peak\":{\"arrival_bracket_s\":%.17g,\"normal_residual\":%.17g,\"tangent_residual\":%.17g,\"penetration\":%.17g,\"quaternion_error\":%.17g,\"scaled_energy_balance\":%.17g},\"bodies\":",completed,error?completed+1:0,error?error:"none",first_active,events,bracket,nr,tr,pen,qe,energy_error);bodies_json(b,n);printf("}\n");free(out);free(poison);free(e);return 0;
}
