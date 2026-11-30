/* UI notice only; the dispatcher remains the sole numerical/lifecycle owner. */
#include "workbench.h"
#include <stdio.h>
void ps_workbench_refusal_notice(PsWorkbench *w,const char *op,const char *error){
    if(!w->session->has_experiment){(void)snprintf(w->notice,sizeof(w->notice),"Refused %s: %s",op,error);return;}
    (void)snprintf(w->notice,sizeof(w->notice),"Refused %s: %s | kept step %llu, tick %llu. Load a qualified example to recover.",op,error,(unsigned long long)w->session->clock.completed_steps,(unsigned long long)w->session->clock.now.ticks);
}
