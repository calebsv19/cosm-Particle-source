#ifndef PS_CLOCK_H
#define PS_CLOCK_H
#include "../document/schema.h"
#include "core_sim_time.h"
#define PS_STEPS_PER_COMMAND 1024ull
#define PS_OBSERVATIONS 4096u
typedef struct {
    uint64_t generation, index;
    CoreSimTimePoint time;
    unsigned particle_count; double airborne_mass;
} PsObservation;
typedef struct {
    CoreSimTimePoint now;
    CoreSimDuration step;
    uint64_t generation, total_steps, completed_steps;
    unsigned running, count, first_slot;
    PsObservation records[PS_OBSERVATIONS];
    PsWorld world; PsParticles particles;
} PsClock;
/* Native operations preserve output on refusal; caller commits staged clock. */
const char *ps_clock_init(const PsExperiment *e,uint64_t generation,PsClock *out);
const char *ps_clock_advance(const PsClock *clock,uint64_t steps,int run,PsClock *out);
const char *ps_clock_reset(const PsClock *clock,PsClock *out);
int ps_clock_observe(const PsClock *clock,uint64_t generation,uint64_t sample,PsObservation *out);
int ps_clock_json(const PsClock *clock,char *out,size_t size);
int ps_observation_json(const PsObservation *sample,char *out,size_t size);
#endif
