/* Qualification only: calls the existing production law selected by descriptor. */
#include "../src/contact/transition.h"
#include "../src/contact/event.h"
#include "../src/contact/profile.h"
#include "../src/document/schema.h"
#include "../src/experiment/store.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define TAIL 500u
static double length(const double *v){return sqrt(v[0]*v[0]+v[1]*v[1]+v[2]*v[2]);}
static double energy(const PsContactBody *b,unsigned n){double k=0;for(unsigned i=0;i<n;i++){double v=length(b[i].sphere.v),o=length(b[i].omega);k+=.5*b[i].sphere.mass*v*v+.2*b[i].sphere.mass*b[i].sphere.radius*b[i].sphere.radius*o*o;}return k;}
static void vec(const double *v,unsigned n){putchar('[');for(unsigned i=0;i<n;i++)printf("%s%.17g",i?",":"",v[i]);putchar(']');}
static void bodies(const PsContactBody *b,unsigned n){putchar('[');for(unsigned i=0;i<n;i++){printf("%s{\"id\":\"%llu\",\"mass\":%.17g,\"radius\":%.17g,\"position\":",i?",":"",(unsigned long long)b[i].sphere.id,b[i].sphere.mass,b[i].sphere.radius);vec(b[i].sphere.x,3);printf(",\"velocity\":");vec(b[i].sphere.v,3);printf(",\"omega\":");vec(b[i].omega,3);printf(",\"orientation\":");vec(b[i].orientation,4);putchar('}');}putchar(']');}
int main(int argc,char **argv){
 assert(argc==2);char *raw=NULL;size_t bytes=0;assert(!ps_file_read(argv[1],&raw,&bytes));PsJson json;assert(ps_json_parse_physical(&json,raw,bytes,-1));PsExperiment *e=calloc(1,sizeof(*e));assert(e);const char *error=ps_experiment_admit(json.root,e);if(error)fprintf(stderr,"admission:%s\n",error);assert(!error);ps_json_close(&json);free(raw);
 unsigned n=e->physical.count;PsContactBody b[8]={0},saved[8],anchor[8]={0};for(unsigned i=0;i<n;i++){b[i].sphere=e->physical.initial[i];memcpy(b[i].omega,b[i].sphere.omega,sizeof(b[i].omega));memcpy(b[i].orientation,b[i].sphere.orientation,sizeof(b[i].orientation));}
 PsRestProfilePolicy *p=&e->physical.world.contact;PsRestPolicy policy={p->restitution,p->friction,p->sweeps,p->capacity};PsRestStep *out=malloc(sizeof(*out)),*poison=malloc(sizeof(*poison));assert(out&&poison);memset(poison,0xa5,sizeof(*poison));
 PsCoulombTrace trace;unsigned event_count=0;double first_lo=0,first_hi=0;
 unsigned long long completed=0,last_moving=0,first_active=0;double nr=0,tr=0,penetration=0,qe=0,balance=0,creation=0,work=0,loss=0,defect=0,k0=energy(b,n),speed=0,spin=0,tail_speed=0,tail_spin=0,tail_drift=0;
 double checkpoints[4]={0};unsigned max_constraints=0,max_sweeps=0;
 for(;completed<e->total_steps;completed++){
  memcpy(saved,b,sizeof(saved));memcpy(out,poison,sizeof(*out));error=ps_contact_transition_step(b,n,&e->physical.world,&policy,out,&trace);assert(!memcmp(saved,b,sizeof(saved)));
  if(error){assert(!memcmp(out,poison,sizeof(*out)));break;}
  if(trace.count){if(!event_count){first_lo=completed*.001+trace.events[0].time_lo;first_hi=completed*.001+trace.events[0].time_hi;}event_count+=trace.count;}
  assert(out->sweeps<=p->sweeps&&out->constraint_count<=p->capacity);if(out->constraint_count>max_constraints)max_constraints=out->constraint_count;if(out->sweeps>max_sweeps)max_sweeps=out->sweeps;
  if(out->active_constraints&&!first_active)first_active=completed+1;
  work+=out->gravity_position_work;loss+=out->dissipation;defect+=out->integration_defect;nr=fmax(nr,out->normal_residual);tr=fmax(tr,out->tangent_residual);penetration=fmax(penetration,out->penetration);
  double k=energy(out->bodies,n),scale=fmax(1,k+k0+fabs(work)+loss+fabs(defect));balance=fmax(balance,fabs(k-k0-work+loss-defect)/scale);creation=fmax(creation,(k-k0-work)/scale);
  memcpy(b,out->bodies,n*sizeof(*b));if(completed+1==e->total_steps-TAIL)memcpy(anchor,b,sizeof(anchor));
  double tick_speed=0,tick_spin=0;
  for(unsigned i=0;i<n;i++){
   tick_speed=fmax(tick_speed,length(b[i].sphere.v));tick_spin=fmax(tick_spin,length(b[i].omega));double q=0;for(unsigned kq=0;kq<4;kq++)q+=b[i].orientation[kq]*b[i].orientation[kq];qe=fmax(qe,fabs(sqrt(q)-1));
   if(completed+1>e->total_steps-TAIL){double d[3];for(unsigned kq=0;kq<3;kq++)d[kq]=b[i].sphere.x[kq]-anchor[i].sphere.x[kq];tail_drift=fmax(tail_drift,length(d));}
  }
  speed=fmax(speed,tick_speed);spin=fmax(spin,tick_spin);if(tick_speed>1e-8||tick_spin>1e-8)last_moving=completed+1;
  if(completed+1>e->total_steps-TAIL){tail_speed=fmax(tail_speed,tick_speed);tail_spin=fmax(tail_spin,tick_spin);}
  if(completed+1==1)checkpoints[0]=tick_speed;if(completed+1==10)checkpoints[1]=tick_speed;if(completed+1==100)checkpoints[2]=tick_speed;if(completed+1==1000)checkpoints[3]=tick_speed;
  assert(isfinite(balance)&&isfinite(creation)&&isfinite(speed)&&isfinite(spin)&&nr<=1e-8&&tr<=1e-8&&penetration<=1e-9&&qe<=1e-10&&balance<=1e-8&&creation<=1e-8);
 }
 printf("{\"event_count\":%u,\"first_arrival\":[%.17g,%.17g],\"completed_steps\":\"%llu\",\"failed_step\":\"%llu\",\"error\":\"%s\",\"first_active_step\":\"%llu\",\"last_moving_step\":\"%llu\",\"input_and_refusal_output_preserved\":true,\"max_constraints\":%u,\"max_sweeps\":%u,\"peak\":{\"normal_residual_mps\":%.17g,\"tangent_residual_mps\":%.17g,\"penetration_m\":%.17g,\"quaternion_error\":%.17g,\"scaled_energy_balance\":%.17g,\"scaled_physical_energy_creation\":%.17g,\"speed_mps\":%.17g,\"spin_radps\":%.17g},\"tail\":{\"steps\":%u,\"speed_mps\":%.17g,\"spin_radps\":%.17g,\"drift_m\":%.17g},\"speed_at_1_10_100_1000\":",event_count,first_lo,first_hi,completed,error?completed+1:0,error?error:"none",first_active,last_moving,max_constraints,max_sweeps,nr,tr,penetration,qe,balance,creation,speed,spin,TAIL,tail_speed,tail_spin,tail_drift);vec(checkpoints,4);printf(",\"bodies\":");bodies(b,n);printf(",\"previous\":");bodies(saved,n);printf(",\"final_constraints\":[");
 if(!error)for(unsigned i=0;i<out->constraint_count;i++){
  PsRestConstraint *c=&out->constraints[i];printf("%s{\"a\":\"%llu\",\"b\":\"%llu\",\"plane_id\":%u,\"gap_m\":%.17g,\"normal_impulse_Ns\":%.17g,\"tangent_impulse_Ns\":",i?",":"",(unsigned long long)c->a,(unsigned long long)c->b,c->plane_id,c->gap,c->normal_impulse);vec(c->tangent_impulse,3);putchar('}');
 }
 printf("],\"physical_dissipation_J\":%.17g,\"gravity_work_J\":%.17g}\n",loss,work);free(out);free(poison);free(e);return 0;
}
