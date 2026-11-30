#define _POSIX_C_SOURCE 200809L
#include "../src/viewer/attachment.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"workspace line %d: %s | %s\n",__LINE__,#x,a->workbench->notice);exit(1);}}while(0)
static void physical(PsAttachment *a,const PsClock *x,const PsClock *y){
 CHECK(x->now.ticks==y->now.ticks&&x->completed_steps==y->completed_steps&&x->count==y->count);
 char *p=malloc(PS_FILE_BYTES),*q=malloc(PS_FILE_BYTES);CHECK(p&&q);PsWriter wp={p,PS_FILE_BYTES,0,1},wq={q,PS_FILE_BYTES,0,1};ps_particles_write(&x->particles,&wp);ps_particles_write(&y->particles,&wq);CHECK(wp.ok&&wq.ok&&wp.used==wq.used&&!memcmp(p,q,wp.used));free(p);free(q);
}
int main(int argc,char **argv){
 PsAttachment *a=calloc(1,sizeof(*a));CHECK(a&&argc==4);a->workbench=calloc(1,sizeof(*a->workbench));CHECK(a->workbench&&ps_workbench_init(a->workbench,&a->viewer)&&ps_form_ui_init(a)&&ps_workbench_apply(a->workbench,0));
 setenv("PARTICLE_SIM_FRICTIONAL_CORPUS_ROOT",argv[1],1);setenv("PARTICLE_SIM_DYNAMIC_CORPUS_ROOT",argv[2],1);setenv("PARTICLE_SIM_CORPUS_ROOT",argv[3],1);
 a->workspace_mode=1;ps_workspace_init(a);CHECK(ps_attachment_layout(a,1440,900));PsWorkspace *u=&a->workspace;CHECK(u->count==74);
 unsigned matches[74];CHECK(ps_library_matches(u,matches,74)==9);u->filter=4;CHECK(ps_library_matches(u,matches,74)==74);u->filter=1;strcpy(u->search,"BOUNCE");CHECK(ps_library_matches(u,matches,70)==1&&matches[0]==13);u->search[0]=0;u->filter=5;CHECK(ps_library_matches(u,matches,70)==5);u->filter=4;
 ps_workspace_action(a,7);CHECK(a->form.show_draft);ps_workspace_action(a,9);CHECK(u->files&&!a->form.show_draft);ps_workspace_action(a,9);CHECK(!u->files&&a->form.show_draft);ps_workspace_action(a,6);
 CHECK(ps_library_open(a,14,0));u->speed=2;ps_workspace_action(a,1);CHECK(ps_workspace_pump(a,16000)>0&&a->workbench->session->clock.completed_steps==64);ps_workspace_action(a,1);ps_workspace_action(a,3);
 unsigned results=0;
 for(unsigned i=0;i<70;i++){
  CHECK(ps_library_open(a,i,0));CHECK(a->workbench->session->clock.completed_steps==0&&!u->active&&!a->workbench->draft_dirty);
  if(u->items[i].result){CHECK(ps_library_open(a,i,1)&&a->workbench->session->replay);results++;}
 }
 CHECK(results==59);
 for(unsigned lane=0;lane<4;lane++)for(unsigned i=0;i<3;i++){
  unsigned index=i==0?11:i==1?13:14;CHECK(ps_library_open(a,index,1));PsClock *frozen=malloc(sizeof(*frozen));CHECK(frozen);*frozen=a->workbench->session->clock;
  CHECK(ps_library_open(a,index,0));u->speed=lane%3;ps_workspace_action(a,1);CHECK(u->active);unsigned turn=0;
  while(u->active){CHECK(ps_workspace_pump(a,lane==0?1000:lane==1?16000:lane==2?900000:(turn%2?333:7667))>=0);CHECK(++turn<40000);
   if(turn==3){ps_workspace_action(a,1);CHECK(!u->active);uint64_t at=a->workbench->session->clock.completed_steps;CHECK(!ps_workspace_pump(a,16000)&&at==a->workbench->session->clock.completed_steps);ps_workspace_action(a,2);ps_workspace_action(a,1);}
  }
  physical(a,&a->workbench->session->clock,frozen);free(frozen);CHECK(ps_library_open(a,index,1));ps_workspace_action(a,3);uint64_t first=a->viewer.sample;ps_workspace_action(a,1);while(u->active)CHECK(ps_workspace_pump(a,16000)>=0);CHECK(first>0&&a->viewer.sample==2000);
 }
 CHECK(ps_library_open(a,65,0));CHECK(a->workbench->session->clock.now.timebase.ticks_per_second==100);ps_workspace_action(a,1);for(unsigned n=0;u->active;n++){CHECK(n<10000);CHECK(ps_workspace_pump(a,16000)>=0);}CHECK(a->workbench->session->clock.completed_steps==500);
 CHECK(ps_library_open(a,13,0));strcpy(a->workbench->fields[25],"invalid");a->workbench->draft_dirty=1;uint64_t rev=a->workbench->session->revision;CHECK(!ps_library_open(a,14,0));ps_workspace_action(a,15);CHECK(a->workbench->session->revision==rev&&a->workbench->draft_dirty);ps_workspace_action(a,16);CHECK(!a->workbench->draft_dirty&&ps_library_open(a,14,0));
 CHECK(ps_library_open(a,18,0));ps_workspace_action(a,1);for(unsigned n=0;u->active;n++){CHECK(n<10000);ps_workspace_pump(a,16000);}CHECK(u->failed);ps_workspace_action(a,3);CHECK(!u->failed&&!a->workbench->session->clock.completed_steps);
 CHECK(ps_library_open(a,11,0));CHECK(a->viewer.camera.scale_px_per_world_unit>100);for(unsigned i=0;i<2;i++){double xy[2];ps_viewer_project(&a->viewer,a->workbench->session->clock.particles.live[i].x,a->canvas.width,a->canvas.height,xy);CHECK(xy[0]>0&&xy[0]<a->canvas.width&&xy[1]>0&&xy[1]<a->canvas.height);}
 ps_workbench_close(a->workbench);free(a->workbench);ps_viewer_close(&a->viewer);free(a);puts("PASS workspace: 70 initial states, 59 results, search/refusal filters, 12 pacing/reference comparisons, result playback, variable timestep, edits/refusal recovery and physical camera framing");return 0;
}
