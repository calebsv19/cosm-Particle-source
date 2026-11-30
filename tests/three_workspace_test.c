#define _POSIX_C_SOURCE 200809L
#include "../src/viewer/attachment.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#define NEED(x) do{if(!(x)){fprintf(stderr,"three workspace line%d: %s | %s\n",__LINE__,#x,a->workbench->notice);exit(1);}}while(0)
static void same(PsAttachment *a,const PsParticles *x,const PsParticles *y){char *p=malloc(PS_FILE_BYTES),*q=malloc(PS_FILE_BYTES);NEED(p&&q);PsWriter wp={p,PS_FILE_BYTES,0,1},wq={q,PS_FILE_BYTES,0,1};ps_particles_write(x,&wp);ps_particles_write(y,&wq);NEED(wp.ok&&wq.ok&&wp.used==wq.used&&!memcmp(p,q,wp.used));free(p);free(q);}
int main(int argc,char **argv){
 PsAttachment *a=calloc(1,sizeof(*a));NEED(a&&argc==2);a->workbench=calloc(1,sizeof(*a->workbench));NEED(a->workbench&&ps_workbench_init(a->workbench,&a->viewer)&&ps_form_ui_init(a)&&ps_workbench_apply(a->workbench,0));a->workspace_mode=1;ps_workspace_init(a);NEED(ps_attachment_layout(a,1440,900));
 PsWorkbench *w=a->workbench;PsWorkspace *u=&a->workspace;NEED(u->count==74&&ps_library_open(a,69,0)&&w->session->clock.world.contact.enabled==5);strcpy(u->search,"three-sphere plastic");unsigned found[70];NEED(ps_library_matches(u,found,70)==1&&found[0]==69);u->search[0]=0;
 PsParticles *reference=malloc(sizeof(*reference));NEED(reference);NEED(ps_workbench_call(w,"run","{\"steps\":\"1000\"}",1)&&ps_workbench_call(w,"run","{\"steps\":\"1000\"}",1));*reference=w->session->clock.particles;
 for(unsigned lane=0;lane<4;lane++){
  NEED(ps_library_open(a,69,0));u->speed=lane%3;ps_workspace_action(a,51);NEED(u->active&&u->recording);unsigned n=0;while(u->active){NEED(ps_workspace_pump(a,lane==3?(n%2?333:7667):lane==0?1000:16000)>=0);NEED(++n<30000);}NEED(!u->failed&&u->recording->count==2001&&u->recording->status==PS_RECORD_COMPLETE);same(a,reference,&w->session->clock.particles);
  const PsRecording *r=u->recording;for(unsigned step=0;step<2001;step++)for(unsigned i=0;i<3;i++){
   double t=step*.001,initial=((double)i-1)*.7505,v=1-(double)i;double expected=initial+v*fmin(t,.5005);NEED(fabs(r->frames[step].bodies[i].x[0]-expected)<2e-9);NEED(fabs(r->frames[step].bodies[i].v[0]-(t<.5005?v:0))<1e-10);NEED(r->frames[step].ticks==step&&r->frames[step].step==step);
  }
  PsSession *held=malloc(sizeof(*held));NEED(held);*held=*w->session;uint64_t next=w->next_id;ps_workspace_action(a,53);for(unsigned step=0;step<2001;step++)NEED(ps_workspace_seek(a,step));ps_workspace_action(a,3);ps_workspace_action(a,1);while(u->active)NEED(ps_workspace_pump(a,16000)>=0);NEED(!memcmp(held,w->session,sizeof(*held))&&next==w->next_id);free(held);ps_workspace_action(a,54);
 }
 NEED(ps_library_open(a,69,0));NEED(ps_workbench_call(w,"run","{\"steps\":\"501\"}",1));char path[PS_PATH_BYTES];snprintf(path,sizeof(path),"%s/three-checkpoint.psa",argv[1]);strcpy(w->path,path);NEED(ps_workbench_call(w,"pause","{}",1));NEED(ps_workbench_file(w,"checkpoint_save"));NEED(ps_workbench_call(w,"reset","{}",1)&&ps_workbench_open(w,path)&&!w->session->replay&&w->session->clock.completed_steps==501);NEED(ps_workbench_call(w,"run","{\"steps\":\"1000\"}",1)&&ps_workbench_call(w,"run","{\"steps\":\"499\"}",1));same(a,reference,&w->session->clock.particles);
 snprintf(w->path,sizeof(w->path),"%s/three-result.psa",argv[1]);NEED(ps_workbench_file(w,"result_export")&&ps_workbench_open(w,w->path)&&w->session->replay);same(a,reference,&w->session->clock.particles);
 NEED(ps_library_open(a,69,0));w->draft->physical.world.contact.sweeps=1;ps_workbench_fields(w);w->draft_dirty=1;NEED(ps_workbench_apply(w,0));NEED(ps_workbench_call(w,"run","{\"steps\":\"500\"}",1));PsParticles *accepted=malloc(sizeof(*accepted));NEED(accepted);*accepted=w->session->clock.particles;NEED(!ps_workbench_call(w,"run","{\"steps\":\"1\"}",1)&&w->session->clock.completed_steps==500);same(a,accepted,&w->session->clock.particles);NEED(ps_library_open(a,69,0));
 ps_recording_free(u->recording);free(accepted);free(reference);ps_workbench_close(w);free(w);ps_viewer_close(&a->viewer);free(a);puts("PASS three workspace: 4 pacing schedules, 24012 analytical poses, full replay isolation, v10 checkpoint/result, tick refusal and recovery");return 0;
}
