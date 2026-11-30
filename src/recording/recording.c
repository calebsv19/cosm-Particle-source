/* Bounded presentation copies. No solver, interpolation or numerical history writes. */
#include "recording.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>
static int body_valid(const PsParticle *p){
 if(!p->id||!p->material||p->material>32||!isfinite(p->mass)||p->mass<=0||p->mass>1e12||!isfinite(p->radius)||p->radius<=0||p->radius>1e12||p->deposited>1||p->rotational>1)return 0;
 for(unsigned i=0;i<3;i++)if(!isfinite(p->x[i])||fabs(p->x[i])>1e12||!isfinite(p->v[i])||!isfinite(p->omega[i]))return 0;
 double norm=0;for(unsigned i=0;i<4;i++){if(!isfinite(p->orientation[i]))return 0;norm+=p->orientation[i]*p->orientation[i];}
 return !p->rotational||fabs(norm-1)<=1e-8;
}
const char *ps_recording_validate(const PsRecording *r){
 if(!r||!r->frames||!r->count||r->count>PS_RECORD_FRAMES||r->status<PS_RECORD_CAPTURING||r->status>PS_RECORD_EXHAUSTED)return "recording_header";
 if(!ps_hex(r->engine,64)||!ps_hex(r->scenario,64)||!ps_hex(r->instance,32)||!r->generation||!r->domain||!r->rate||r->rate>1000000000ull||!r->step_ticks||!r->total_steps||r->total_steps>1000000ull||r->step_ticks>UINT64_MAX/r->total_steps||r->first_revision>r->last_revision)return "recording_provenance_or_time";
 if(r->visual_world.plane_count>PS_PLANE_CAP)return "recording_planes";
 for(unsigned k=0;k<3;k++)if(!isfinite(r->visual_world.min[k])||!isfinite(r->visual_world.max[k])||fabs(r->visual_world.min[k])>1e12||fabs(r->visual_world.max[k])>1e12||r->visual_world.min[k]>r->visual_world.max[k])return "recording_bounds";
 for(unsigned i=0;i<r->visual_world.plane_count;i++){
  const PsPlane *p=&r->visual_world.planes[i];double norm=0;if(!p->id||!isfinite(p->offset)||fabs(p->offset)>1e12)return "recording_plane";
  for(unsigned k=0;k<3;k++){if(!isfinite(p->normal[k]))return "recording_plane";norm+=p->normal[k]*p->normal[k];}
  if(fabs(norm-1)>1e-8)return "recording_plane";for(unsigned j=0;j<i;j++)if(r->visual_world.planes[j].id==p->id)return "recording_duplicate_plane";
 }
 for(unsigned i=0;i<r->count;i++){
  const PsRecordFrame *f=&r->frames[i];if(f->step!=i||f->step>r->total_steps||f->ticks!=f->step*r->step_ticks||f->count>PS_RECORD_BODIES)return "recording_frame_time_or_count";
  for(unsigned j=0;j<f->count;j++){if(!body_valid(&f->bodies[j]))return "recording_body";for(unsigned k=0;k<j;k++)if(f->bodies[k].id==f->bodies[j].id)return "recording_duplicate_body";}
 }
 if(r->status==PS_RECORD_COMPLETE&&r->count-1!=r->total_steps)return "recording_incomplete_claim";
 if(r->status!=PS_RECORD_COMPLETE&&r->count-1==r->total_steps)return "recording_status";
 if(r->status==PS_RECORD_EXHAUSTED&&r->count!=PS_RECORD_FRAMES)return "recording_budget_claim";
 return NULL;
}
const char *ps_recording_begin(const PsSession *s,PsRecording **out){
 if(!s||!s->has_experiment||s->replay||s->clock.running||s->clock.completed_steps)return "recording_requires_paused_initial_state";
 if(s->clock.particles.count>PS_RECORD_BODIES)return "recording_body_budget";
 PsRecording *r=calloc(1,sizeof(*r));if(!r)return "recording_allocation";
 r->frames=calloc(PS_RECORD_FRAMES,sizeof(*r->frames));if(!r->frames){free(r);return "recording_allocation";}
 strcpy(r->name,s->experiment.name);strcpy(r->engine,ps_engine_id());strcpy(r->instance,s->instance);
 if(!ps_scenario_id(&s->experiment,r->scenario)){ps_recording_free(r);return "recording_scenario";}
 r->first_revision=r->last_revision=s->revision;r->generation=s->clock.generation;r->domain=s->clock.now.timebase.domain;r->rate=s->clock.now.timebase.ticks_per_second;r->step_ticks=s->clock.step.ticks;r->total_steps=s->clock.total_steps;
 /* Only visual geometry is retained. This is never an imported solver world. */
 r->visual_world.enabled=s->clock.world.enabled;r->visual_world.plane_count=s->clock.world.plane_count;
 memcpy(r->visual_world.min,s->clock.world.min,sizeof(r->visual_world.min));memcpy(r->visual_world.max,s->clock.world.max,sizeof(r->visual_world.max));
 for(unsigned i=0;i<r->visual_world.plane_count;i++){r->visual_world.planes[i].id=s->clock.world.planes[i].id;r->visual_world.planes[i].offset=s->clock.world.planes[i].offset;memcpy(r->visual_world.planes[i].normal,s->clock.world.planes[i].normal,sizeof(r->visual_world.planes[i].normal));}
 r->status=PS_RECORD_CAPTURING;r->count=1;r->frames[0].count=s->clock.particles.count;memcpy(r->frames[0].bodies,s->clock.particles.live,s->clock.particles.count*sizeof(PsParticle));
 const char *error=ps_recording_validate(r);if(error){ps_recording_free(r);return error;}*out=r;return NULL;
}
const char *ps_recording_append(PsRecording *r,const PsSession *s){
 if(!r||r->status!=PS_RECORD_CAPTURING)return "recording_not_capturing";
 if(r->count>=PS_RECORD_FRAMES){r->status=PS_RECORD_EXHAUSTED;return "recording_frame_budget";}
 const PsClock *c=&s->clock;
 if(strcmp(s->instance,r->instance)||s->revision<r->last_revision||c->generation!=r->generation||c->now.timebase.domain!=r->domain||c->now.timebase.ticks_per_second!=r->rate||c->step.ticks!=r->step_ticks||c->total_steps!=r->total_steps||c->completed_steps!=r->count||c->now.ticks!=c->completed_steps*r->step_ticks||s->replay){r->status=PS_RECORD_STOPPED;return "recording_live_state_changed";}
 if(c->particles.count>PS_RECORD_BODIES){r->status=PS_RECORD_STOPPED;return "recording_body_budget";}
 for(unsigned i=0;i<c->particles.count;i++)if(!body_valid(&c->particles.live[i])){r->status=PS_RECORD_STOPPED;return "recording_body";}
 PsRecordFrame *f=&r->frames[r->count++];f->step=c->completed_steps;f->ticks=c->now.ticks;f->count=c->particles.count;memcpy(f->bodies,c->particles.live,f->count*sizeof(PsParticle));r->last_revision=s->revision;
 if(c->completed_steps==c->total_steps)r->status=PS_RECORD_COMPLETE;else if(r->count==PS_RECORD_FRAMES)r->status=PS_RECORD_EXHAUSTED;return NULL;
}
void ps_recording_stop(PsRecording *r){if(r&&r->status==PS_RECORD_CAPTURING)r->status=PS_RECORD_STOPPED;}
void ps_recording_free(PsRecording *r){if(r){free(r->frames);free(r);}}
const char *ps_recording_status(const PsRecording *r){return !r?"No recording":r->status==PS_RECORD_COMPLETE?"Complete":r->status==PS_RECORD_CAPTURING?"Capturing":r->status==PS_RECORD_EXHAUSTED?"Frame budget exhausted":"Partial / stopped";}
