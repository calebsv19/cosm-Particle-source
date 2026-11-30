/* Native event-Coulomb proof using frozen descriptor inputs, without admission. */
#include "../src/contact/coulomb.h"
#include "../src/document/json.h"
#include "../src/document/schema.h"
#include "../src/experiment/store.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static void conserved(const PsContactBody *b,unsigned n,double p[3],double l[3]){for(unsigned i=0;i<n;i++){const PsParticle *s=&b[i].sphere;for(unsigned k=0;k<3;k++){unsigned a=(k+1)%3,c=(k+2)%3;p[k]+=s->mass*s->v[k];l[k]+=s->mass*(s->x[a]*s->v[c]-s->x[c]*s->v[a])+.4*s->mass*s->radius*s->radius*b[i].omega[k];}}}
static void vector(const double *v,unsigned n){putchar('[');for(unsigned i=0;i<n;i++)printf("%s%.17g",i?",":"",v[i]);putchar(']');}
int main(int argc,char **argv){
 assert(argc==2);char *raw=NULL;size_t length=0;assert(!ps_file_read(argv[1],&raw,&length));PsJson j;assert(ps_json_parse_physical(&j,raw,length,-1));PsExperiment *e=calloc(1,sizeof(*e));assert(e&&!ps_experiment_admit(j.root,e));ps_json_close(&j);free(raw);
 unsigned n=e->physical.count;PsContactBody b[8]={0},saved[8];for(unsigned i=0;i<n;i++){b[i].sphere=e->physical.initial[i];memcpy(b[i].omega,b[i].sphere.omega,sizeof(b[i].omega));memcpy(b[i].orientation,b[i].sphere.orientation,sizeof(b[i].orientation));}
 double p0[3]={0},l0[3]={0};conserved(b,n,p0,l0);
 PsRestPolicy p={e->physical.world.contact.restitution,e->physical.world.contact.friction,e->physical.world.contact.sweeps,e->physical.world.contact.capacity};PsRestStep out,poison;PsCoulombTrace trace,tp;memset(&poison,0xa5,sizeof(poison));memset(&tp,0xa5,sizeof(tp));unsigned events=0;double lo=0,hi=0,loss=0,jn=0,jt[3]={0},nr=0,tr=0,pen=0,qe=0;
 for(unsigned long long tick=0;tick<e->total_steps;tick++){
  memcpy(saved,b,sizeof(b));out=poison;trace=tp;const char *error=ps_contact_coulomb_step(b,n,&e->physical.world,&p,&out,&trace);assert(!memcmp(saved,b,sizeof(b)));if(error){assert(!memcmp(&out,&poison,sizeof(out))&&!memcmp(&trace,&tp,sizeof(trace)));fprintf(stderr,"tick %llu: %s\n",tick,error);return 1;}
  assert(out.sweeps<=p.sweeps);if(trace.count){assert(out.active_constraints);if(!events){lo=tick*.001+trace.events[0].time_lo;hi=tick*.001+trace.events[0].time_hi;}events+=trace.count;}
  nr=fmax(nr,out.normal_residual);tr=fmax(tr,out.tangent_residual);pen=fmax(pen,out.penetration);loss+=out.dissipation;
  for(unsigned i=0;i<out.constraint_count;i++){jn+=out.constraints[i].normal_impulse;for(unsigned k=0;k<3;k++)jt[k]+=out.constraints[i].tangent_impulse[k];}
  for(unsigned i=0;i<n;i++){double q=0;for(unsigned k=0;k<4;k++)q+=out.bodies[i].orientation[k]*out.bodies[i].orientation[k];qe=fmax(qe,fabs(sqrt(q)-1));}memcpy(b,out.bodies,n*sizeof(*b));
 }
 double momentum=0,angular=0;if(!e->physical.world.plane_count){double p1[3]={0},l1[3]={0};conserved(b,n,p1,l1);for(unsigned k=0;k<3;k++){momentum=fmax(momentum,fabs(p1[k]-p0[k])/fmax(1,fabs(p0[k])));angular=fmax(angular,fabs(l1[k]-l0[k])/fmax(1,fabs(l0[k])));}assert(momentum<=1e-10&&angular<=1e-10);}
 printf("{\"momentum_error\":%.17g,\"angular_momentum_error\":%.17g,\"events\":%u,\"arrival\":[%.17g,%.17g],\"dissipation\":%.17g,\"jn\":%.17g,\"jt\":",momentum,angular,events,lo,hi,loss,jn);vector(jt,3);printf(",\"peak\":{\"normal\":%.17g,\"tangent\":%.17g,\"penetration\":%.17g,\"quaternion\":%.17g},\"bodies\":[",nr,tr,pen,qe);
 for(unsigned i=0;i<n;i++){if(i)putchar(',');printf("{\"id\":\"%llu\",\"position\":",(unsigned long long)b[i].sphere.id);vector(b[i].sphere.x,3);printf(",\"velocity\":");vector(b[i].sphere.v,3);printf(",\"omega\":");vector(b[i].omega,3);printf(",\"orientation\":");vector(b[i].orientation,4);putchar('}');}puts("]}");free(e);return 0;
}
