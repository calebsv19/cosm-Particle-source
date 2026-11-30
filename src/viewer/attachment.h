#ifndef PS_ATTACHMENT_H
#define PS_ATTACHMENT_H
#include "model.h"
#include "../workbench/bead_run.h"
#include "form_ui.h"
#include "kit_ui_surface.h"
#include "kit_ui_interaction_sdl.h"
#include "kit_ui_window_sdl.h"
#include "kit_ui_text_presentation.h"
#include "workspace.h"
#define PS_UI_BUTTONS 26u
#define PS_UI_COMMANDS 32768u
typedef struct PsAttachment {
    PsViewer viewer;
    PsWorkspace workspace;
    int workspace_mode;
    PsBeadRun bead_run;
    int bead_mode,bead_details;
    PsWorkbench *workbench;
    PsFormUi form;
    KitUiSurface surface;
    KitUiInteractionControl buttons[PS_UI_BUTTONS];
    KitUiContext ui;
    KitRenderRect canvas,inspector;
    KitUiWindowState window;
    KitUiTextPresentation presentation;
    char example_caption[256];
    char clock_caption[256],summary[6000],notice[256],captions[PS_TRACK_CAP][96];
    float scroll;
    int width,height,dragging;
} PsAttachment;
const char *ps_attachment_label(const PsAttachment *a,unsigned i);
const char *ps_attachment_open(PsAttachment *a,const char *path);
int ps_attachment_layout(PsAttachment *a,int width,int height);
void ps_attachment_action(PsAttachment *a,unsigned action);
void ps_attachment_event(PsAttachment *a,const SDL_Event *event);
int ps_attachment_render(PsAttachment *a,KitRenderContext *render,KitRenderCommandBuffer *commands);
int ps_bead_view_render(PsAttachment *,KitRenderContext *,KitRenderCommandBuffer *);
void ps_bead_view_fit(PsAttachment *);
#endif
