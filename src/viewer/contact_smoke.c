/* Bounded engineering proof only. Reuses shared event routing and dispatcher. */
#include "attachment.h"
#include <stdio.h>
#include <string.h>
static void click(PsAttachment *a,unsigned i){SDL_Event e={0};e.type=SDL_MOUSEBUTTONDOWN;e.button.button=SDL_BUTTON_LEFT;e.button.x=(int)a->buttons[i].bounds.x+15;e.button.y=(int)a->buttons[i].bounds.y+15;ps_attachment_event(a,&e);e.type=SDL_MOUSEBUTTONUP;ps_attachment_event(a,&e);}
static int input(PsAttachment *a,unsigned field,const char *value){
    if(field<PS_FORM_FIELDS){a->form.page=field/PS_FORM_PAGE_ROWS;a->form.show_draft=1;}
    if(!ps_attachment_layout(a,a->width,a->height))return 0;
    unsigned row=field==PS_FORM_FIELDS?PS_FORM_PAGE_ROWS:field%PS_FORM_PAGE_ROWS;
    SDL_Event e={0};e.type=SDL_MOUSEBUTTONDOWN;e.button.button=SDL_BUTTON_LEFT;e.button.x=(int)a->form.bounds[row].x+10;e.button.y=(int)a->form.bounds[row].y+10;ps_attachment_event(a,&e);e.type=SDL_MOUSEBUTTONUP;ps_attachment_event(a,&e);
    e=(SDL_Event){0};e.type=SDL_KEYDOWN;e.key.keysym.sym=SDLK_a;e.key.keysym.mod=KMOD_GUI;ps_attachment_event(a,&e);
    for(size_t off=0;off<strlen(value);){e=(SDL_Event){0};e.type=SDL_TEXTINPUT;size_t n=strlen(value)-off;if(n>30)n=30;memcpy(e.text.text,value+off,n);e.text.text[n]=0;ps_attachment_event(a,&e);off+=n;}
    e=(SDL_Event){0};e.type=SDL_KEYDOWN;e.key.keysym.sym=SDLK_RETURN;ps_attachment_event(a,&e);
    return !strcmp(field==PS_FORM_FIELDS?a->workbench->path:a->workbench->fields[field],value);
}
int ps_contact_smoke_step(PsAttachment *a,int stage,const char *capture){
    PsWorkbench *w=a->workbench;char path[PS_PATH_BYTES];
    if(stage==1){for(unsigned i=0;i<3;i++)click(a,7);click(a,8);click(a,9);if(!w->session->clock.world.contact.enabled)return 0;}
    if(stage==3){click(a,21);if(w->body!=1||!input(a,30,"1"))return 0;click(a,9);if(w->session->experiment.physical.initial[1].omega[2]!=1)return 0;}
    if(stage==5){uint64_t rev=w->session->revision;if(!input(a,31,"0"))return 0;click(a,9);if(w->session->revision!=rev)return 0;click(a,20);}
    if(stage==6){snprintf(path,sizeof(path),"%s.scenario.psa",capture);if(!input(a,PS_FORM_FIELDS,path))return 0;click(a,17);if(strncmp(w->notice,"Accepted",8))return 0;}
    if(stage==7){if(!input(a,5,"25"))return 0;click(a,11);if(w->session->clock.completed_steps!=25||!w->session->clock.running)return 0;}
    if(stage==9){if(w->session->clock.completed_steps!=25)return 0;click(a,12);snprintf(path,sizeof(path),"%s.checkpoint.psa",capture);if(!input(a,PS_FORM_FIELDS,path))return 0;click(a,18);if(strncmp(w->notice,"Accepted",8))return 0;}
    if(stage==12){click(a,10);if(w->session->clock.completed_steps!=50)return 0;}
    if(stage==14){snprintf(path,sizeof(path),"%s.checkpoint.psa",capture);if(!input(a,PS_FORM_FIELDS,path))return 0;click(a,16);if(w->session->clock.completed_steps!=25)return 0;}
    if(stage==16){if(!input(a,5,"1024"))return 0;click(a,11);if(w->session->clock.completed_steps!=200||w->session->clock.running)return 0;}
    if(stage==18){snprintf(path,sizeof(path),"%s.result.psa",capture);if(!input(a,PS_FORM_FIELDS,path))return 0;click(a,19);if(strncmp(w->notice,"Accepted",8))return 0;}
    if(stage==20){click(a,16);if(!w->session->replay)return 0;uint64_t rev=w->session->revision;click(a,10);if(w->session->revision!=rev)return 0;click(a,6);a->form.show_draft=0;}
    if(stage==24){snprintf(path,sizeof(path),"%s.scenario.psa",capture);if(!input(a,PS_FORM_FIELDS,path))return 0;click(a,16);click(a,13);if(w->session->clock.completed_steps)return 0;a->form.show_draft=1;a->form.page=3;}
    if(stage==36){snprintf(path,sizeof(path),"%s.result.psa",capture);if(!input(a,PS_FORM_FIELDS,path))return 0;click(a,16);click(a,6);a->form.show_draft=0;click(a,0);}
    if(stage==37){KitUiScrollResult scroll=kit_ui_eval_scroll(a->inspector,a->scroll,a->presentation.content_height,-30);a->scroll=scroll.offset_y;}
    if(stage==40){char proof[512];int n=snprintf(proof,sizeof(proof),"{\"checkpoint\":\"P4f\",\"passed\":true,\"steps\":\"%llu\",\"contact_profile\":true,\"spin_forms\":true,\"resume\":true,\"frozen\":true,\"render_does_not_advance\":true}\n",(unsigned long long)w->session->clock.completed_steps);snprintf(path,sizeof(path),"%s.proof.json",capture);PsPublication receipt;if(n<=0||ps_file_write_new(path,proof,(size_t)n,&receipt,0))return 0;}
    return 1;
}
