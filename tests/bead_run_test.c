/* Compare complete accepted clock/history against direct dispatcher runs. */
#include "../src/workbench/bead_run.h"
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"bead test line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static PsWorkbench *make(PsViewer *v,PsBeadRun *r){PsWorkbench *w=calloc(1,sizeof(*w));CHECK(w&&ps_workbench_init(w,v)&&ps_bead_load(w,r));return w;}
static void same(const PsClock *a,const PsClock *b){
 /* Compare semantic state, not ring-buffer storage order or struct padding. */
 CHECK(a->now.ticks==b->now.ticks&&a->now.timebase.domain==b->now.timebase.domain&&a->now.timebase.ticks_per_second==b->now.timebase.ticks_per_second&&a->step.ticks==b->step.ticks&&a->total_steps==b->total_steps&&a->completed_steps==b->completed_steps&&a->running==b->running&&a->count==b->count);
 char *x=malloc(PS_FILE_BYTES),*y=malloc(PS_FILE_BYTES);CHECK(x&&y);PsWriter wx={x,PS_FILE_BYTES,0,1},wy={y,PS_FILE_BYTES,0,1};ps_particles_write(&a->particles,&wx);ps_particles_write(&b->particles,&wy);CHECK(wx.ok&&wy.ok&&wx.used==wy.used&&!memcmp(x,y,wx.used));free(x);free(y);
 for(uint64_t i=a->completed_steps+1-a->count;i<=a->completed_steps;i++){PsObservation x,y;CHECK(ps_clock_observe(a,a->generation,i,&x)&&ps_clock_observe(b,b->generation,i,&y));CHECK(x.index==y.index&&x.time.ticks==y.time.ticks&&x.time.timebase.domain==y.time.timebase.domain&&x.time.timebase.ticks_per_second==y.time.timebase.ticks_per_second&&x.particle_count==y.particle_count&&x.airborne_mass==y.airborne_mass);}
}
int main(int argc,char **argv){
 CHECK(argc==4);
 for(unsigned scenario=0;scenario<3;scenario++){
 PsViewer v={0};PsBeadRun r={0};PsWorkbench *ref=make(&v,&r);CHECK(ps_bead_load_case(ref,&r,scenario));
 if(scenario==2){
  const PsParticle *p=&ref->session->clock.particles.live[0];CHECK(p->v[0]==.001&&p->omega[1]==0&&p->x[0]==0);
  CHECK(ps_bead_step(ref,&r));p=&ref->session->clock.particles.live[0];
  CHECK(fabs(p->v[0]-.001*5/7)<1e-12&&fabs(p->omega[1]-(.001*5/7)/.125)<1e-12);
  CHECK(fabs(p->v[0]-p->radius*p->omega[1])<1e-12&&p->x[0]>0);
 }
 while(ref->session->clock.completed_steps<2000)CHECK(ps_workbench_call(ref,"run","{\"steps\":\"512\"}",1));
 PsSnapshot *frozen=calloc(1,sizeof(*frozen));CHECK(frozen&&!ps_artifact_read(argv[scenario+1],NULL,frozen));same(&frozen->clock,&ref->session->clock);free(frozen);
 for(unsigned lane=0;lane<4;lane++){
  PsViewer view={0};PsBeadRun run={0};PsWorkbench *w=make(&view,&run);CHECK(ps_bead_load_case(w,&run,scenario));if(lane%2)ps_bead_speed(&run);CHECK(ps_bead_start(w,&run));unsigned turns=0;
  while(run.active){uint64_t elapsed=lane==0?1000:lane==1?16000:lane==2?700000:(turns%3==0?333:6667);CHECK(ps_bead_pump(w,&run,elapsed)>=0);CHECK(++turns<20000);
   if(turns==3){CHECK(ps_bead_pause(w,&run));PsClock *before=malloc(sizeof(*before));*before=w->session->clock;CHECK(!ps_bead_pump(w,&run,1000000)&&!memcmp(before,&w->session->clock,sizeof(*before)));free(before);CHECK(ps_bead_step(w,&run));CHECK(ps_bead_start(w,&run));}
  }
  same(&w->session->clock,&ref->session->clock);CHECK(!ps_bead_start(w,&run));CHECK(ps_bead_reset(w,&run)&&!w->session->clock.completed_steps&&!run.failed);
  CHECK(run.scenario==scenario);unsigned speed=run.slow;
  CHECK(ps_bead_start(w,&run));CHECK(ps_bead_load_case(w,&run,(scenario+1)%3));CHECK(!run.active&&!w->session->clock.running&&!w->session->clock.completed_steps&&run.scenario==(scenario+1)%3);
  CHECK(ps_bead_load_case(w,&run,scenario));run.slow=speed;CHECK(ps_bead_reset(w,&run)&&run.slow==speed&&run.scenario==scenario);
  CHECK(ps_bead_load_case(w,&run,0));
  /* Rejected batch keeps the entire accepted state; reset recovers. */
  w->session->clock.world.contact.enabled=3;w->viewer->snapshot->clock=w->session->clock;
  PsClock *before=malloc(sizeof(*before));*before=w->session->clock;CHECK(ps_bead_start(w,&run));CHECK(ps_bead_pump(w,&run,16000)==-1&&!run.active&&run.failed);CHECK(!memcmp(before,&w->session->clock,sizeof(*before)));free(before);CHECK(ps_bead_reset(w,&run)&&ps_bead_start(w,&run));CHECK(ps_bead_pump(w,&run,1000)==1);
  ps_workbench_close(w);ps_viewer_close(&view);free(w);
 }
 ps_workbench_close(ref);ps_viewer_close(&v);free(ref);}
 puts("PASS bead controller: exact complete physical clock/history for all three frozen references across four pacing/partition schedules, slow speed and case switching; pause, step, completion, reset, atomic refusal and recovery");return 0;
}
