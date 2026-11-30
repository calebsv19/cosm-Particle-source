#ifndef PS_SCHEMA_H
#define PS_SCHEMA_H
#include "json.h"
#include "../particles/particles.h"
#define PS_NAME_BYTES 256u
#define PS_TOTAL_STEPS 1000000ull
#define PS_TICKS_PER_SECOND 1000000000ull
typedef struct {
    char name[PS_NAME_BYTES+1];
    PsParticleSpec physical;
    unsigned long long domain, ticks_per_second, step_ticks, total_steps;
} PsExperiment;
const char *ps_experiment_admit(const cJSON *object, PsExperiment *out);
int ps_experiment_equal(const PsExperiment *a,const PsExperiment *b);
int ps_experiment_json(const PsExperiment *e,char *out,size_t size);
#endif
