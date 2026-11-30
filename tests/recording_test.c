#define _POSIX_C_SOURCE 200809L
#include "../src/viewer/attachment.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <unistd.h>
#include <fcntl.h>
#define CHECK(x) do{if(!(x)){fprintf(stderr,"recording line %d: %s\n",__LINE__,#x);exit(1);}}while(0)
static void body_equal(const PsParticle *a,const PsParticle *b){
 CHECK(a->id==b->id&&a->material==b->material&&a->deposited==b->deposited&&a->collector_id==b->collector_id&&a->rotational==b->rotational);
 CHECK(!memcmp(&a->mass,&b->mass,sizeof(double))&&!memcmp(&a->radius,&b->radius,sizeof(double)));
 CHECK(!memcmp(a->x,b->x,sizeof(a->x))&&!memcmp(a->v,b->v,sizeof(a->v))&&!memcmp(a->omega,b->omega,sizeof(a->omega))&&!memcmp(a->orientation,b->orientation,sizeof(a->orientation)));
}
static PsAttachment *make(void){
 PsAttachment *a=calloc(1,sizeof(*a));CHECK(a);a->workbench=calloc(1,sizeof(*a->workbench));CHECK(a->workbench&&ps_workbench_init(a->workbench,&a->viewer)&&ps_form_ui_init(a)&&ps_workbench_apply(a->workbench,0));a->workspace_mode=1;ps_workspace_init(a);CHECK(ps_attachment_layout(a,1440,900));return a;
}
static void close_app(PsAttachment *a){ps_recording_free(a->workspace.recording);ps_workbench_close(a->workbench);free(a->workbench);ps_viewer_close(&a->viewer);free(a);}
static void recordings_equal(const PsRecording *a,const PsRecording *b){
 CHECK(a->count==b->count&&a->status==b->status&&a->domain==b->domain&&a->rate==b->rate&&a->step_ticks==b->step_ticks&&a->total_steps==b->total_steps&&a->generation==b->generation&&a->first_revision==b->first_revision&&a->last_revision==b->last_revision);
 CHECK(!strcmp(a->name,b->name)&&!strcmp(a->engine,b->engine)&&!strcmp(a->scenario,b->scenario)&&!strcmp(a->instance,b->instance));
 for(unsigned i=0;i<a->count;i++){CHECK(a->frames[i].step==b->frames[i].step&&a->frames[i].ticks==b->frames[i].ticks&&a->frames[i].count==b->frames[i].count);for(unsigned j=0;j<a->frames[i].count;j++)body_equal(&a->frames[i].bodies[j],&b->frames[i].bodies[j]);}
}
static void physical_equal(const PsParticles *a,const PsParticles *b){
 char *x=malloc(PS_FILE_BYTES),*y=malloc(PS_FILE_BYTES);CHECK(x&&y);PsWriter wx={x,PS_FILE_BYTES,0,1},wy={y,PS_FILE_BYTES,0,1};ps_particles_write(a,&wx);ps_particles_write(b,&wy);CHECK(wx.ok&&wy.ok&&wx.used==wy.used&&!memcmp(x,y,wx.used));free(x);free(y);
}
static void run(PsAttachment *a,unsigned lane){
 unsigned turns=0;while(a->workspace.active){uint64_t us=lane==0?16000:lane==1?1000:lane==2?700000:(turns%2?333:7667);CHECK(ps_workspace_pump(a,us)>=0);CHECK(++turns<100000);
  if(turns==7){ps_workspace_action(a,1);CHECK(!a->workspace.active);uint64_t at=a->workbench->session->clock.completed_steps;CHECK(!ps_workspace_pump(a,1000000)&&at==a->workbench->session->clock.completed_steps);ps_workspace_action(a,2);ps_workspace_action(a,1);}
 }
}
static void raw(const char *path,const char *bytes,size_t length){FILE *f=fopen(path,"wx");CHECK(f&&fwrite(bytes,1,length,f)==length&&!fclose(f));}
static void mutate(const char *valid,const char *bad,const char *from,const char *to){
 char *data=NULL;size_t n;CHECK(!ps_file_read(valid,&data,&n));char *payload=strstr(data,"\n\n");CHECK(payload);payload+=2;char *at=strstr(payload,from);CHECK(at);size_t before=(size_t)(at-payload),tail=strlen(at+strlen(from)),size=before+strlen(to)+tail;char *changed=malloc(size+1);CHECK(changed);memcpy(changed,payload,before);memcpy(changed+before,to,strlen(to));memcpy(changed+before+strlen(to),at+strlen(from),tail+1);char hash[65],header[256];CHECK(ps_digest(changed,size,hash));int hn=snprintf(header,sizeof(header),"particle_sim_recording_v1\npayload %zu\nsha256 %s\n\n",size,hash);FILE *f=fopen(bad,"wx");CHECK(f&&fwrite(header,1,(size_t)hn,f)==(size_t)hn&&fwrite(changed,1,size,f)==size&&!fclose(f));free(changed);free(data);
}
int main(int argc,char **argv){
 CHECK(argc==5);setenv("PARTICLE_SIM_FRICTIONAL_CORPUS_ROOT",argv[1],1);setenv("PARTICLE_SIM_DYNAMIC_CORPUS_ROOT",argv[2],1);setenv("PARTICLE_SIM_CORPUS_ROOT",argv[3],1);const char *out=argv[4];unsigned indices[]={11,13,14};
 unsigned compared=0;
 for(unsigned case_id=0;case_id<3;case_id++)for(unsigned lane=0;lane<4;lane++){
  PsAttachment *a=make(),*reference=make();CHECK(ps_library_open(a,indices[case_id],0)&&ps_library_open(reference,indices[case_id],0));a->workspace.speed=lane%3;ps_workspace_action(a,50);ps_workspace_action(a,51);CHECK(a->workspace.active&&a->workspace.recording);run(a,lane);
  PsRecording *r=a->workspace.recording;CHECK(r->status==PS_RECORD_COMPLETE&&r->count==2001&&!ps_recording_validate(r));CHECK(a->workbench->session->clock.particles.tracks[0].count==256);
  for(unsigned frame=0;frame<r->count;frame++){
   const PsClock *c=&reference->workbench->session->clock;CHECK(r->frames[frame].step==c->completed_steps&&r->frames[frame].ticks==c->now.ticks&&r->frames[frame].count==c->particles.count);
   for(unsigned body=0;body<c->particles.count;body++)body_equal(&r->frames[frame].bodies[body],&c->particles.live[body]);compared++;
   if(frame+1<r->count)CHECK(ps_workbench_call(reference->workbench,"step","{\"steps\":\"1\"}",1));
  }
  const char *names[]={"arrival_on_supported","bounce_settle","supported_rolling"};char path[PS_PATH_BYTES];snprintf(path,sizeof(path),"%s/%s-result.psa",argv[1],names[case_id]);PsSnapshot *frozen=calloc(1,sizeof(*frozen));CHECK(frozen&&!ps_artifact_read(path,NULL,frozen));physical_equal(&a->workbench->session->clock.particles,&frozen->clock.particles);free(frozen);
  if(case_id==2)CHECK(r->frames[2000].bodies[0].v[0]>0&&fabs(r->frames[2000].bodies[0].v[0]-.125*r->frames[2000].bodies[0].omega[1])<1e-12);
  snprintf(path,sizeof(path),"%s/case-%u-lane-%u.psr",out,case_id,lane);CHECK(!ps_recording_save(r,path));CHECK(ps_recording_save(r,path));PsRecording *loaded=NULL;CHECK(!ps_recording_open(path,&loaded));recordings_equal(r,loaded);ps_recording_free(loaded);
  char live_path[PS_PATH_BYTES];strcpy(live_path,a->workbench->path);ps_workspace_action(a,50);CHECK(a->form.active==-1);snprintf(a->workspace.record_path,sizeof(a->workspace.record_path),"%s/ui-%u-%u.psr",out,case_id,lane);CHECK(!ps_recording_save(a->workspace.recording,a->workspace.record_path));CHECK(!strcmp(live_path,a->workbench->path));CHECK(!ps_workspace_open_recording(a,a->workspace.record_path));CHECK(a->workspace.record_view&&!strcmp(live_path,a->workbench->path));r=a->workspace.recording;ps_workspace_action(a,54);
  ps_workspace_action(a,53);CHECK(a->workspace.record_view);PsSession *held=malloc(sizeof(*held));CHECK(held);*held=*a->workbench->session;unsigned long long next=a->workbench->next_id;
  uint64_t first,last;ps_workspace_history(a,&first,&last);CHECK(first==0&&last==2000);
  for(unsigned frame=0;frame<=2000;frame+=13){CHECK(ps_workspace_seek(a,frame));const PsRecordFrame *shown=ps_workspace_record_frame(a);CHECK(shown&&shown->step==frame);for(unsigned j=0;j<shown->count;j++)body_equal(ps_workspace_display_body(a,j),&r->frames[frame].bodies[j]);}
  unsigned previous=a->workspace.record_cursor;CHECK(!ps_workspace_seek(a,2001)&&a->workspace.record_cursor==previous);
  ps_workspace_action(a,3);a->workspace.speed=lane%3;ps_workspace_action(a,1);unsigned turns=0;while(a->workspace.active){CHECK(ps_workspace_pump(a,16000)>-1);CHECK(++turns<20000);}CHECK(a->workspace.record_cursor==2000);ps_workspace_action(a,3);ps_workspace_action(a,2);CHECK(a->workspace.record_cursor==1);ps_workspace_action(a,14);ps_workspace_action(a,11);CHECK(a->workspace.record_cursor==1999);
  CHECK(!memcmp(held,a->workbench->session,sizeof(*held))&&a->workbench->next_id==next);free(held);ps_workspace_action(a,54);CHECK(!a->workspace.record_view&&a->workbench->session->clock.completed_steps==2000);ps_workspace_action(a,3);CHECK(a->workspace.recording==r&&r->status==PS_RECORD_COMPLETE&&r->count==2001);close_app(reference);close_app(a);
 }
 /* Invalid imports preserve the complete live owner and the existing recording/cursor. */
 PsAttachment *a=make();CHECK(ps_library_open(a,13,0));ps_workspace_action(a,51);for(unsigned i=0;i<4;i++)CHECK(ps_workspace_pump(a,16000)>=0);ps_workspace_action(a,52);CHECK(a->workspace.recording->status==PS_RECORD_STOPPED);
 char valid[PS_PATH_BYTES];snprintf(valid,sizeof(valid),"%s/case-0-lane-0.psr",out);CHECK(!ps_workspace_open_recording(a,valid));ps_workspace_action(a,54);ps_workspace_action(a,1);CHECK(a->workspace.active);PsSession *before=malloc(sizeof(*before));CHECK(before);*before=*a->workbench->session;PsRecording *record=a->workspace.recording;unsigned cursor=a->workspace.record_cursor;
 const char *from[]={"right_handed_z_up_meters","timebase 1 1000","frames 2001","frame 1 1 2","status 2","frame 0 0 2","plane 1 0x0p+0 0x0p+0 0x1p+0 0x0p+0"};const char *to[]={"left_handed_z_up_meters","timebase 1 0","frames 4098","frame 2 2 2","status 3","frame 0 0 9","plane 1 0x0p+0 0x0p+0 0x1p+0 0x1p+1023"};
 for(unsigned i=0;i<7;i++){char bad[PS_PATH_BYTES];snprintf(bad,sizeof(bad),"%s/invalid-%u.psr",out,i);mutate(valid,bad,from[i],to[i]);CHECK(ps_workspace_open_recording(a,bad));CHECK(!memcmp(before,a->workbench->session,sizeof(*before))&&a->workspace.recording==record&&a->workspace.record_cursor==cursor&&a->workspace.active);}
 char *data=NULL;size_t size;CHECK(!ps_file_read(valid,&data,&size));for(unsigned i=0;i<3;i++){char bad[PS_PATH_BYTES];snprintf(bad,sizeof(bad),"%s/broken-%u.psr",out,i);if(i==0)raw(bad,data,size/2);else{char *copy=malloc(size);CHECK(copy);memcpy(copy,data,size);if(i==1)copy[size-4]^=1;else copy[23]='2';raw(bad,copy,size);free(copy);}CHECK(ps_workspace_open_recording(a,bad)&&!memcmp(before,a->workbench->session,sizeof(*before))&&a->workspace.recording==record);}free(data);
 char too_large[PS_PATH_BYTES];snprintf(too_large,sizeof(too_large),"%s/too-large.psr",out);int fd=open(too_large,O_CREAT|O_EXCL|O_WRONLY,0600);CHECK(fd>=0&&!ftruncate(fd,PS_RECORD_FILE_BYTES+1)&&!close(fd));CHECK(ps_workspace_open_recording(a,too_large)&&!memcmp(before,a->workbench->session,sizeof(*before))&&a->workspace.recording==record);free(before);
 ps_workspace_action(a,1);CHECK(!a->workspace.active);CHECK(!ps_workspace_open_recording(a,valid));CHECK(a->workspace.record_view);ps_workspace_action(a,54);ps_workspace_action(a,3);ps_workspace_action(a,51);CHECK(a->workspace.recording->count==1);ps_workspace_action(a,1);ps_workspace_action(a,2);CHECK(a->workspace.recording->count==2);ps_workspace_action(a,3);CHECK(a->workspace.recording->status==PS_RECORD_STOPPED&&a->workspace.recording->count==2);close_app(a);
 /* Clock-only budget fixture: exhaust capture while live simulation continues. */
 a=make();CHECK(ps_library_open(a,64,0));strcpy(a->workbench->fields[4],"5000");a->workbench->draft_dirty=1;ps_workspace_action(a,15);CHECK(!a->workbench->draft_dirty);a->workspace.speed=2;ps_workspace_action(a,51);while(a->workspace.active)CHECK(ps_workspace_pump(a,16000)>=0);CHECK(a->workbench->session->clock.completed_steps==5000&&a->workspace.recording->status==PS_RECORD_EXHAUSTED&&a->workspace.recording->count==4097&&!ps_recording_validate(a->workspace.recording));char budget[PS_PATH_BYTES];snprintf(budget,sizeof(budget),"%s/budget.psr",out);CHECK(!ps_recording_save(a->workspace.recording,budget));PsRecording *restored=NULL;CHECK(!ps_recording_open(budget,&restored));recordings_equal(a->workspace.recording,restored);ps_recording_free(restored);
 /* Codec ceiling fixture: all 4097 frames with 8 bodies, signed zero and subnormal values. */
 PsRecording *ceiling=a->workspace.recording;ceiling->total_steps=4096;ceiling->status=PS_RECORD_COMPLETE;
 for(unsigned i=0;i<ceiling->count;i++){PsRecordFrame *f=&ceiling->frames[i];f->count=8;for(unsigned j=0;j<8;j++){PsParticle *b=&f->bodies[j];*b=(PsParticle){.id=j+1,.material=1,.mass=1,.radius=.125,.rotational=1,.orientation={1,0,0,0}};b->x[0]=i*.001+j;b->v[0]=-0.;b->v[1]=nextafter(0.,1.);}}
 CHECK(!ps_recording_validate(ceiling));snprintf(budget,sizeof(budget),"%s/ceiling.psr",out);CHECK(!ps_recording_save(ceiling,budget));CHECK(!ps_recording_open(budget,&restored));recordings_equal(ceiling,restored);ps_recording_free(restored);
 ps_workspace_action(a,3);a->workbench->session->clock.particles.count=9;PsRecording *unchanged=ceiling;CHECK(ps_recording_begin(a->workbench->session,&unchanged)&&unchanged==ceiling);a->workbench->session->clock.particles.count=0;close_app(a);
 printf("PASS recording: %u exact frame/live/direct comparisons; three frozen final references; 12 pacing schedules; complete interval replay isolation; lossless save/reopen; ten corrupt/incompatible refusals; partial/reset recovery and 4097-state exhaustion; frame storage %zu bytes\n",compared,sizeof(PsRecordFrame)*PS_RECORD_FRAMES);return 0;
}
