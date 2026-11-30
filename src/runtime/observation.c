#include "clock.h"
#include <stdio.h>
#define U(v) ((unsigned long long)(v))
int ps_clock_observe(const PsClock *c,uint64_t generation,uint64_t sample,PsObservation *out) {
    if(generation!=c->generation||!c->count||sample>c->completed_steps)return 0;
    uint64_t first=c->completed_steps+1-c->count;
    if(sample<first)return 0;
    *out=c->records[(c->first_slot+(unsigned)(sample-first))%PS_OBSERVATIONS];return 1;
}
int ps_observation_json(const PsObservation *s,char *out,size_t size) {
    CoreSimTimeRatio seconds;
    if(core_sim_time_point_to_seconds(s->time,&seconds)!=CORE_SIM_TIME_OK)return 0;
    int n=snprintf(out,size,"{\"schema\":\"particle_sim_observation_v1\",\"generation\":\"%llu\",\"sample\":\"%llu\",\"domain\":\"%llu\",\"ticks_per_second\":\"%llu\",\"ticks\":\"%llu\",\"seconds\":{\"numerator\":\"%llu\",\"denominator\":\"%llu\"},\"particle_count\":%u,\"airborne_mass_kg\":\"%.17g\"}",U(s->generation),U(s->index),U(s->time.timebase.domain),U(s->time.timebase.ticks_per_second),U(s->time.ticks),U(seconds.numerator),U(seconds.denominator),s->particle_count,s->airborne_mass);
    return n>=0&&(size_t)n<size;
}
int ps_clock_json(const PsClock *c,char *out,size_t size) {
    PsObservation latest;
    if(!ps_clock_observe(c,c->generation,c->completed_steps,&latest))return 0;
    char sample[512];if(!ps_observation_json(&latest,sample,sizeof(sample)))return 0;
    int n=snprintf(out,size,"{\"mode\":\"%s\",\"completed_steps\":\"%llu\",\"total_steps\":\"%llu\",\"step_ticks\":\"%llu\",\"first_sample\":\"%llu\",\"sample_count\":%u,\"latest\":%s}",c->completed_steps==c->total_steps?"complete":c->running?"running":"paused",U(c->completed_steps),U(c->total_steps),U(c->step.ticks),U(c->completed_steps+1-c->count),c->count,sample);
    return n>=0&&(size_t)n<size;
}
