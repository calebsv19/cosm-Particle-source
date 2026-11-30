#ifndef PARTICLE_SIM_LIFECYCLE_H
#define PARTICLE_SIM_LIFECYCLE_H
#include <stdio.h>
#include "../runtime/runtime.h"
typedef enum {
    PS_BOOTSTRAP, PS_CONFIG_LOAD, PS_STATE_SEED, PS_SUBSYSTEMS_INIT,
    PS_RUNTIME_START, PS_RUN_LOOP, PS_SHUTDOWN, PS_STAGE_COUNT
} ParticleSimStage;
typedef struct {
    ParticleSimRuntime *runtime;
    ParticleSimStage trace[PS_STAGE_COUNT];
    unsigned trace_count, shutdown_count;
    int mode, error_stage, command_status;
    unsigned state_seeded;
} ParticleSimApp;
/* Test-only injection: -1 disables; otherwise refuse before selected stage.
 * Not exposed by the CLI. The caller supplies a fresh zero-initialized context. */
int particle_sim_lifecycle(ParticleSimApp *app, int argc, char **argv,
                           int fail_before, FILE *output);
const char *particle_sim_stage_name(ParticleSimStage stage);
#endif
