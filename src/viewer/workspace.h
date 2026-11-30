#ifndef PS_WORKSPACE_H
#define PS_WORKSPACE_H
#include "../workbench/workbench.h"
#include "kit_ui_text_edit.h"
#include "../recording/recording.h"
#define PS_LIBRARY_COUNT 74u
#define PS_WORKSPACE_CONTROLS 128u
typedef struct {unsigned bank,index;const PsCorpusEntry *entry;int result;char root[PS_PATH_BYTES];} PsLibraryItem;
typedef struct {
 PsRecording *recording;unsigned record_cursor;int record_view;char record_path[PS_PATH_BYTES];
 PsLibraryItem items[PS_LIBRARY_COUNT];unsigned count,selected,filter,page,tab;
 int active,failed,search_focus,files,show_bounds,follow;
 int pending_open,pending_result,record_current;unsigned loaded_index,story;
 char overlay[32][180];double frame_lo[3],frame_hi[3];long double elapsed;
 unsigned speed;char search[96],loaded[128];KitUiTextEdit search_edit;KitUiTextPresentation search_view;
 KitRenderRect search_bounds,timeline;KitUiInteractionControl controls[PS_WORKSPACE_CONTROLS];unsigned control_count;
 char labels[PS_WORKSPACE_CONTROLS][160],status[512],detail[6000],history[256],scope[256];
} PsWorkspace;
struct PsAttachment;
const char *ps_library_description(const PsLibraryItem *);
const PsRecordFrame *ps_workspace_record_frame(const struct PsAttachment *);
unsigned ps_workspace_display_count(const struct PsAttachment *);
const PsParticle *ps_workspace_display_body(const struct PsAttachment *,unsigned);
const PsWorld *ps_workspace_display_world(const struct PsAttachment *);
uint64_t ps_workspace_sample(const struct PsAttachment *);
int ps_workspace_seek(struct PsAttachment *,uint64_t);
int ps_workspace_record_action(struct PsAttachment *,unsigned);
const char *ps_workspace_open_recording(struct PsAttachment *,const char *);
void ps_workspace_recording_text(struct PsAttachment *);
int ps_workspace_dialog(char *,unsigned,int,int);
void ps_workspace_story(struct PsAttachment *);
int ps_workspace_overlay(struct PsAttachment *,KitRenderFrame *);
void ps_workspace_state_text(struct PsAttachment *);
double ps_workspace_speed(const struct PsAttachment *);
void ps_workspace_auto_record(struct PsAttachment *);
void ps_workspace_init(struct PsAttachment *);
unsigned ps_library_matches(const PsWorkspace *,unsigned *,unsigned);
int ps_library_open(struct PsAttachment *,unsigned,int);
int ps_workspace_pause(struct PsAttachment *);
int ps_workspace_pump(struct PsAttachment *,uint64_t);
void ps_workspace_history(const struct PsAttachment *,uint64_t *,uint64_t *);
void ps_workspace_follow(struct PsAttachment *);
void ps_workspace_fit(struct PsAttachment *);
int ps_workspace_layout(struct PsAttachment *,int,int);
void ps_workspace_action(struct PsAttachment *,unsigned);
int ps_workspace_event(struct PsAttachment *,const SDL_Event *);
int ps_workspace_render(struct PsAttachment *,KitRenderContext *,KitRenderCommandBuffer *);
int ps_recording_smoke(struct PsAttachment *,const char *,char [64]);
int ps_workspace_smoke(struct PsAttachment *,int,const char *);
#endif
