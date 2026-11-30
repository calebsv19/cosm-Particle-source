/* Native engineering proof through existing shared interaction/render owners. */
#include "attachment.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static char owner_hash[65];
static void click(PsAttachment *a,unsigned i){SDL_Event e={0};e.type=SDL_MOUSEBUTTONDOWN;e.button.button=SDL_BUTTON_LEFT;e.button.x=(int)a->buttons[i].bounds.x+12;e.button.y=(int)a->buttons[i].bounds.y+12;ps_attachment_event(a,&e);e.type=SDL_MOUSEBUTTONUP;ps_attachment_event(a,&e);}
static void select_name(PsAttachment *a,const char *name){for(unsigned i=0;i<PS_FRICTIONAL_CASES&&strcmp(ps_workbench_selected_entry(a->workbench)->name,name);i++)click(a,23);}
int ps_p7d_smoke_step(PsAttachment *a,int stage,const char *capture){
 PsWorkbench *w=a->workbench;PsSession *s=w->session;char hash[65];
 if(w->dynamic_corpus!=2||!ps_digest(s,sizeof(*s),hash)||(stage&&strcmp(hash,owner_hash)))return 0;
 if(stage>=1&&stage<=18){
  if(w->example!=(unsigned)stage-1)return 0;
  click(a,24);if(s->clock.completed_steps||s->replay)return 0;
  strcpy(w->fields[5],"1");click(a,10);if(s->clock.completed_steps!=1)return 0;
  click(a,25);if(!s->replay||s->clock.completed_steps!=s->clock.total_steps)return 0;
  if(stage==18)a->form.show_draft=1;
  click(a,23);
 }
 if(stage==30){
  click(a,24);PsSession *saved=malloc(sizeof(*saved));if(!saved)return 0;*saved=*s;
  strcpy(w->fields[5],"1");click(a,10);int ok=strstr(w->notice,"coulomb_support_unqualified")&&strstr(w->notice,"kept step 0")&&!memcmp(saved,s,sizeof(*s));free(saved);if(!ok)return 0;a->form.show_draft=0;
 }
 if(stage==33){select_name(a,"arrival_on_supported_oblique");click(a,24);strcpy(w->fields[5],"13");click(a,11);if(!s->clock.running||s->clock.completed_steps!=13)return 0;click(a,12);if(s->clock.running)return 0;}
 if(stage==34){int n=snprintf(w->path,sizeof(w->path),"%s.checkpoint.psa",capture);if(n<0||n>=(int)sizeof(w->path))return 0;click(a,18);if(strncmp(w->notice,"Accepted",8))return 0;click(a,13);if(s->clock.completed_steps)return 0;click(a,16);if(s->clock.completed_steps!=13)return 0;}
 if(stage==36){click(a,25);a->viewer.selected=s->clock.particles.live[0].id;a->form.show_draft=0;}
 if(stage==37){KitUiScrollResult scroll=kit_ui_eval_scroll(a->inspector,a->scroll,a->presentation.content_height,-18);a->scroll=scroll.offset_y;}
 if(stage==44){char path[PS_PATH_BYTES];int n=snprintf(path,sizeof(path),"%s.proof.json",capture);const char *proof="{\"checkpoint\":\"P7d\",\"passed\":true,\"qualified_examples\":18,\"shared_event_catalogue\":true,\"frozen_results\":true,\"checkpoint_resume\":true,\"refusal_last_accepted_and_recovery\":true,\"whole_owner_unchanged_between_actions\":true}\n";PsPublication receipt;if(n<0||n>=(int)sizeof(path)||ps_file_write_new(path,proof,strlen(proof),&receipt,0))return 0;}
 return ps_digest(s,sizeof(*s),owner_hash);
}
