/* Actual shared control routing; compare complete serialized physical histories. */
#include "../src/viewer/attachment.h"
#include "../src/contact/profile.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned checks;
#define CHECK(x) do{checks++;if(!(x)){fprintf(stderr,"P7d check %u line %d: %s\n",checks,__LINE__,#x);exit(1);}}while(0)
static void click(PsAttachment *a,unsigned i){CHECK(ps_attachment_layout(a,1240,900));SDL_Event e={0};e.type=SDL_MOUSEBUTTONDOWN;e.button.button=SDL_BUTTON_LEFT;e.button.x=(int)a->buttons[i].bounds.x+12;e.button.y=(int)a->buttons[i].bounds.y+12;ps_attachment_event(a,&e);e.type=SDL_MOUSEBUTTONUP;ps_attachment_event(a,&e);}
static int same(const PsParticles *x,const PsParticles *y){char *a=malloc(PS_FILE_BYTES),*b=malloc(PS_FILE_BYTES);CHECK(a&&b);PsWriter wa={a,PS_FILE_BYTES,0,1},wb={b,PS_FILE_BYTES,0,1};ps_particles_write(x,&wa);ps_particles_write(y,&wb);int ok=wa.ok&&wb.ok&&wa.used==wb.used&&!memcmp(a,b,wa.used);free(a);free(b);return ok;}
static void finish(PsWorkbench *w){while(w->session->clock.completed_steps<w->session->clock.total_steps){unsigned long long left=w->session->clock.total_steps-w->session->clock.completed_steps;(void)snprintf(w->fields[5],PS_FORM_BYTES,"%llu",left<512?left:512);CHECK(ps_workbench_control(w,"run"));}}
int main(int argc,char **argv){
 CHECK(argc==4);PsAttachment *a=calloc(1,sizeof(*a));PsWorkbench *w=calloc(1,sizeof(*w));PsSession *saved=malloc(sizeof(*saved));PsSnapshot *expected=calloc(1,sizeof(*expected));PsClock *copy=malloc(sizeof(*copy));CHECK(a&&w&&saved&&expected&&copy&&ps_workbench_init(w,&a->viewer));a->workbench=w;CHECK(ps_form_ui_init(a)&&ps_workbench_frictional_root(w,argv[1]));CHECK(ps_workbench_corpus_count(w)==20&&ps_workbench_corpus_entry(15)&&!ps_workbench_corpus_entry(16));
 for(unsigned i=0;i<PS_FRICTIONAL_QUALIFIED;i++){
  CHECK(w->example==i&&ps_workbench_corpus_has_result(w));const PsCorpusEntry *entry=ps_workbench_selected_entry(w);click(a,24);CHECK(!strncmp(w->notice,"Accepted",8)&&!w->session->clock.completed_steps&&!w->session->replay&&!w->draft_dirty);
  *saved=*w->session;click(a,23);click(a,22);click(a,0);click(a,6);CHECK(w->example==i&&!memcmp(saved,w->session,sizeof(*saved)));
  /* The existing forms preserve law identity through validation/apply. */
  unsigned law=w->draft->physical.world.contact.enabled;click(a,8);CHECK(!strncmp(w->notice,"Draft valid",11));click(a,9);CHECK(w->session->clock.world.contact.enabled==law);
  if(law==PS_CONTACT_EVENT_LAW){*saved=*w->session;strcpy(w->fields[25],"0.1");click(a,9);CHECK(strstr(w->notice,"event_friction_unsupported")&&!memcmp(saved,w->session,sizeof(*saved)));strcpy(w->fields[25],"0");}
  strcpy(w->fields[5],"1");click(a,11);CHECK(w->session->clock.completed_steps==1&&w->session->clock.running);*saved=*w->session;click(a,10);CHECK(!memcmp(saved,w->session,sizeof(*saved)));click(a,12);CHECK(!w->session->clock.running);
  char checkpoint[PS_PATH_BYTES],result[PS_PATH_BYTES];CHECK(snprintf(checkpoint,sizeof(checkpoint),"%s/case-%u.psa",argv[2],i)<(int)sizeof(checkpoint));strcpy(w->path,checkpoint);click(a,18);CHECK(!strncmp(w->notice,"Accepted",8));finish(w);
  CHECK(snprintf(result,sizeof(result),"%s/%s-result.psa",argv[1],entry->name)<(int)sizeof(result));CHECK(!ps_artifact_read(result,NULL,expected));CHECK(same(&expected->clock.particles,&w->session->clock.particles)&&expected->clock.now.ticks==w->session->clock.now.ticks);
  CHECK(ps_workbench_open(w,checkpoint));finish(w);CHECK(same(&expected->clock.particles,&w->session->clock.particles));
  CHECK(snprintf(w->path,sizeof(w->path),"%s/result-%u.psa",argv[2],i)<(int)sizeof(w->path));click(a,19);CHECK(!strncmp(w->notice,"Accepted",8));
  click(a,25);CHECK(w->session->replay&&!a->form.show_draft);*saved=*w->session;click(a,10);click(a,11);click(a,13);CHECK(!memcmp(saved,w->session,sizeof(*saved)));
  a->viewer.selected=w->session->clock.particles.live[0].id;CHECK(ps_viewer_summary(&a->viewer,a->summary,sizeof(a->summary)));CHECK(strstr(a->summary,ps_contact_law_name(&w->session->clock.world.contact))&&strstr(a->summary,"Selected spin rad/s")&&strstr(a->summary,"stored final-state data"));CHECK(!memcmp(&a->viewer.snapshot->clock,&w->session->clock,sizeof(PsClock)));
  if(i>=10){uint64_t sample=w->session->clock.completed_steps-100;const PsTrajectoryEntry *entry_sample=ps_viewer_entry(&a->viewer.snapshot->clock.particles.tracks[0],sample);CHECK(entry_sample&&ps_viewer_sample(&a->viewer,sample));char pose[256];snprintf(pose,sizeof(pose),"Orientation wxyz: %.8g, %.8g, %.8g, %.8g",entry_sample->particle.orientation[0],entry_sample->particle.orientation[1],entry_sample->particle.orientation[2],entry_sample->particle.orientation[3]);CHECK(ps_viewer_summary(&a->viewer,a->summary,sizeof(a->summary))&&strstr(a->summary,pose)&&strstr(a->summary,"Stored final diagnostics @2000")&&strstr(a->summary,"max 2 bodies / 2 contacts"));CHECK(ps_viewer_sample(&a->viewer,0)&&ps_viewer_summary(&a->viewer,a->summary,sizeof(a->summary)));CHECK(strstr(a->summary,"position unavailable at this sample")&&!strstr(a->summary,"Selected spin rad/s"));}
  click(a,2);CHECK(ps_viewer_summary(&a->viewer,a->summary,sizeof(a->summary)));click(a,4);CHECK(!memcmp(saved,w->session,sizeof(*saved)));
  click(a,24);strcpy(w->fields[5],"1");click(a,10);CHECK(w->session->clock.completed_steps==1);click(a,13);CHECK(!w->session->clock.completed_steps);click(a,23);
 }
 for(unsigned i=PS_FRICTIONAL_QUALIFIED;i<PS_FRICTIONAL_CASES;i++){
  CHECK(w->example==i&&!ps_workbench_corpus_has_result(w));click(a,24);if(i==19){strcpy(w->fields[5],"140");click(a,10);CHECK(w->session->clock.completed_steps==140);}*saved=*w->session;*copy=a->viewer.snapshot->clock;strcpy(w->fields[5],"512");click(a,10);CHECK(strstr(w->notice,i==18?"coulomb_support_unqualified":"transition_sweep_budget")&&strstr(w->notice,i==18?"kept step 0, tick 0":"kept step 140, tick 140")&&strstr(w->notice,"recover"));CHECK(!memcmp(saved,w->session,sizeof(*saved))&&!memcmp(copy,&a->viewer.snapshot->clock,sizeof(*copy)));CHECK(!ps_workbench_corpus_open(w,1)&&!memcmp(saved,w->session,sizeof(*saved)));click(a,23);
 }
 CHECK(!w->example);click(a,24);strcpy(w->fields[5],"1");click(a,10);CHECK(w->session->clock.completed_steps==1);CHECK(!ps_workbench_dynamic_root(w,"relative"));
 /* Legacy catalogue stays selectable and frozen results remain readable. */
 CHECK(ps_workbench_corpus_root(w,argv[3])&&!w->dynamic_corpus&&ps_workbench_corpus_count(w)==16);for(unsigned i=0;i<16;i++){CHECK(w->example==i);click(a,24);CHECK(!strncmp(w->notice,"Accepted",8));if(i<15){click(a,25);CHECK(w->session->replay);}click(a,23);}
 char path[PS_PATH_BYTES],json[512];CHECK(snprintf(path,sizeof(path),"%s/result.json",argv[2])<(int)sizeof(path));int n=snprintf(json,sizeof(json),"{\"passed\":true,\"qualified_examples\":18,\"refusals\":2,\"legacy_entries\":16,\"checks\":%u,\"full_history_and_resume_exact\":true,\"law_preserved_in_forms\":true,\"copied_inspection\":true,\"refusal_recovery\":true}\n",checks);PsPublication receipt;CHECK(n>0&&!ps_file_write_new(path,json,(size_t)n,&receipt,0));printf("PASS P7d: %u routed shared-control checks;18 cases,2 refusals,16 legacy entries\n",checks);free(saved);free(expected);free(copy);ps_workbench_close(w);ps_viewer_close(&a->viewer);free(w);free(a);return 0;
}
