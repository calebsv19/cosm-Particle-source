/* Presentation-recording adapter. Replaying never changes the live session. */
#include "attachment.h"
#include <stdio.h>
#include <string.h>
const PsRecordFrame *ps_workspace_record_frame(const PsAttachment *a){
 const PsWorkspace *u=&a->workspace;return u->record_view&&u->recording&&u->record_cursor<u->recording->count?&u->recording->frames[u->record_cursor]:NULL;
}
unsigned ps_workspace_display_count(const PsAttachment *a){const PsRecordFrame *f=ps_workspace_record_frame(a);if(f)return f->count;const PsClock *c=&a->viewer.snapshot->clock;return a->viewer.sample==c->completed_steps?c->particles.count:c->particles.track_count;}
const PsParticle *ps_workspace_display_body(const PsAttachment *a,unsigned i){
 const PsRecordFrame *f=ps_workspace_record_frame(a);if(f)return i<f->count?&f->bodies[i]:NULL;
 const PsClock *c=&a->viewer.snapshot->clock;if(a->viewer.sample==c->completed_steps)return i<c->particles.count?&c->particles.live[i]:NULL;
 if(i>=c->particles.track_count)return NULL;const PsTrajectoryEntry *e=ps_viewer_entry(&c->particles.tracks[i],a->viewer.sample);return e?&e->particle:NULL;
}
const PsWorld *ps_workspace_display_world(const PsAttachment *a){return ps_workspace_record_frame(a)?&a->workspace.recording->visual_world:&a->viewer.snapshot->clock.world;}
uint64_t ps_workspace_sample(const PsAttachment *a){const PsRecordFrame *f=ps_workspace_record_frame(a);return f?f->step:a->viewer.sample;}
int ps_workspace_seek(PsAttachment *a,uint64_t step){
 if(a->workspace.record_current&&!a->workspace.active&&a->workspace.recording&&step<a->workspace.recording->count)a->workspace.record_view=1;
 if(a->workspace.record_view){if(!a->workspace.recording||step>=a->workspace.recording->count)return 0;a->workspace.record_cursor=(unsigned)step;return 1;}
 return ps_viewer_sample(&a->viewer,step);
}
static void show_recording(PsAttachment *a){
 PsWorkspace *u=&a->workspace;u->record_view=1;u->record_cursor=0;u->active=0;u->elapsed=0;u->tab=0;u->files=0;a->form.show_draft=0;a->scroll=0;
 if(u->recording->frames[0].count)a->viewer.selected=u->recording->frames[0].bodies[0].id;ps_workspace_story(a);ps_workspace_fit(a);
}
const char *ps_workspace_open_recording(PsAttachment *a,const char *path){
 PsRecording *candidate=NULL;const char *error=ps_recording_open(path,&candidate);if(error){snprintf(a->workbench->notice,sizeof(a->workbench->notice),"Recording refused: %s; live state retained",error);return error;}
 /* Validate completely before pausing or replacing anything. */
 if(!ps_workspace_pause(a)){ps_recording_free(candidate);return "recording_pause_refused";}
 ps_recording_free(a->workspace.recording);a->workspace.recording=candidate;a->workspace.record_current=0;if(path!=a->workspace.record_path)memmove(a->workspace.record_path,path,strlen(path)+1);show_recording(a);strcpy(a->workbench->notice,"Opened recording; playback and seek do not advance the live owner");return NULL;
}
int ps_workspace_record_action(PsAttachment *a,unsigned action){
 PsWorkspace *u=&a->workspace;PsWorkbench *w=a->workbench;const char *error=NULL;
 if(action==50){ps_form_ui_blur(a);u->search_focus=0;u->tab=3;u->files=0;a->form.show_draft=0;a->scroll=0;return 1;}
 if(u->record_view){
  if(action==1){u->active=!u->active;u->elapsed=0;if(u->active&&u->record_cursor==u->recording->count-1)u->record_cursor=0;return 1;}
  if(action==2){u->active=0;u->elapsed=0;if(u->record_cursor+1<u->recording->count)u->record_cursor++;return 1;}
  if(action==3){u->active=0;u->elapsed=0;u->record_cursor=0;ps_workspace_fit(a);return 1;}
  if(action>=11&&action<=14){if(!u->active){unsigned at=u->record_cursor,last=u->recording->count-1;u->record_cursor=action==13?0:action==14?last:action==11?(at?at-1:0):(at<last?at+1:last);}return 1;}
  if(action==7||(action>=15&&action<=18)||(action>=41&&action<=43)){strcpy(w->notice,"Return to live before editing or saving solver artifacts.");return 1;}
 }
 if(action<51||action>56)return 0;
 ps_form_ui_blur(a);u->search_focus=0;
 if(action==51){
  if(u->record_view||u->active||w->draft_dirty||u->failed){strcpy(w->notice,"Return to live, apply/discard edits and Reset before recording a new run.");return 1;}
  PsRecording *candidate=NULL;error=ps_recording_begin(w->session,&candidate);
  if(!error){ps_recording_free(u->recording);u->recording=candidate;u->record_current=1;u->record_cursor=0;u->active=1;u->elapsed=0;strcpy(w->notice,"Recording every accepted step; previous in-memory recording replaced");}
 }
 if(action==52){if(!ps_workspace_pause(a))return 1;ps_recording_stop(u->recording);strcpy(w->notice,"Capture stopped; the contiguous recorded prefix is retained");}
 if(action==53){if(!u->recording||!u->recording->count){strcpy(w->notice,"No recording available");return 1;}if(!ps_workspace_pause(a))return 1;ps_recording_stop(u->recording);show_recording(a);strcpy(w->notice,"Recording view; Play, Step and timeline use copied accepted poses only");}
 if(action==54){u->active=0;u->elapsed=0;u->record_view=0;u->tab=0;u->files=0;a->form.show_draft=0;a->scroll=0;a->viewer.sample=w->session->clock.completed_steps;strcpy(w->notice,"Returned to live accepted state; recording retained");ps_workspace_fit(a);}
 if(action==55){if(!ps_workspace_dialog(u->record_path,sizeof(u->record_path),1,1))return 1;error=ps_recording_save(u->recording,u->record_path);if(!error)strcpy(w->notice,"Recording saved create-only; existing .psa artifacts are unchanged");}
 if(action==56){if(!ps_workspace_dialog(u->record_path,sizeof(u->record_path),0,1))return 1;(void)ps_workspace_open_recording(a,u->record_path);return 1;}
 if(error)snprintf(w->notice,sizeof(w->notice),"Recording refused: %s",error);return 1;
}
void ps_workspace_recording_text(PsAttachment *a){
 PsWorkspace *u=&a->workspace;const PsRecording *r=u->recording;
 if(!r){snprintf(u->detail,sizeof(u->detail),"No recording yet.\n\nOpen an initial state, then Record & play.\nStart requires paused time zero.\nA new capture replaces in-memory data.\n\nBudget: 8 bodies, 4097 states.\nFrame storage: less than 8 MiB.\nFile limit: 16 MiB (.psr).\n\nEvery accepted step is copied.\nNo interpolated or invented poses.\nThe solver's 256-pose history stays intact.");return;}
 const PsRecordFrame *last=&r->frames[r->count-1];
 snprintf(u->detail,sizeof(u->detail),"%s\n%s | %u / %u states\nRecorded: 0 to %.6g s\nDeclared run: %.6g s\nMemory budget: 8 bodies / <8 MiB\n\nExact time: domain %llu, rate %llu/s\nTicks per step: %llu\nSource generation: %llu\nSource revisions: %llu..%llu\n\nPlayback reads accepted body copies.\nIt does not run or resume the solver.\nNo historical contact ledger is stored.\n\n%s\n\nUse a new absolute .psr path below.\nSaving never overwrites a file.",r->name,ps_recording_status(r),r->count,PS_RECORD_FRAMES,(double)last->ticks/r->rate,(double)r->total_steps*r->step_ticks/r->rate,(unsigned long long)r->domain,(unsigned long long)r->rate,(unsigned long long)r->step_ticks,(unsigned long long)r->generation,(unsigned long long)r->first_revision,(unsigned long long)r->last_revision,r->status==PS_RECORD_COMPLETE?"Complete recording of the declared run.":"Partial prefix: later states unavailable.");
}
