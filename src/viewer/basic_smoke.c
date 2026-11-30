/* Actual native workspace routing and representative visual states. */
#include "attachment.h"
#include <stdio.h>
#include <string.h>
static int click(PsAttachment *a,unsigned action){
 if(!ps_attachment_layout(a,a->width,a->height))return 0;
 for(unsigned i=0;i<a->workspace.control_count;i++){KitUiSurfaceKey key;KitUiInteractionControl *b=&a->workspace.controls[i];if(!kit_ui_surface_key(&a->surface,b->id,&key)||key.value!=action)continue;if(!b->enabled)return 0;SDL_Event e={0};e.type=SDL_MOUSEBUTTONDOWN;e.button.button=SDL_BUTTON_LEFT;e.button.x=(int)b->bounds.x+10;e.button.y=(int)b->bounds.y+10;ps_attachment_event(a,&e);e.type=SDL_MOUSEBUTTONUP;ps_attachment_event(a,&e);return 1;}return 0;
}
int ps_basic_smoke(PsAttachment *a,char tag[64]){
 static unsigned item=64,phase=0;PsWorkspace *u=&a->workspace;PsClock *c=&a->workbench->session->clock;tag[0]=0;
 if(item<=69){
  if(phase==0){if(!click(a,30)||!click(a,1000+item)||u->selected!=item||u->active||c->completed_steps)return -1;snprintf(tag,64,"%u-initial",item);phase=1;return 0;}
  if(phase==1){if(!click(a,2)||c->completed_steps!=1)return -1;snprintf(tag,64,"%u-first",item);phase=2;return 0;}
  if(phase==2){if(!click(a,1)||!u->active)return -1;phase=3;return 0;}
  if(phase==3){uint64_t at=item==65?100:item==66||item==67?50:item==68?100:500;if(c->completed_steps<at)return 0;if(u->active&&!click(a,1))return -1;snprintf(tag,64,"%u-middle",item);phase=4;return 0;}
  if(phase==4){if(c->completed_steps<c->total_steps&&!click(a,1))return -1;phase=5;return 0;}
  if(phase==5){if(u->active)return 0;if(u->failed||c->completed_steps!=c->total_steps)return -1;snprintf(tag,64,"%u-end",item);phase=6;return 0;}
  item++;phase=0;return 0;
 }
 if(item==70){if(!click(a,33)||!click(a,1070)||!u->record_view)return -1;snprintf(tag,64,"recording-library");item++;return 0;}
 if(item==71){if(!click(a,34))return -1;u->search[0]=0;snprintf(u->search,sizeof(u->search),"Bounce");if(!click(a,1013)||!click(a,20)||!a->workbench->session->replay)return -1;uint64_t first,last;ps_workspace_history(a,&first,&last);if(!first||a->viewer.sample!=first)return -1;snprintf(tag,64,"partial-reference");item++;return 0;}
 if(item==72){if(!click(a,30))return -1;u->search[0]=0;if(!click(a,1065))return -1;snprintf(tag,64,"ready-gravity");item++;return 0;}
 return 1;
}
