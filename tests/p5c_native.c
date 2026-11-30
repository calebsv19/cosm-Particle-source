/* Per-step measurements against the exact admitted experiment and production API. */
#include "../src/contact/rest.h"
#include "../src/document/schema.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static double length(const double v[3]){return sqrt(v[0]*v[0]+v[1]*v[1]+v[2]*v[2]);}
static double energy(const PsContactBody *b,unsigned n){double k=0;for(unsigned i=0;i<n;i++)k+=.5*b[i].sphere.mass*pow(length(b[i].sphere.v),2)+.2*b[i].sphere.mass*b[i].sphere.radius*b[i].sphere.radius*pow(length(b[i].omega),2);return k;}
static void vec(const double *v,unsigned n){printf("[");for(unsigned i=0;i<n;i++)printf("%s%.17g",i?",":"",v[i]);printf("]");}
int main(int argc,char **argv){
 assert(argc==2);FILE *file=fopen(argv[1],"rb");assert(file);assert(!fseek(file,0,SEEK_END));long bytes=ftell(file);assert(bytes>0&&bytes<PS_REQUEST_BYTES);rewind(file);char *raw=calloc((size_t)bytes+1,1);assert(raw&&fread(raw,1,(size_t)bytes,file)==(size_t)bytes);fclose(file);
 PsJson parsed;assert(ps_json_parse_physical(&parsed,raw,(size_t)bytes,-1));PsExperiment *experiment=calloc(1,sizeof(*experiment));assert(experiment);const char *error=ps_experiment_admit(parsed.root,experiment);if(error)fprintf(stderr,"admission:%s\n",error);assert(!error);ps_json_close(&parsed);free(raw);
 unsigned n=experiment->physical.count;assert(n<=8);PsWorld *world=&experiment->physical.world;PsRestProfilePolicy *p=&world->contact;PsRestPolicy policy={p->restitution,p->friction,p->sweeps,p->capacity};PsContactBody bodies[8]={0},initial[8],saved[8];
 for(unsigned i=0;i<n;i++){bodies[i].sphere=experiment->physical.initial[i];memcpy(bodies[i].omega,bodies[i].sphere.omega,sizeof(bodies[i].omega));memcpy(bodies[i].orientation,bodies[i].sphere.orientation,sizeof(bodies[i].orientation));}memcpy(initial,bodies,sizeof(bodies));
 PsRestStep *step=malloc(sizeof(*step));unsigned char *poison=malloc(sizeof(*step));assert(step&&poison);memset(poison,0xa5,sizeof(*step));
 double k0=energy(bodies,n),work=0,dissipation=0,defect=0,drift=0,speed=0,spin=0,nr=0,tr=0,penetration=0,qe=0,balance=0;unsigned constraints=0;unsigned long long completed=0;
 for(;completed<experiment->total_steps;completed++){
  memcpy(saved,bodies,sizeof(saved));memcpy(step,poison,sizeof(*step));error=ps_contact_constrained_step(bodies,n,world,&policy,step);assert(!memcmp(saved,bodies,sizeof(saved)));
  if(error){assert(!memcmp(step,poison,sizeof(*step)));break;}
  assert(step->sweeps==policy.sweeps&&step->constraint_count<=76);if(step->constraint_count>constraints)constraints=step->constraint_count;
  work+=step->gravity_position_work;dissipation+=step->dissipation;defect+=step->integration_defect;nr=fmax(nr,step->normal_residual);tr=fmax(tr,step->tangent_residual);penetration=fmax(penetration,step->penetration);
  memcpy(bodies,step->bodies,n*sizeof(*bodies));
  for(unsigned i=0;i<n;i++){double delta[3],q=0;for(unsigned k=0;k<3;k++)delta[k]=bodies[i].sphere.x[k]-initial[i].sphere.x[k];for(unsigned k=0;k<4;k++)q+=bodies[i].orientation[k]*bodies[i].orientation[k];drift=fmax(drift,length(delta));speed=fmax(speed,length(bodies[i].sphere.v));spin=fmax(spin,length(bodies[i].omega));qe=fmax(qe,fabs(sqrt(q)-1));}
  double k=energy(bodies,n),scale=fmax(1,k+k0+fabs(work)+dissipation+fabs(defect));balance=fmax(balance,fabs(k-k0-work+dissipation-defect)/scale);
  assert(isfinite(drift)&&isfinite(speed)&&isfinite(spin)&&isfinite(balance)&&nr<=1e-8&&tr<=1e-8&&penetration<=1e-9&&qe<=1e-10&&balance<=1e-8);
 }
 printf("{\"completed_steps\":\"%llu\",\"outcome\":\"%s\",\"error\":\"%s\",\"failed_step\":\"%llu\",\"input_preserved\":true,\"refusal_output_preserved\":true,\"peak\":{\"drift_m\":%.17g,\"speed_mps\":%.17g,\"spin_radps\":%.17g,\"normal_residual_mps\":%.17g,\"tangent_residual_mps\":%.17g,\"penetration_m\":%.17g,\"quaternion_error\":%.17g,\"scaled_energy_balance_error\":%.17g},\"constraints\":%u,\"bodies\":[",completed,error?"refused":"accepted",error?error:"none",error?completed+1:0,drift,speed,spin,nr,tr,penetration,qe,balance,constraints);
 for(unsigned i=0;i<n;i++){PsContactBody *b=&bodies[i];printf("%s{\"id\":\"%llu\",\"mass\":%.17g,\"radius\":%.17g,\"position\":",i?",":"",(unsigned long long)b->sphere.id,b->sphere.mass,b->sphere.radius);vec(b->sphere.x,3);printf(",\"velocity\":");vec(b->sphere.v,3);printf(",\"omega\":");vec(b->omega,3);printf(",\"orientation\":");vec(b->orientation,4);printf("}");}
 printf("]}\n");free(poison);free(step);free(experiment);return 0;
}
