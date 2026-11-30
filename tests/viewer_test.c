#include "../src/viewer/model.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
int main(int argc,char **argv){
    assert(argc==3);PsViewer v={0};char text[6000],digest[65],after[65];
    assert(!ps_viewer_open(&v,argv[1]));assert(v.snapshot);assert(!v.snapshot->clock.running);
    assert(ps_viewer_summary(&v,text,sizeof(text)));assert(strstr(text,"Stored final-state accounting"));
    assert(ps_digest(v.snapshot,sizeof(*v.snapshot),digest));PsSnapshot *identity=v.snapshot;
    assert(ps_viewer_open(&v,argv[2]));assert(v.snapshot==identity);assert(ps_digest(v.snapshot,sizeof(*v.snapshot),after));assert(!strcmp(digest,after));
    uint64_t first=v.snapshot->clock.completed_steps+1-v.snapshot->clock.count;
    assert(ps_viewer_sample(&v,first));if(first)assert(!ps_viewer_sample(&v,first-1));assert(!ps_viewer_sample(&v,v.snapshot->clock.completed_steps+1));
    PsObservation o;assert(ps_clock_observe(&v.snapshot->clock,v.snapshot->clock.generation,v.sample,&o));assert(o.time.ticks==v.sample*v.snapshot->experiment.step_ticks);
    double origin[3]={v.camera.target.x,v.camera.target.y,v.camera.target.z},xy[2];ps_viewer_project(&v,origin,800,600,xy);assert(fabs(xy[0]-400)<1e-10&&fabs(xy[1]-300)<1e-10);
    CoreViewport3DCommand cmd={0};cmd.kind=CORE_VIEWPORT3D_COMMAND_ORBIT;cmd.value.orbit.azimuth_delta_rad=.4;assert(core_viewport3d_apply(&v.camera,&cmd,&v.camera).code==CORE_OK);
    cmd.kind=CORE_VIEWPORT3D_COMMAND_PAN;cmd.value.pan.screen_dx=20;cmd.value.pan.screen_dy=-30;assert(core_viewport3d_apply(&v.camera,&cmd,&v.camera).code==CORE_OK);
    cmd.kind=CORE_VIEWPORT3D_COMMAND_ZOOM;cmd.value.zoom.factor=2;cmd.value.zoom.anchor_offset_x=0;cmd.value.zoom.anchor_offset_y=0;assert(core_viewport3d_apply(&v.camera,&cmd,&v.camera).code==CORE_OK);
    assert(ps_digest(v.snapshot,sizeof(*v.snapshot),after));assert(!strcmp(digest,after));
    PsTrajectory *t=calloc(1,sizeof(*t));assert(t);t->count=2;t->total=300;t->first=255;t->entries[255].sample=100;t->entries[0].sample=103;
    assert(ps_viewer_entry(t,100)==&t->entries[255]);assert(!ps_viewer_entry(t,101));assert(ps_viewer_entry(t,103)==&t->entries[0]);free(t);
    if(v.snapshot->clock.particles.count){v.selected=v.snapshot->clock.particles.live[0].id;assert(ps_viewer_sample(&v,v.snapshot->clock.completed_steps));assert(ps_viewer_summary(&v,text,sizeof(text)));assert(strstr(text,"position m:"));}
    ps_viewer_close(&v);ps_viewer_close(&v);assert(!v.snapshot);puts("PASS viewer: copied snapshot, refusal preservation, exact time/range, projection, camera immutability, sparse/ring history, selection, teardown");return 0;
}
