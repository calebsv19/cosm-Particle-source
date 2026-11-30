/* One qualified opt-in demonstration; no change to existing editable presets. */
#include "workbench.h"
#include <string.h>
int ps_workbench_three(PsWorkbench *w){
 PsExperiment *e=w->draft;memset(e,0,sizeof(*e));strcpy(e->name,"Three-sphere plastic arrival");e->domain=1;e->ticks_per_second=1000;e->step_ticks=1;e->total_steps=2000;
 PsParticleSpec *s=&e->physical;s->world.enabled=1;s->world.contact=(PsRestProfilePolicy){5,64,3,0,0};for(unsigned k=0;k<3;k++){s->world.min[k]=-10;s->world.max[k]=10;}
 s->count=3;s->tracked_count=3;
 for(unsigned i=0;i<3;i++){s->tracked[i]=i+1;s->initial[i]=(PsParticle){.id=i+1,.material=1,.mass=1,.radius=.125,.x={((double)i-1)*.7505,0,0},.v={1-(double)i,0,0},.rotational=1,.orientation={1,0,0,0}};}
 w->body=0;ps_workbench_fields(w);w->draft_dirty=1;return ps_workbench_apply(w,0);
}
