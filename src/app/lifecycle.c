#include "lifecycle.h"
#include "particle_sim/app.h"
#include "../runtime/transport.h"
#include <string.h>
static const char *const names[] = {
    "bootstrap", "config_load", "state_seed", "subsystems_init",
    "runtime_start", "run_loop", "shutdown"
};
const char *particle_sim_stage_name(ParticleSimStage stage) {
    return (unsigned)stage < PS_STAGE_COUNT ? names[stage] : "invalid";
}
static int particle_sim_app_bootstrap(ParticleSimApp *app, int argc, char **argv) {
    if (argc == 1) { app->mode = 0; return 0; }
    if (argc != 2 || !argv || !argv[1]) return 2;
    if (!strcmp(argv[1], "--help")) app->mode = 0;
    else if (!strcmp(argv[1], "--capabilities")) app->mode = 1;
    else if (!strcmp(argv[1], "--lifecycle-proof")) app->mode = 2;
    else if (!strcmp(argv[1], "--request")) app->mode = 3;
    else if (!strcmp(argv[1], "--agent-stdio")) app->mode = 4;
    else return 2;
    return 0;
}
static int particle_sim_app_config_load(ParticleSimApp *app) {
    (void)app; /* No configuration or filesystem input admitted in P0.1. */
    return 0;
}
static int particle_sim_app_state_seed(ParticleSimApp *app) {
    app->state_seeded = 1; return 0;
}
static int particle_sim_app_subsystems_init(ParticleSimApp *app) {
    return app->state_seeded ? 0 : 1; /* No UI/solver subsystem yet. */
}
static int particle_sim_app_run_loop(ParticleSimApp *app, FILE *output) {
    if (!app->runtime || !app->runtime->started) return 1;
    if (app->mode >= 3) app->command_status = ps_transport(&app->runtime->session, stdin, output, app->mode == 4);
    return 0;
}
static void particle_sim_app_shutdown(ParticleSimApp *app) {
    particle_sim_runtime_destroy(&app->runtime);
    app->state_seeded = 0;
    app->shutdown_count++;
}
int particle_sim_lifecycle(ParticleSimApp *app, int argc, char **argv,
                           int fail_before, FILE *output) {
    if (!app || !output || app->runtime || app->trace_count || app->shutdown_count ||
        fail_before < -1 || fail_before >= PS_SHUTDOWN) return 2;
    int status = 0;
    app->error_stage = -1;
    for (int stage = PS_BOOTSTRAP; stage < PS_SHUTDOWN; ++stage) {
        app->trace[app->trace_count++] = (ParticleSimStage)stage;
        if (stage == fail_before) status = 1;
        else switch (stage) {
            case PS_BOOTSTRAP: status = particle_sim_app_bootstrap(app, argc, argv); break;
            case PS_CONFIG_LOAD: status = particle_sim_app_config_load(app); break;
            case PS_STATE_SEED: status = particle_sim_app_state_seed(app); break;
            case PS_SUBSYSTEMS_INIT: status = particle_sim_app_subsystems_init(app); break;
            case PS_RUNTIME_START:
                app->runtime = particle_sim_runtime_start();
                status = app->runtime ? 0 : 1; break;
            case PS_RUN_LOOP: status = particle_sim_app_run_loop(app, output); break;
            default: status = 1; break;
        }
        if (status) { app->error_stage = stage; break; }
    }
    app->trace[app->trace_count++] = PS_SHUTDOWN;
    particle_sim_app_shutdown(app);
    if (status) {
        if (fprintf(output, "{\"ok\":false,\"error\":\"lifecycle_refused\",\"stage\":\"%s\",\"resources_released\":true}\n",
                    particle_sim_stage_name((ParticleSimStage)app->error_stage)) < 0) return 3;
    } else if (app->mode == 1) {
        if (fputs(ps_capabilities(), output) == EOF || fputc('\n', output) == EOF) return 3;
    } else if (app->mode == 2) {
        if (fputs("{\"ok\":true,\"stages\":[", output) == EOF) return 3;
        for (unsigned i = 0; i < app->trace_count; ++i)
            if (fprintf(output, "%s\"%s\"", i ? "," : "", particle_sim_stage_name(app->trace[i])) < 0) return 3;
        if (fputs("],\"shutdown_count\":1,\"resources_released\":true}\n", output) == EOF) return 3;
    } else if (app->mode >= 3) return app->command_status;
    else if (fputs("Particle Sim P1b headless foundation\nUsage: particle_sim [--help|--capabilities|--lifecycle-proof|--request|--agent-stdio]\nClock-only or independent gravity particles and artifact persistence; fixed planes; no pair contacts or airflow.\n", output) == EOF) return 3;
    return fflush(output) == EOF ? 3 : status;
}
int particle_sim_app_main(int argc, char **argv) {
    ParticleSimApp app = {0};
    return particle_sim_lifecycle(&app, argc, argv, -1, stdout);
}
