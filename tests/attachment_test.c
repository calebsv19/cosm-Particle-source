#include "../src/viewer/attachment.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
static void pointer(PsAttachment *a,Uint32 type,int x,int y){SDL_Event e={0};e.type=type;e.button.button=SDL_BUTTON_LEFT;e.button.x=x;e.button.y=y;ps_attachment_event(a,&e);}
int main(int argc,char **argv){
    assert(argc==3);PsAttachment *a=calloc(1,sizeof(*a));assert(a);assert(ps_attachment_layout(a,1240,800));
    assert(!ps_attachment_open(a,argv[1]));assert(ps_attachment_layout(a,1240,800));
    char before[65],after[65];assert(ps_digest(a->viewer.snapshot,sizeof(*a->viewer.snapshot),before));
    uint64_t latest=a->viewer.sample;pointer(a,SDL_MOUSEBUTTONDOWN,140,30);assert(a->viewer.sample==latest);pointer(a,SDL_MOUSEBUTTONUP,140,30);
    uint64_t first=a->viewer.snapshot->clock.completed_steps+1-a->viewer.snapshot->clock.count;assert(a->viewer.sample==first);
    pointer(a,SDL_MOUSEBUTTONDOWN,460,30);pointer(a,SDL_MOUSEBUTTONUP,900,80);assert(a->viewer.sample==first);
    pointer(a,SDL_MOUSEBUTTONDOWN,460,30);SDL_Event cancel={0};cancel.type=SDL_WINDOWEVENT;cancel.window.event=SDL_WINDOWEVENT_FOCUS_LOST;ps_attachment_event(a,&cancel);pointer(a,SDL_MOUSEBUTTONUP,460,30);assert(a->viewer.sample==first);
    pointer(a,SDL_MOUSEBUTTONDOWN,460,30);pointer(a,SDL_MOUSEBUTTONUP,460,30);assert(a->viewer.sample==latest);
    assert(ps_attachment_open(a,argv[2]));assert(a->viewer.sample==latest);assert(ps_digest(a->viewer.snapshot,sizeof(*a->viewer.snapshot),after));assert(!strcmp(before,after));
    pointer(a,SDL_MOUSEBUTTONDOWN,100,140);SDL_Event motion={0};motion.type=SDL_MOUSEMOTION;motion.motion.x=120;motion.motion.y=150;motion.motion.xrel=20;motion.motion.yrel=10;
    double azimuth=a->viewer.camera.orientation.azimuth_rad;ps_attachment_event(a,&motion);assert(a->viewer.camera.orientation.azimuth_rad!=azimuth);ps_attachment_event(a,&cancel);azimuth=a->viewer.camera.orientation.azimuth_rad;ps_attachment_event(a,&motion);assert(a->viewer.camera.orientation.azimuth_rad==azimuth);
    ps_attachment_action(a,7);if(a->viewer.snapshot->clock.particles.count)assert(a->viewer.selected);
    assert(ps_digest(a->viewer.snapshot,sizeof(*a->viewer.snapshot),after));assert(!strcmp(before,after));
    for(unsigned i=0;i<80;i++){pointer(a,SDL_MOUSEBUTTONDOWN,140,30);pointer(a,SDL_MOUSEBUTTONUP,140,30);assert(a->viewer.sample==first);pointer(a,SDL_MOUSEBUTTONDOWN,460,30);pointer(a,SDL_MOUSEBUTTONUP,460,30);assert(a->viewer.sample==latest);assert(!kit_ui_surface_pending(&a->surface));}
    ps_viewer_close(&a->viewer);free(a);puts("PASS shared UI attachment: release activation, outside-release and focus cancellation, camera cancellation, exact stored samples, failed-open preservation and immutable copied snapshot");return 0;
}
