/* Wall-clock pacing policy only. Integer physical steps stay with the dispatcher. */
#include "attachment.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
void ps_workspace_history(const PsAttachment *a,uint64_t *first,uint64_t *last){
 if(ps_workspace_record_frame(a)||(!a->workspace.active&&a->workspace.record_current&&a->workspace.recording)){*first=0;*last=a->workspace.recording->count-1;return;}
 const PsClock *c=&a->workbench->session->clock;*first=c->completed_steps+1-c->count;*last=c->completed_steps;
 for(unsigned i=0;i<c->particles.track_count;i++){const PsTrajectory *track=&c->particles.tracks[i];if(track->id!=a->viewer.selected||!track->count)continue;
  uint64_t lo=track->entries[track->first].sample,hi=track->entries[(track->first+track->count-1)%PS_TRACK_SAMPLES].sample;
  if(lo>*first)*first=lo;if(hi<*last)*last=hi;if(*last<*first){*first=c->completed_steps+1-c->count;*last=c->completed_steps;}break;
 }
}
int ps_workspace_pause(PsAttachment *a){
 a->workspace.active=0;a->workspace.elapsed=0;
 if(a->workspace.record_view)return 1;
 return !a->workbench->session->clock.running||ps_workbench_call(a->workbench,"pause","{}",1);
}
int ps_workspace_pump(PsAttachment *a,uint64_t elapsed_us){
 PsWorkspace *u=&a->workspace;PsWorkbench *w=a->workbench;if(!u->active)return 0;
 PsClock *c=&w->session->clock;if(!c->now.timebase.ticks_per_second){u->active=0;return 0;}
 /* Bounded UI work; slow machines take longer, never skip model steps. */
 if(elapsed_us>16000)elapsed_us=16000;
 u->elapsed+=(long double)elapsed_us*ps_workspace_speed(a);
 long double dt=u->record_view?1000000.L*u->recording->step_ticks/u->recording->rate:1000000.L*c->step.ticks/c->now.timebase.ticks_per_second;
 if(u->elapsed<dt)return 0;
 unsigned budget=u->speed==2?64:16;
 unsigned steps=(unsigned)fminl(budget,floorl(u->elapsed/dt));u->elapsed-=steps*dt;
 if(u->elapsed>budget*dt)u->elapsed=budget*dt;
 if(u->record_view){unsigned next=u->record_cursor+steps;if(next>=u->recording->count-1){next=u->recording->count-1;u->active=0;}u->record_cursor=next;return 1;}
 if(w->session->replay){
  uint64_t first,last;ps_workspace_history(a,&first,&last);uint64_t next=a->viewer.sample+steps;if(next>last)next=last;
  if(!ps_viewer_sample(&a->viewer,next)){u->active=0;return -1;}
  if(next==last)u->active=0;return 1;
 }
 uint64_t left=c->total_steps-c->completed_steps;if(steps>left)steps=(unsigned)left;
 if(!steps){u->active=0;return 0;}
 if(u->recording&&u->recording->status==PS_RECORD_CAPTURING){
  /* Each accepted tick must be copied before the next mutation; no history reconstruction. */
  for(unsigned i=0;i<steps;i++){
   if(!ps_workbench_call(w,"run","{\"steps\":\"1\"}",1)){u->active=0;u->failed=1;ps_recording_stop(u->recording);return -1;}
   if(u->recording->status==PS_RECORD_CAPTURING){const char *error=ps_recording_append(u->recording,w->session);if(error)snprintf(w->notice,sizeof(w->notice),"Capture stopped: %s; recorded prefix retained",error);}
  }
  if(c->completed_steps==c->total_steps)u->active=0;return 1;
 }
 char args[64];snprintf(args,sizeof(args),"{\"steps\":\"%u\"}",steps);
 if(!ps_workbench_call(w,"run",args,1)){u->active=0;u->failed=1;return -1;}
 if(c->completed_steps==c->total_steps)u->active=0;return 1;
}
void ps_workspace_fit(PsAttachment *a){
 PsWorkspace *u=&a->workspace;double lo[3],hi[3];memcpy(lo,u->frame_lo,sizeof(lo));memcpy(hi,u->frame_hi,sizeof(hi));
 if(u->follow){int any=0;for(unsigned i=0;i<ps_workspace_display_count(a);i++){const PsParticle *p=ps_workspace_display_body(a,i);if(!p)continue;for(unsigned k=0;k<3;k++){double l=p->x[k]-p->radius,h=p->x[k]+p->radius;if(!any||l<lo[k])lo[k]=l;if(!any||h>hi[k])hi[k]=h;}any=1;}}
 CoreViewport3DVec3d center={(lo[0]+hi[0])/2,(lo[1]+hi[1])/2,(lo[2]+hi[2])/2};
 double span=fmax(.05,fmax(hi[0]-lo[0],fmax(hi[1]-lo[1],hi[2]-lo[2])));
 double scale=fmin(a->canvas.width,a->canvas.height)*.62/span;
 CoreViewport3DOrientation orientation={1.1,-.22};
 if((u->story>=2&&u->story<=5)||(ps_workspace_display_count(a)==3&&!ps_workspace_display_world(a)->plane_count))orientation=(CoreViewport3DOrientation){1.5707963267948966,0};
 (void)core_viewport3d_state_init(&a->viewer.camera,center,orientation,scale,1e-12,1e12);
}
void ps_workspace_follow(PsAttachment *a){
 if(!a->workspace.follow)return;CoreViewport3DOrientation orientation=a->viewer.camera.orientation;double scale=a->viewer.camera.scale_px_per_world_unit;
 ps_workspace_fit(a);a->viewer.camera.orientation=orientation;if(scale<a->viewer.camera.scale_px_per_world_unit)a->viewer.camera.scale_px_per_world_unit=scale;
}
