#include "attachment.h"
#include <stdio.h>
#include <string.h>
static void click(PsAttachment *a,unsigned index){SDL_Event e={0};e.type=SDL_MOUSEBUTTONDOWN;e.button.button=SDL_BUTTON_LEFT;e.button.x=(int)a->buttons[index].bounds.x+15;e.button.y=(int)a->buttons[index].bounds.y+15;ps_attachment_event(a,&e);e.type=SDL_MOUSEBUTTONUP;ps_attachment_event(a,&e);}
static void input(PsAttachment *a,unsigned field,const char *value){
    if(field<PS_FORM_FIELDS){a->form.page=field/PS_FORM_PAGE_ROWS;a->form.show_draft=1;}
    (void)ps_attachment_layout(a,a->width,a->height);
    unsigned row=field==PS_FORM_FIELDS?PS_FORM_PAGE_ROWS:field%PS_FORM_PAGE_ROWS;
    SDL_Event event={0};event.type=SDL_MOUSEBUTTONDOWN;event.button.button=SDL_BUTTON_LEFT;event.button.x=(int)a->form.bounds[row].x+10;event.button.y=(int)a->form.bounds[row].y+10;ps_attachment_event(a,&event);
    event.type=SDL_MOUSEBUTTONUP;ps_attachment_event(a,&event);event.type=SDL_KEYDOWN;event.key.keysym.sym=SDLK_a;event.key.keysym.mod=KMOD_GUI;ps_attachment_event(a,&event);
    size_t n=strlen(value);for(size_t offset=0;offset<n;){event=(SDL_Event){0};event.type=SDL_TEXTINPUT;size_t amount=n-offset;if(amount>30)amount=30;memcpy(event.text.text,value+offset,amount);event.text.text[amount]=0;ps_attachment_event(a,&event);offset+=amount;}
    event=(SDL_Event){0};event.type=SDL_KEYDOWN;event.key.keysym.sym=SDLK_RETURN;ps_attachment_event(a,&event);
}

static int text_proof(PsAttachment *a){
    unsigned long long revision=a->workbench->session->revision;
    input(a,0,"Draft αβ");if(strcmp(a->workbench->fields[0],"Draft αβ"))return 0;
    SDL_Event e={0};e.type=SDL_MOUSEBUTTONDOWN;e.button.button=SDL_BUTTON_LEFT;e.button.x=(int)a->form.bounds[0].x+10;e.button.y=(int)a->form.bounds[0].y+10;ps_attachment_event(a,&e);
    e=(SDL_Event){0};e.type=SDL_KEYDOWN;e.key.keysym.sym=SDLK_TAB;ps_attachment_event(a,&e);if(a->form.active!=1)return 0;
    e.key.keysym.mod=KMOD_SHIFT;ps_attachment_event(a,&e);if(a->form.active!=0)return 0;
    e=(SDL_Event){0};e.type=SDL_TEXTEDITING;strcpy(e.edit.text,"x");e.edit.length=1;ps_attachment_event(a,&e);
    e=(SDL_Event){0};e.type=SDL_KEYDOWN;e.key.keysym.sym=SDLK_ESCAPE;ps_attachment_event(a,&e);if(a->form.edits[0].composition[0])return 0;ps_attachment_event(a,&e);if(a->form.active!=-1)return 0;
    char full[PS_FORM_BYTES];memset(full,'A',sizeof(full)-1);full[sizeof(full)-1]=0;input(a,0,full);
    e=(SDL_Event){0};e.type=SDL_MOUSEBUTTONDOWN;e.button.button=SDL_BUTTON_LEFT;e.button.x=(int)a->form.bounds[0].x+10;e.button.y=(int)a->form.bounds[0].y+10;ps_attachment_event(a,&e);
    e=(SDL_Event){0};e.type=SDL_KEYDOWN;e.key.keysym.sym=SDLK_END;ps_attachment_event(a,&e);
    e=(SDL_Event){0};e.type=SDL_TEXTINPUT;strcpy(e.text.text,"X");ps_attachment_event(a,&e);if(strcmp(full,a->workbench->fields[0]))return 0;
    input(a,0,"Qualified draft α");return a->workbench->session->revision==revision;
}

int ps_workbench_smoke_step(PsAttachment *a,int stage,const char *capture){
    PsWorkbench *w=a->workbench;char path[PS_PATH_BYTES];
    if(stage==1){click(a,7);click(a,8);click(a,9);if(!w->session->has_experiment||!w->session->clock.world.plane_count)return 0;}
    if(stage==3){unsigned long long revision=w->session->revision;input(a,9,"0");click(a,9);if(w->session->revision!=revision)return 0;input(a,9,"0.25");click(a,8);click(a,9);if(w->session->revision==revision)return 0;}
    if(stage==4&&!text_proof(a))return 0;
    if(stage==5){input(a,5,"25");click(a,11);if(w->session->clock.completed_steps!=25||!w->session->clock.running)return 0;}
    if(stage==8){if(w->session->clock.completed_steps!=25)return 0;click(a,12);click(a,10);if(w->session->clock.completed_steps!=50||w->session->clock.running)return 0;}
    if(stage==10){snprintf(path,sizeof(path),"%s.scenario.psa",capture);input(a,PS_FORM_FIELDS,path);click(a,17);if(strncmp(w->notice,"Accepted",8))return 0;}
    if(stage==12){snprintf(path,sizeof(path),"%s.checkpoint.psa",capture);input(a,PS_FORM_FIELDS,path);click(a,18);if(strncmp(w->notice,"Accepted",8))return 0;}
    if(stage==14){click(a,13);if(w->session->clock.completed_steps)return 0;snprintf(path,sizeof(path),"%s.checkpoint.psa",capture);input(a,PS_FORM_FIELDS,path);click(a,16);if(w->session->clock.completed_steps!=50||w->session->replay)return 0;}
    if(stage==16){input(a,5,"500");click(a,11);snprintf(path,sizeof(path),"%s.result.psa",capture);input(a,PS_FORM_FIELDS,path);click(a,19);if(strncmp(w->notice,"Accepted",8))return 0;}
    if(stage==18){click(a,16);if(!w->session->replay||a->viewer.live)return 0;unsigned long long rev=w->session->revision;click(a,10);if(w->session->revision!=rev)return 0;}
    if(stage==20){click(a,7);click(a,9);if(w->session->replay)return 0;input(a,5,"100");click(a,11);click(a,12);}
    if(stage==22){SDL_Event e={0};input(a,0,"Keep draft");e.type=SDL_WINDOWEVENT;e.window.event=SDL_WINDOWEVENT_FOCUS_LOST;ps_attachment_event(a,&e);if(a->form.active!=-1)return 0;}
    if(stage==24){a->form.show_draft=1;a->form.page=0;}
    if(stage==27){input(a,0,"A long draft name to exercise shorter preset rebinding");click(a,7);input(a,0,"Short name");if(strcmp(w->fields[0],"Short name"))return 0;}
    if(stage==30){a->form.show_draft=0;click(a,0);}
    if(stage==40){
        char proof[512];int n=snprintf(proof,sizeof(proof),"{\"checkpoint\":\"P3b\",\"passed\":true,\"ticks\":\"%llu\",\"steps\":\"%llu\",\"revision\":\"%llu\",\"live_copied_view\":true,\"explicit_batches\":true,\"forms_and_persistence\":true}\n",(unsigned long long)w->session->clock.now.ticks,(unsigned long long)w->session->clock.completed_steps,w->session->revision);
        snprintf(path,sizeof(path),"%s.proof.json",capture);PsPublication receipt;if(n<=0||ps_file_write_new(path,proof,(size_t)n,&receipt,0))return 0;
    }
    return 1;
}
