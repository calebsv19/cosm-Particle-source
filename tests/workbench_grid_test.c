#include "../src/workbench/workbench.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(int argc,char **argv){
    assert(argc==3);PsWorkbench *w=calloc(1,sizeof(*w));PsViewer *view=calloc(1,sizeof(*view));PsSession *saved=malloc(sizeof(*saved));
    assert(w&&view&&saved&&ps_workbench_init(w,view));
    assert(ps_workbench_open(w,argv[1]));assert(w->session->replay&&!view->live&&w->draft->physical.world.field.grid.enabled);
    char source_id[65];strcpy(source_id,w->draft->physical.world.field.identity);
    assert(!ps_workbench_field_enabled(w,17)&&!ps_workbench_field_enabled(w,20));
    assert(ps_workbench_apply(w,1));assert(ps_workbench_apply(w,0));assert(view->live&&!w->session->replay);
    assert(!strcmp(source_id,w->session->clock.world.field.identity));
    strcpy(w->fields[5],"1");assert(ps_workbench_control(w,"step"));assert(w->session->clock.completed_steps==1);
    assert(!strcmp(source_id,view->snapshot->clock.world.field.identity));
    *saved=*w->session;assert(!ps_workbench_open(w,argv[2]));assert(strstr(w->notice,"checkpoint_engine_mismatch"));assert(!memcmp(saved,w->session,sizeof(*saved)));
    puts("PASS P3b imported PhysicsSim field: frozen open, copied immutable source identity, read-only grid form fields, native validate/replace/step, incompatible historical checkpoint refusal/preservation");
    ps_workbench_close(w);ps_viewer_close(view);free(w);free(view);free(saved);return 0;
}
