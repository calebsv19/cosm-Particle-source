#ifndef PS_BEAD_RUN_H
#define PS_BEAD_RUN_H
#include "workbench.h"
typedef struct { int active,failed,lagging; unsigned scenario,slow; uint64_t remainder_us,pacing_remainder; } PsBeadRun;
int ps_bead_load_case(PsWorkbench *w,PsBeadRun *run,unsigned scenario);
void ps_bead_speed(PsBeadRun *run);
int ps_bead_load(PsWorkbench *w,PsBeadRun *run);
int ps_bead_start(PsWorkbench *w,PsBeadRun *run);
int ps_bead_pause(PsWorkbench *w,PsBeadRun *run);
int ps_bead_reset(PsWorkbench *w,PsBeadRun *run);
int ps_bead_step(PsWorkbench *w,PsBeadRun *run);
int ps_bead_pump(PsWorkbench *w,PsBeadRun *run,uint64_t elapsed_us);
#endif
