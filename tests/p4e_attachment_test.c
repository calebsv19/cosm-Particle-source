#include "../src/viewer/attachment.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static void click(PsAttachment *a,unsigned i){assert(ps_attachment_layout(a,1240,800));SDL_Event e={0};e.type=SDL_MOUSEBUTTONDOWN;e.button.button=SDL_BUTTON_LEFT;e.button.x=(int)a->buttons[i].bounds.x+15;e.button.y=(int)a->buttons[i].bounds.y+15;ps_attachment_event(a,&e);e.type=SDL_MOUSEBUTTONUP;ps_attachment_event(a,&e);}
static void input(PsAttachment *a,unsigned field,const char *text){
    a->form.page=field/PS_FORM_PAGE_ROWS;a->form.show_draft=1;assert(ps_attachment_layout(a,1240,800));
    SDL_Event e={0};e.type=SDL_MOUSEBUTTONDOWN;e.button.button=SDL_BUTTON_LEFT;e.button.x=(int)a->form.bounds[field%PS_FORM_PAGE_ROWS].x+10;e.button.y=(int)a->form.bounds[field%PS_FORM_PAGE_ROWS].y+10;ps_attachment_event(a,&e);e.type=SDL_MOUSEBUTTONUP;ps_attachment_event(a,&e);assert(a->form.active==(int)field);
    e=(SDL_Event){0};e.type=SDL_KEYDOWN;e.key.keysym.sym=SDLK_a;e.key.keysym.mod=KMOD_GUI;ps_attachment_event(a,&e);
    e=(SDL_Event){0};e.type=SDL_TEXTINPUT;assert(strlen(text)<sizeof(e.text.text));strcpy(e.text.text,text);ps_attachment_event(a,&e);
    e=(SDL_Event){0};e.type=SDL_KEYDOWN;e.key.keysym.sym=SDLK_RETURN;ps_attachment_event(a,&e);assert(a->form.active==-1);
}
int main(void){
    PsAttachment *a=calloc(1,sizeof(*a));PsWorkbench *w=calloc(1,sizeof(*w));assert(a&&w&&ps_workbench_init(w,&a->viewer));a->workbench=w;assert(ps_form_ui_init(a)&&ps_attachment_layout(a,1240,800));
    for(unsigned i=0;i<3;i++)click(a,7);assert(w->preset==4);click(a,8);click(a,9);assert(w->session->has_experiment&&w->session->clock.world.contact.enabled);
    click(a,21);assert(w->body==1);input(a,30,"1.25");click(a,8);click(a,9);assert(w->session->experiment.physical.initial[1].omega[2]==1.25);
    click(a,21);assert(w->body==0);input(a,31,"0");uint64_t rev=w->session->revision;click(a,9);assert(w->session->revision==rev&&strstr(w->notice,"Refused"));
    click(a,20);input(a,25,"0.4");click(a,9);assert(w->session->clock.world.contact.friction==.4);
    input(a,5,"20");click(a,11);assert(w->session->clock.completed_steps==20&&w->session->clock.running);click(a,12);click(a,10);assert(w->session->clock.completed_steps==40&&!w->session->clock.running);
    uint64_t ticks=w->session->clock.now.ticks;for(unsigned i=0;i<20;i++)click(a,15);assert(w->session->clock.now.ticks==ticks&&a->form.page<4);
    click(a,21);assert(w->body==1);assert(!strcmp(w->fields[30],"1.25"));
    ps_workbench_close(w);ps_viewer_close(&a->viewer);free(w);free(a);puts("PASS P4e shared UI events: contact preset, per-sphere spin/quaternion forms, four pages, invalid rollback, bounded run/pause/step; UI-only events never advance time");return 0;
}
