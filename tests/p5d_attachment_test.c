/* Qualification of the real routed shared controls and existing native dispatcher. */
#include "../src/viewer/attachment.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned checks;
#define CHECK(x) do{checks++;if(!(x)){fprintf(stderr,"P5d check %u line %d: %s\n",checks,__LINE__,#x);exit(1);}}while(0)
/* Artifact decode normalizes history rings; compare every serialized physical/history field. */
static int equal_particles(const PsParticles *x,const PsParticles *y){
 char *a=malloc(PS_FILE_BYTES),*b=malloc(PS_FILE_BYTES);CHECK(a&&b);PsWriter wa={a,PS_FILE_BYTES,0,1},wb={b,PS_FILE_BYTES,0,1};ps_particles_write(x,&wa);ps_particles_write(y,&wb);int same=wa.ok&&wb.ok&&wa.used==wb.used&&!memcmp(a,b,wa.used);free(a);free(b);return same;
}
static void click(PsAttachment *a,unsigned i){CHECK(ps_attachment_layout(a,1240,900));SDL_Event e={0};e.type=SDL_MOUSEBUTTONDOWN;e.button.button=SDL_BUTTON_LEFT;e.button.x=(int)a->buttons[i].bounds.x+12;e.button.y=(int)a->buttons[i].bounds.y+12;ps_attachment_event(a,&e);e.type=SDL_MOUSEBUTTONUP;ps_attachment_event(a,&e);}
static void finish(PsWorkbench *w){strcpy(w->fields[5],"512");while(w->session->clock.completed_steps<w->session->clock.total_steps)CHECK(ps_workbench_control(w,"run"));}
int main(int argc,char **argv){
 CHECK(argc==3);PsAttachment *a=calloc(1,sizeof(*a));PsWorkbench *w=calloc(1,sizeof(*w));PsSession *saved=malloc(sizeof(*saved));PsSnapshot *expected=calloc(1,sizeof(*expected));CHECK(a&&w&&saved&&expected&&ps_workbench_init(w,&a->viewer));a->workbench=w;CHECK(ps_form_ui_init(a)&&ps_workbench_corpus_root(w,argv[1]));
 for(unsigned i=0;i<PS_CORPUS_CASES-1;i++){
  CHECK(w->example==i);click(a,24);CHECK(!strncmp(w->notice,"Accepted",8)&&!w->session->clock.completed_steps&&!w->session->replay&&!w->draft_dirty);CHECK(w->session->clock.world.contact.enabled);
  *saved=*w->session;click(a,23);click(a,22);CHECK(!memcmp(saved,w->session,sizeof(*saved))&&w->example==i);
  strcpy(w->fields[5],"13");click(a,11);CHECK(w->session->clock.completed_steps==13&&w->session->clock.running);*saved=*w->session;click(a,24);CHECK(!memcmp(saved,w->session,sizeof(*saved)));click(a,12);CHECK(!w->session->clock.running);
  char checkpoint[PS_PATH_BYTES],result[PS_PATH_BYTES];CHECK(snprintf(checkpoint,sizeof(checkpoint),"%s/case-%u-checkpoint.psa",argv[2],i)<(int)sizeof(checkpoint));strcpy(w->path,checkpoint);click(a,18);CHECK(!strncmp(w->notice,"Accepted",8));finish(w);
  const PsCorpusEntry *entry=ps_workbench_corpus_entry(i);CHECK(snprintf(result,sizeof(result),"%s/%s-result.psa",argv[1],entry->name)<(int)sizeof(result));CHECK(!ps_artifact_read(result,NULL,expected));CHECK(equal_particles(&expected->clock.particles,&w->session->clock.particles));CHECK(expected->clock.now.ticks==w->session->clock.now.ticks);
  CHECK(ps_workbench_open(w,checkpoint));finish(w);CHECK(equal_particles(&expected->clock.particles,&w->session->clock.particles));
  char exported[PS_PATH_BYTES];CHECK(snprintf(exported,sizeof(exported),"%s/case-%u-result.psa",argv[2],i)<(int)sizeof(exported));strcpy(w->path,exported);click(a,19);CHECK(!strncmp(w->notice,"Accepted",8));
  click(a,25);CHECK(w->session->replay&&!a->form.show_draft);*saved=*w->session;click(a,10);click(a,11);click(a,13);CHECK(!memcmp(saved,w->session,sizeof(*saved)));
  a->viewer.selected=w->session->clock.particles.live[0].id;CHECK(ps_viewer_summary(&a->viewer,a->summary,sizeof(a->summary)));CHECK(strstr(a->summary,"spin rad/s")&&strstr(a->summary,"Integration defect"));CHECK(!memcmp(&a->viewer.snapshot->clock,&w->session->clock,sizeof(PsClock)));
  click(a,24);strcpy(w->fields[5],"1");click(a,10);CHECK(w->session->clock.completed_steps==1);click(a,13);CHECK(!w->session->clock.completed_steps);click(a,23);
 }
 CHECK(w->example==15);click(a,24);CHECK(!w->session->replay);strcpy(w->fields[5],"500");for(unsigned i=0;i<9;i++)click(a,10);CHECK(w->session->clock.completed_steps==4500);*saved=*w->session;PsClock *copied=malloc(sizeof(*copied));CHECK(copied);*copied=a->viewer.snapshot->clock;
 strcpy(w->fields[5],"512");click(a,10);CHECK(strstr(w->notice,"rest_arrival_unresolved")&&!memcmp(saved,w->session,sizeof(*saved))&&!memcmp(copied,&a->viewer.snapshot->clock,sizeof(*copied)));CHECK(!ps_workbench_corpus_open(w,1)&&!memcmp(saved,w->session,sizeof(*saved)));
 CHECK(!ps_workbench_corpus_root(w,"relative")&&!memcmp(saved,w->session,sizeof(*saved)));CHECK(ps_workbench_corpus_root(w,argv[1]));click(a,24);strcpy(w->fields[5],"1");click(a,10);CHECK(w->session->clock.completed_steps==1);
 char proof[PS_PATH_BYTES],json[512];CHECK(snprintf(proof,sizeof(proof),"%s/result.json",argv[2])<(int)sizeof(proof));int n=snprintf(json,sizeof(json),"{\"passed\":true,\"cases\":15,\"checks\":%u,\"routed_shared_events\":true,\"all_final_states_and_restart_exact\":true,\"late_batch_rollback\":true,\"recovery\":true}\n",checks);PsPublication receipt;CHECK(n>0&&!ps_file_write_new(proof,json,(size_t)n,&receipt,0));printf("PASS P5d %u routed workbench checks,15 cases,exact full physical/restart state and late atomic refusal\n",checks);
 free(copied);free(saved);free(expected);ps_workbench_close(w);ps_viewer_close(&a->viewer);free(w);free(a);return 0;
}
