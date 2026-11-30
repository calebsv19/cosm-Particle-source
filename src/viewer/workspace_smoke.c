/* Routed native acceptance of the ordinary workspace. No alternate rendering path. */
#include "attachment.h"
#include <stdio.h>
#include <string.h>
static int click(PsAttachment *a,unsigned action){
 if(!ps_attachment_layout(a,a->width,a->height))return 0;
 for(unsigned i=0;i<a->workspace.control_count;i++){KitUiSurfaceKey key;
  KitUiInteractionControl *b=&a->workspace.controls[i];if(!kit_ui_surface_key(&a->surface,b->id,&key)||key.value!=action)continue;
  if(!b->enabled)return 0;SDL_Event e={0};e.type=SDL_MOUSEBUTTONDOWN;e.button.button=SDL_BUTTON_LEFT;e.button.x=(int)b->bounds.x+12;e.button.y=(int)b->bounds.y+12;ps_attachment_event(a,&e);e.type=SDL_MOUSEBUTTONUP;ps_attachment_event(a,&e);return 1;
 }return 0;
}
int ps_workspace_smoke(PsAttachment *a,int stage,const char *path){
 (void)path;PsWorkspace *u=&a->workspace;PsClock *c=&a->workbench->session->clock;
 if(stage==1){if(u->count!=70||!a->workspace_mode)return 0;}
 if(stage==2){SDL_Event e={0};e.type=SDL_MOUSEBUTTONDOWN;e.button.button=SDL_BUTTON_LEFT;e.button.x=24;e.button.y=84;ps_attachment_event(a,&e);e.type=SDL_TEXTINPUT;strcpy(e.text.text,"bounce");ps_attachment_event(a,&e);unsigned index[70];if(ps_library_matches(u,index,70)!=1||index[0]!=13)return 0;}
 if(stage==3){if(!click(a,1013)||!click(a,19)||c->completed_steps||a->workbench->session->replay)return 0;}
 if(stage==4&&!click(a,1))return 0;
 if(stage==7){if(!click(a,1)||u->active||!c->completed_steps||!click(a,2))return 0;}
 if(stage==9&&!click(a,3))return 0;
 if(stage==12&&!click(a,7))return 0;
 if(stage==14){u->search[0]=0;u->search_focus=0;if(!click(a,6)||!click(a,30)||!click(a,22)||!click(a,1014)||!click(a,19)||!click(a,2)||c->completed_steps!=1)return 0;}
 if(stage==22){if(!click(a,20)||!a->workbench->session->replay||!click(a,3)||!click(a,1))return 0;}
 if(stage==26&&u->active&&!click(a,1))return 0;
 if(stage==30&&!click(a,9))return 0;
 if(stage==32&&!click(a,6))return 0;
 if(stage==40){if(!click(a,32)||!click(a,1020)||!click(a,19)||!click(a,1))return 0;}
 if(stage==48&&(c->completed_steps!=4||u->active))return 0;
 if(stage==50){if(!click(a,33)||!click(a,1052)||!click(a,19)||!click(a,1))return 0;}
 if(stage==64){if(!click(a,1)||c->particles.count!=3)return 0;}
 if(stage==70){if(!click(a,35)||!click(a,1018)||!click(a,19)||!click(a,1))return 0;}
 if(stage==90){if(!u->failed||u->active||!click(a,3)||u->failed)return 0;}
 if(stage==100){if(!click(a,30)||!click(a,1011)||!click(a,19)||!click(a,1))return 0;}
 if(stage==190){if(u->active&&!click(a,1))return 0;if(c->particles.count!=2||u->failed)return 0;}
 return 1;
}
