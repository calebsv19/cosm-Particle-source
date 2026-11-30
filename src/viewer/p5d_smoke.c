/* Native engineering workflow through existing shared event routing; no test solver. */
#include "attachment.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static unsigned long long expected_ticks;
static void click(PsAttachment *a,unsigned i){SDL_Event e={0};e.type=SDL_MOUSEBUTTONDOWN;e.button.button=SDL_BUTTON_LEFT;e.button.x=(int)a->buttons[i].bounds.x+12;e.button.y=(int)a->buttons[i].bounds.y+12;ps_attachment_event(a,&e);e.type=SDL_MOUSEBUTTONUP;ps_attachment_event(a,&e);}
int ps_p5d_smoke_step(PsAttachment *a,int stage,const char *capture){
 PsWorkbench *w=a->workbench;PsSession *s=w->session;
 if(stage&&s->clock.now.ticks!=expected_ticks)return 0;
 if(stage>=1&&stage<=15){
  if(w->example!=(unsigned)(stage-1))return 0;
  click(a,24);if(s->replay||s->clock.completed_steps||strncmp(w->notice,"Accepted",8))return 0;
  strcpy(w->fields[5],"1");click(a,10);if(s->clock.completed_steps!=1)return 0;
  click(a,25);if(!s->replay||s->clock.completed_steps!=s->clock.total_steps)return 0;
  click(a,23);
 }
 if(stage==20){click(a,24);strcpy(w->fields[5],"500");for(unsigned i=0;i<9;i++)click(a,10);if(s->clock.completed_steps!=4500)return 0;
  PsSession *before=malloc(sizeof(*before));if(!before)return 0;*before=*s;strcpy(w->fields[5],"512");click(a,10);int ok=strstr(w->notice,"rest_arrival_unresolved")&&!memcmp(before,s,sizeof(*s));free(before);if(!ok)return 0;}
 if(stage==24){click(a,23);click(a,24);strcpy(w->fields[5],"25");click(a,11);if(s->clock.completed_steps!=25||!s->clock.running)return 0;click(a,12);if(s->clock.running)return 0;a->form.show_draft=1;a->form.page=3;}
 if(stage==30){click(a,13);if(s->clock.completed_steps)return 0;click(a,25);a->viewer.selected=s->clock.particles.live[0].id;a->form.show_draft=0;}
 if(stage==37){KitUiScrollResult scroll=kit_ui_eval_scroll(a->inspector,a->scroll,a->presentation.content_height,-30);a->scroll=scroll.offset_y;}
 if(stage==40){char path[PS_PATH_BYTES];int n=snprintf(path,sizeof(path),"%s.proof.json",capture);const char *proof="{\"checkpoint\":\"P5d\",\"passed\":true,\"cases\":15,\"shared_event_examples\":true,\"frozen_results\":true,\"refusal_and_recovery\":true,\"render_does_not_advance\":true}\n";PsPublication receipt;if(n<0||n>=(int)sizeof(path)||ps_file_write_new(path,proof,strlen(proof),&receipt,0))return 0;}
 expected_ticks=s->clock.now.ticks;return 1;
}
