#define _POSIX_C_SOURCE 200809L
#include "../src/viewer/attachment.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"basic usability %d: %s | %s\n",__LINE__,#x,a->workbench->notice);return 1;}}while(0)
int main(int argc,char **argv){
 PsAttachment *a=calloc(1,sizeof(*a));CHECK(a&&argc==5);a->workbench=calloc(1,sizeof(*a->workbench));CHECK(a->workbench&&ps_workbench_init(a->workbench,&a->viewer)&&ps_form_ui_init(a)&&ps_workbench_apply(a->workbench,0));
 const char *vars[]={"PARTICLE_SIM_FRICTIONAL_CORPUS_ROOT","PARTICLE_SIM_DYNAMIC_CORPUS_ROOT","PARTICLE_SIM_CORPUS_ROOT","PARTICLE_SIM_RECORDING_ROOT"};for(unsigned i=0;i<4;i++)setenv(vars[i],argv[i+1],1);
 a->workspace_mode=1;ps_workspace_init(a);CHECK(ps_attachment_layout(a,1440,900));PsWorkspace *u=&a->workspace;unsigned indices[74];CHECK(u->count==74&&ps_library_matches(u,indices,74)==9&&indices[0]==64);
 ps_workspace_action(a,1065);CHECK(u->selected==65&&u->story==2&&!u->follow&&!u->active);double target=a->viewer.camera.target.z,xy[2];ps_viewer_project(&a->viewer,a->viewer.snapshot->clock.particles.live[0].x,a->canvas.width,a->canvas.height,xy);double first_y=xy[1];
 ps_workspace_action(a,1);CHECK(u->active&&u->record_current);for(unsigned i=0;i<64;i++)CHECK(ps_workspace_pump(a,16000)>=0);CHECK(a->workbench->session->clock.completed_steps>90);ps_workspace_follow(a);CHECK(a->viewer.camera.target.z==target);ps_viewer_project(&a->viewer,a->viewer.snapshot->clock.particles.live[0].x,a->canvas.width,a->canvas.height,xy);CHECK(fabs(xy[1]-first_y)>100);
 ps_workspace_action(a,1066);CHECK(u->selected==66&&!u->active&&!a->workbench->session->clock.completed_steps&&u->story==3);double floor[3]={0,0,0};ps_viewer_project(&a->viewer,floor,a->canvas.width,a->canvas.height,xy);CHECK(xy[1]>0&&xy[1]<a->canvas.height);
 strcpy(a->workbench->fields[9],"invalid");a->workbench->draft_dirty=1;uint64_t rev=a->workbench->session->revision;ps_workspace_action(a,1067);CHECK(u->pending_open==67&&u->selected==66&&a->workbench->session->revision==rev);ps_workspace_action(a,60);CHECK(a->workbench->draft_dirty&&u->selected==66);ps_workspace_action(a,62);CHECK(u->pending_open<0&&a->workbench->draft_dirty);ps_workspace_action(a,1067);ps_workspace_action(a,61);CHECK(u->selected==67&&!a->workbench->draft_dirty&&u->story==4);
 for(unsigned i=64;i<69;i++){
  CHECK(ps_library_open(a,i,0));ps_workspace_action(a,1);unsigned turn=0;while(u->active){CHECK(ps_workspace_pump(a,16000)>=0);CHECK(++turn<5000);}CHECK(!u->failed&&u->recording&&u->record_current&&u->recording->status==PS_RECORD_COMPLETE);
  PsClock *c=&a->workbench->session->clock;CHECK(c->completed_steps==c->total_steps);if(i==65)CHECK(!c->particles.count&&c->particles.escaped_count==1);if(i==66||i==67)CHECK(c->particles.live[0].deposited);if(i==68)CHECK(c->particles.live[0].x[0]>-.493&&c->particles.live[0].x[0]<-.492);
  ps_workspace_state_text(a);CHECK(strstr(u->detail,i==64?"CLOCK INSTRUMENT":i==65?"escaped":"SPHERE"));uint64_t ticks=c->now.ticks;ps_workspace_action(a,1);CHECK(u->record_view&&u->active&&c->now.ticks==ticks);ps_workspace_action(a,1);CHECK(ps_workspace_seek(a,0)&&u->record_view);CHECK(ps_workspace_sample(a)==0&&c->now.ticks==ticks);ps_workspace_action(a,54);CHECK(!u->record_view&&c->now.ticks==ticks);
 }
 CHECK(ps_library_open(a,28,0));ps_workspace_action(a,1);CHECK(!u->record_current);ps_workspace_action(a,1);
 CHECK(ps_library_open(a,0,0));CHECK(ps_workspace_speed(a)==.001);CHECK(ps_library_open(a,13,1));uint64_t first,last;ps_workspace_history(a,&first,&last);CHECK(first>0&&a->viewer.sample==first&&strstr(a->workbench->notice,"Partial"));
 u->filter=3;CHECK(ps_library_matches(u,indices,74)==4);for(unsigned i=70;i<74;i++){ps_workspace_action(a,1000+i);CHECK(u->record_view&&u->selected==i&&u->recording->status==PS_RECORD_COMPLETE);}
 ps_recording_free(u->recording);ps_workbench_close(a->workbench);free(a->workbench);ps_viewer_close(&a->viewer);free(a);puts("PASS basic usability: direct switching during play, edit resolution, fixed gravity motion, visible floor, all 5 basic templates, exact complete capture/seek, micro-event Watch pacing, partial references and 4 named recordings");return 0;
}
