#include "attachment.h"
#include <string.h>
static void click(PsAttachment *a,unsigned index){SDL_Event e={0};e.type=SDL_MOUSEBUTTONDOWN;e.button.button=SDL_BUTTON_LEFT;e.button.x=(int)a->buttons[index].bounds.x+12;e.button.y=(int)a->buttons[index].bounds.y+12;ps_attachment_event(a,&e);e.type=SDL_MOUSEBUTTONUP;ps_attachment_event(a,&e);}
int ps_qualification_smoke(PsAttachment *a,int stage){
    PsSession *s=a->workbench->session;
    if(!s->replay||s->clock.particles.count!=PS_PARTICLE_CAP||s->clock.particles.track_count!=PS_TRACK_CAP||!s->clock.world.field.grid.enabled)return 0;
    if(stage==1){click(a,1);click(a,4);click(a,6);a->form.show_draft=0;}
    if(stage==3){unsigned long long revision=s->revision;click(a,10);click(a,11);if(s->revision!=revision)return 0;}
    if(stage==5){click(a,14);click(a,15);click(a,15);if(a->form.page!=2)return 0;click(a,14);}
    if(stage==7){SDL_Event e={0};e.type=SDL_MOUSEBUTTONDOWN;e.button.button=SDL_BUTTON_LEFT;e.button.x=(int)a->canvas.x+50;e.button.y=(int)a->canvas.y+50;ps_attachment_event(a,&e);e.type=SDL_WINDOWEVENT;e.window.event=SDL_WINDOWEVENT_FOCUS_LOST;ps_attachment_event(a,&e);if(a->dragging)return 0;}
    return 1;
}
