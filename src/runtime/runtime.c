#include "runtime.h"
#include <stdlib.h>
ParticleSimRuntime *particle_sim_runtime_start(void) {
    ParticleSimRuntime *runtime = calloc(1, sizeof(*runtime));
    if (runtime && !ps_session_init(&runtime->session)) { free(runtime); return NULL; }
    if (runtime) runtime->started = true;
    return runtime;
}
void particle_sim_runtime_destroy(ParticleSimRuntime **runtime) {
    if (!runtime) return;
    free(*runtime);
    *runtime = NULL;
}
