/* Source-native whole-run recording acceptance through the normal workspace controls. */
#include "attachment.h"
#include <stdio.h>
#include <string.h>
static int click(PsAttachment *a,unsigned action){
 if(!ps_attachment_layout(a,a->width,a->height))return 0;
 for(unsigned i=0;i<a->workspace.control_count;i++){KitUiSurfaceKey key;KitUiInteractionControl *b=&a->workspace.controls[i];if(!kit_ui_surface_key(&a->surface,b->id,&key)||key.value!=action)continue;if(!b->enabled)return 0;
  SDL_Event e={0};e.type=SDL_MOUSEBUTTONDOWN;e.button.button=SDL_BUTTON_LEFT;e.button.x=(int)b->bounds.x+12;e.button.y=(int)b->bounds.y+12;ps_attachment_event(a,&e);e.type=SDL_MOUSEBUTTONUP;ps_attachment_event(a,&e);return 1;
 }return 0;
}
int ps_recording_smoke(PsAttachment *a,const char *prefix,char tag[64]){
 static unsigned phase,case_id,wait;static char held[65];unsigned indices[]={11,13,14,69};PsWorkspace *u=&a->workspace;tag[0]=0;
 if(wait){wait--;return 0;}
 if(phase==0){if(case_id>=4)return 1;if(case_id==3){strcpy(u->search,"three-sphere plastic");u->page=0;}if(u->record_view&&(!click(a,50)||!click(a,54)))return -1;if(!ps_library_open(a,indices[case_id],0)||!click(a,50)||!click(a,51))return -1;u->speed=2;phase=1;return 0;}
 if(phase==1){if(u->active)return 0;if(!u->recording||u->recording->status!=PS_RECORD_COMPLETE||u->recording->count!=2001||!ps_digest(a->workbench->session,sizeof(*a->workbench->session),held)||!click(a,53))return -1;a->viewer.selected=case_id==0?2:1;snprintf(tag,64,"case-%u-start",case_id);wait=2;phase=2;return 0;}
 if(phase==2){if(!ps_workspace_seek(a,case_id==3?500:33))return -1;snprintf(tag,64,"case-%u-detail",case_id);wait=2;phase=3;return 0;}
 if(phase==3&&case_id==3){if(!ps_workspace_seek(a,501)||!click(a,4))return -1;snprintf(tag,64,"case-%u-contact",case_id);wait=2;phase=30;return 0;}
 if(phase==3||phase==30){if(!click(a,14)||u->record_cursor!=2000)return -1;snprintf(tag,64,"case-%u-end",case_id);wait=2;phase=4;return 0;}
 if(phase==4){if(!click(a,3)||!click(a,1))return -1;phase=5;return 0;}
 if(phase==5){if(u->active)return 0;if(u->record_cursor!=2000||!click(a,50))return -1;snprintf(u->record_path,sizeof(u->record_path),"%s-case-%u.psr",prefix,case_id);if(ps_recording_save(u->recording,u->record_path)!=NULL||!click(a,54)||!click(a,50)||ps_workspace_open_recording(a,u->record_path)!=NULL||!u->record_view||!u->recording||u->recording->count!=2001)return -1;char after[65];if(!ps_digest(a->workbench->session,sizeof(*a->workbench->session),after)||strcmp(held,after))return -1;snprintf(tag,64,"case-%u-reopened",case_id);wait=2;phase=6;return 0;}
 if(phase==6){printf("PASS recording native case %u: 2001 accepted states, full seek/replay/save/reopen, live owner unchanged\n",case_id);case_id++;phase=0;return 0;}
 return -1;
}
