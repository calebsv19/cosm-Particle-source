#ifndef PARTICLE_SIM_RUNTIME_H
#define PARTICLE_SIM_RUNTIME_H
#include <stdbool.h>
#include "command.h"
typedef struct ParticleSimRuntime { bool started; PsSession session; } ParticleSimRuntime;
ParticleSimRuntime *particle_sim_runtime_start(void);
void particle_sim_runtime_destroy(ParticleSimRuntime **runtime);
#endif
