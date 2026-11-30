/* Independent sticky-cluster controls for the new opt-in coordinator. */
#include "../src/contact/three.h"
#include "../src/contact/profile.h"
#include <math.h>
#include <fenv.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned checks;
static void need(int ok,const char *why){checks++;if(!ok){fprintf(stderr,"three-body failure: %s\n",why);exit(1);}}
static void near(double x,double y,double tol,const char *why){need(isfinite(x)&&fabs(x-y)<=tol,why);}
static PsWorld world(void){PsWorld w={0};w.enabled=1;w.contact=(PsRestProfilePolicy){5,64,3,0,0};for(unsigned k=0;k<3;k++){w.min[k]=-10;w.max[k]=10;}return w;}
static PsContactBody body(unsigned id,double mass,double x,double v){PsContactBody b={0};b.sphere=(PsParticle){.id=id,.material=1,.mass=mass,.radius=.125,.x={x,0,0},.v={v,0,0},.rotational=1,.orientation={1,0,0,0}};b.orientation[0]=1;return b;}
/* Independent point masses with finite-radius cluster offsets. Merge the earliest
 * neighboring sticky clusters; simultaneous merges share one momentum average. */
static void reference(const PsContactBody in[3],double duration,double x[3],double v[3]){
 unsigned cluster[3]={0,1,2};double mass[3];for(unsigned i=0;i<3;i++){x[i]=in[i].sphere.x[0];v[i]=in[i].sphere.v[0];mass[i]=in[i].sphere.mass;}
 double elapsed=0;
 for(unsigned event=0;event<3;event++){
  double t[2]={INFINITY,INFINITY},next=INFINITY;
  for(unsigned i=0;i<2;i++)if(cluster[i]!=cluster[i+1]&&v[i]>v[i+1]){t[i]=fmax(0,(x[i+1]-x[i]-.25)/(v[i]-v[i+1]));next=fmin(next,t[i]);}
  if(!isfinite(next)||elapsed+next>duration){for(unsigned i=0;i<3;i++)x[i]+=v[i]*(duration-elapsed);return;}
  for(unsigned i=0;i<3;i++)x[i]+=v[i]*next;elapsed+=next;
  for(unsigned i=0;i<2;i++)if(fabs(t[i]-next)<1e-14){unsigned from=cluster[i+1],to=cluster[i];for(unsigned j=0;j<3;j++)if(cluster[j]==from)cluster[j]=to;}
  for(unsigned c=0;c<3;c++){double m=0,p=0;for(unsigned j=0;j<3;j++)if(cluster[j]==c){m+=mass[j];p+=mass[j]*v[j];}if(m)for(unsigned j=0;j<3;j++)if(cluster[j]==c)v[j]=p/m;}
 }
 need(0,"independent reference event budget");
}
static void run_case(unsigned test){
 PsWorld w=world();PsRestPolicy policy={0,0,64,3};PsContactBody physical[3];double masses[]={1,1,1},vel[]={1,0,-1},time[2]={.5005,.5005};
 if(test==1||test==6){masses[1]=2;masses[2]=3;vel[1]=.1;vel[2]=-.5;}
 if(test==2)time[1]+=.00000001;
 if(test==3)time[1]+=.1;
 if(test==4)time[1]+=5e-13;
 if(test==5){vel[0]=1.25;vel[1]=.25;vel[2]=-.75;}
 physical[1]=body(2,masses[1],0,vel[1]);physical[0]=body(1,masses[0],-.25-(vel[0]-vel[1])*time[0],vel[0]);physical[2]=body(3,masses[2],.25+(vel[1]-vel[2])*time[1],vel[2]);
 double initial_p=0,initial_e=0;for(unsigned i=0;i<3;i++){initial_p+=masses[i]*vel[i];initial_e+=.5*masses[i]*vel[i]*vel[i];}
 PsContactBody input[3];for(unsigned i=0;i<3;i++){input[i]=physical[test==6?2-i:i];input[i].sphere.id=10+17*i;}
 double loss=0;unsigned total_events=0,peak_sweeps=0;
 for(unsigned tick=1;tick<=2000;tick++){
  PsContactBody saved[3];memcpy(saved,input,sizeof(saved));PsRestStep out;PsCoulombTrace trace;const char *e=ps_contact_three_step(input,3,&w,&policy,&out,&trace);
  if(e){fprintf(stderr,"case%u tick%u: %s\n",test,tick,e);exit(1);}need(!memcmp(input,saved,sizeof(saved)),"input immutable");need(out.sweeps<=64,"whole-tick budget");if(out.sweeps>peak_sweeps)peak_sweeps=out.sweeps;if(!total_events&&trace.count){double lo=(tick-1)*.001+trace.events[0].time_lo,hi=(tick-1)*.001+trace.events[0].time_hi;need(lo<=.5005+1e-15&&hi>=.5005-1e-15,"first root encloses analytical arrival");}total_events+=trace.count;
  need(trace.max_width<=4e-12,"certified group width");for(unsigned j=0;j<trace.count;j++)need(trace.events[j].time_lo>=0&&trace.events[j].time_hi<=.001&&trace.events[j].time_hi>=trace.events[j].time_lo,"event clock interval");
  double rx[3],rv[3];reference(physical,tick*.001,rx,rv);double momentum=0,energy=0;loss+=out.dissipation;
  for(unsigned i=0;i<3;i++){unsigned j=test==6?2-i:i;near(out.bodies[i].sphere.x[0],rx[j],2e-9,"independent trajectory");near(out.bodies[i].sphere.v[0],rv[j],2e-10,"independent velocity");momentum+=out.bodies[i].sphere.mass*out.bodies[i].sphere.v[0];energy+=ps_coulomb_energy(&out.bodies[i].sphere);input[i]=out.bodies[i];}
  near(momentum,initial_p,2e-10,"momentum");near(energy+loss,initial_e,2e-10,"plastic energy ledger");
 }
 need(total_events>=2&&total_events<=3,"event progression bounded");printf("PASS three case %u: 2000 ticks, %u contact rows, peak sweeps %u\n",test,total_events,peak_sweeps);
}
int main(void){
 for(unsigned test=0;test<7;test++)run_case(test);
 PsWorld w=world();PsRestPolicy policy={0,0,1,3};PsContactBody in[3]={body(1,1,-.2505,1),body(2,1,0,0),body(3,1,.2505,-1)},saved[3];memcpy(saved,in,sizeof(in));PsRestStep out,old;PsCoulombTrace trace,oldtrace;memset(&out,0xa5,sizeof(out));old=out;memset(&trace,0xa5,sizeof(trace));oldtrace=trace;
 const char *e=ps_contact_three_step(in,3,&w,&policy,&out,&trace);need(e&&!strcmp(e,"three_impulse_residual"),"insufficient sweep refusal");need(!memcmp(in,saved,sizeof(in))&&!memcmp(&out,&old,sizeof(out))&&!memcmp(&trace,&oldtrace,sizeof(trace)),"atomic poisoned output/trace");
 policy.sweeps=64;w.gravity[2]=-1;need(ps_contact_three_step(in,3,&w,&policy,&out,&trace)!=NULL,"force refusal");w.gravity[2]=0;in[1].sphere.x[1]=.01;need(ps_contact_three_step(in,3,&w,&policy,&out,&trace)!=NULL,"off-axis refusal");in[1].sphere.x[1]=0;need(ps_contact_three_step(in,2,&w,&policy,&out,&trace)!=NULL,"body count refusal");policy.friction=.1;need(ps_contact_three_step(in,3,&w,&policy,&out,&trace)!=NULL,"law refusal");policy.friction=0;policy.constraint_capacity=2;need(ps_contact_three_step(in,3,&w,&policy,&out,&trace)!=NULL,"capacity refusal");
 policy.constraint_capacity=3;in[0]=body(1,1,-.251,1);in[1]=body(2,1,0,0);in[2]=body(3,1,.8,0);need(ps_contact_three_step(in,3,&w,&policy,&out,&trace)!=NULL,"uncertified horizon refusal");
 policy.constraint_capacity=3;need(!fesetround(FE_UPWARD),"set rounding guard");need(ps_contact_three_step(in,3,&w,&policy,&out,&trace)!=NULL,"rounding refusal");need(!fesetround(FE_TONEAREST),"restore rounding");
 printf("PASS three-body coordinator: %u independent checks; staged refusal atomic\n",checks);return 0;
}
