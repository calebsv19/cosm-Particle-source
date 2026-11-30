/* Focused controller/inspection proof; numerical and render owners unchanged. */
#include "../src/workbench/workbench.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(int argc,char **argv){
 assert(argc==3);PsViewer v={0};PsWorkbench *w=calloc(1,sizeof(*w));PsSession *before=malloc(sizeof(*before));PsClock *copied=malloc(sizeof(*copied));assert(w&&before&&copied&&ps_workbench_init(w,&v));
 assert(ps_workbench_corpus_root(w,argv[1]));w->example=15;assert(ps_workbench_corpus_open(w,0));strcpy(w->fields[5],"500");for(unsigned i=0;i<9;i++)assert(ps_workbench_control(w,"step"));assert(w->session->clock.completed_steps==4500);
 *before=*w->session;*copied=v.snapshot->clock;strcpy(w->fields[5],"512");assert(!ps_workbench_control(w,"step"));assert(strstr(w->notice,"rest_arrival_unresolved")&&strstr(w->notice,"kept step 4500, tick 4500")&&!memcmp(before,w->session,sizeof(*before))&&!memcmp(copied,&v.snapshot->clock,sizeof(*copied)));
 assert(ps_workbench_dynamic_root(w,argv[2]));w->example=0;for(unsigned i=0;i<PS_DYNAMIC_CASES&&strcmp(ps_workbench_selected_entry(w)->name,"sustained_floor_velocity_kick");i++)ps_workbench_corpus_select(w,1);
 assert(!strcmp(ps_workbench_selected_entry(w)->name,"sustained_floor_velocity_kick"));assert(ps_workbench_corpus_open(w,1));assert(w->session->replay);v.selected=v.snapshot->clock.particles.live[0].id;
 const PsTrajectory *track=&v.snapshot->clock.particles.tracks[0];uint64_t tick=v.snapshot->clock.completed_steps-100;const PsTrajectoryEntry *entry=ps_viewer_entry(track,tick);assert(entry&&entry->particle.rotational);double oldq[4];memcpy(oldq,entry->particle.orientation,sizeof(oldq));assert(memcmp(oldq,v.snapshot->clock.particles.live[0].orientation,sizeof(oldq)));
 *before=*w->session;char summary[6000],expected[256];assert(ps_viewer_sample(&v,tick)&&ps_viewer_summary(&v,summary,sizeof(summary)));snprintf(expected,sizeof(expected),"Orientation wxyz: %.8g, %.8g, %.8g, %.8g",oldq[0],oldq[1],oldq[2],oldq[3]);assert(strstr(summary,expected)&&strstr(summary,"Stored final diagnostics @5000"));
 uint64_t first=v.snapshot->clock.completed_steps+1-v.snapshot->clock.count;assert(ps_viewer_sample(&v,first)&&ps_viewer_summary(&v,summary,sizeof(summary)));assert(strstr(summary,"position unavailable at this sample")&&!strstr(summary,"Selected spin rad/s"));assert(!memcmp(before,w->session,sizeof(*before)));
 assert(ps_workbench_corpus_open(w,0));strcpy(w->fields[5],"1");assert(ps_workbench_control(w,"step")&&w->session->clock.completed_steps==1);
 puts("{\"passed\":true,\"late_refusal_keeps_step_4500\":true,\"staged_successes_discarded\":500,\"earlier_sample_quaternion_exact\":true,\"missing_sample_not_fabricated\":true,\"inspection_owner_unchanged\":true,\"ordinary_recovery\":true}");ps_workbench_close(w);ps_viewer_close(&v);free(w);free(before);free(copied);return 0;
}
