#include "clock.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define U(v) ((unsigned long long)(v))
static void append(PsClock *c) {
    unsigned slot=(c->first_slot+c->count)%PS_OBSERVATIONS;
    if(c->count==PS_OBSERVATIONS)c->first_slot=(c->first_slot+1)%PS_OBSERVATIONS;
    else c->count++;
    c->records[slot]=(PsObservation){c->generation,c->completed_steps,c->now,c->particles.count,ps_airborne_mass(&c->particles)};
}
const char *ps_clock_init(const PsExperiment *e,uint64_t generation,PsClock *out) {
    if(!generation||!e->total_steps||e->total_steps>PS_TOTAL_STEPS||!e->step_ticks||
       e->step_ticks>UINT64_MAX/e->total_steps)return "clock_descriptor_range";
    PsClock *candidate=calloc(1,sizeof(*candidate));if(!candidate)return "candidate_allocation";
#define next (*candidate)
    if(core_sim_timebase_make(e->domain,e->ticks_per_second,&next.now.timebase)!=CORE_SIM_TIME_OK||
       !e->ticks_per_second||e->ticks_per_second>PS_TICKS_PER_SECOND||
       core_sim_duration_make(next.now.timebase,e->step_ticks,&next.step)!=CORE_SIM_TIME_OK){free(candidate);return "clock_timebase";}
    next.world=e->physical.world;
    if(next.world.enabled)ps_particles_seed(&e->physical,&next.particles);
    next.particles.contact.enabled=next.world.contact.enabled;
    next.total_steps=e->total_steps;next.generation=generation;append(&next);*out=next;free(candidate);return NULL;
#undef next
}
const char *ps_clock_advance(const PsClock *clock,uint64_t steps,int run,PsClock *out) {
    if(!steps||steps>PS_STEPS_PER_COMMAND)return "step_count_range";
    if(!run&&clock->running)return "pause_required";
    if(clock->completed_steps>=clock->total_steps)return "run_complete";
    uint64_t remaining=clock->total_steps-clock->completed_steps;
    if(steps>remaining){if(!run)return "past_terminal";steps=remaining;}
    PsClock *candidate=malloc(sizeof(*candidate));if(!candidate)return "candidate_allocation";*candidate=*clock;
#define next (*candidate)
    for(uint64_t i=0;i<steps;i++) {
        CoreSimTimePoint time;
        if(core_sim_time_point_add(next.now,next.step,&time)!=CORE_SIM_TIME_OK){free(candidate);return "clock_overflow_or_mismatch";}
        next.now=time;next.completed_steps++;
        if(next.world.enabled){const char *error=ps_particles_step(&next.particles,&next.world,(double)next.step.ticks/(double)next.now.timebase.ticks_per_second,next.completed_steps);if(error){free(candidate);return error;}}
        append(&next);
    }
    next.running=run&&next.completed_steps<next.total_steps;*out=next;free(candidate);return NULL;
#undef next
}
const char *ps_clock_reset(const PsClock *clock,PsClock *out) {
    if(clock->running)return "pause_required";
    if(clock->generation==UINT64_MAX)return "generation_exhausted";
    if(clock->world.enabled)return "reset_requires_authored_descriptor";
    PsExperiment e={0};e.domain=clock->now.timebase.domain;e.ticks_per_second=clock->now.timebase.ticks_per_second;
    e.step_ticks=clock->step.ticks;e.total_steps=clock->total_steps;
    return ps_clock_init(&e,clock->generation+1,out);
}
