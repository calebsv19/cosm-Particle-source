#include "../src/app/lifecycle.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
    char *args[] = {"particle_sim", "--lifecycle-proof", NULL};
    for (int failure = -1; failure < PS_SHUTDOWN; ++failure) {
        ParticleSimApp app = {0};
        FILE *out = tmpfile(); assert(out);
        int result = particle_sim_lifecycle(&app, 2, args, failure, out);
        assert(result == (failure < 0 ? 0 : 1));
        assert(app.shutdown_count == 1 && !app.runtime && !app.state_seeded);
        unsigned stages = failure < 0 ? PS_SHUTDOWN : (unsigned)failure + 1;
        assert(app.trace_count == stages + 1);
        for (unsigned i = 0; i < stages; ++i) assert(app.trace[i] == (ParticleSimStage)i);
        assert(app.trace[stages] == PS_SHUTDOWN);
        assert(app.error_stage == failure);
        fclose(out);
    }
    /* Repeated start/stop catches retained resources under sanitizers. */
    for (unsigned i = 0; i < 100; ++i) {
        ParticleSimApp app = {0}; FILE *out = tmpfile(); assert(out);
        assert(!particle_sim_lifecycle(&app, 2, args, -1, out));
        assert(!app.runtime && app.shutdown_count == 1); fclose(out);
    }
    puts("PASS: normal order, six partial-startup failures, 100 repeated lifecycles");
    return 0;
}
