#ifndef PS_FORM_UI_H
#define PS_FORM_UI_H
#include "../workbench/workbench.h"
#include "kit_ui_text_edit_sdl.h"
#include "kit_ui_text_presentation.h"
#define PS_FORM_PAGE_ROWS 9u
typedef struct {
    KitUiTextEdit edits[PS_FORM_FIELDS+1];
    KitUiTextPresentation views[PS_FORM_PAGE_ROWS+1];
    KitRenderRect bounds[PS_FORM_PAGE_ROWS+1];
    int active,show_draft;
    unsigned page;
    char caption[256];
} PsFormUi;
struct PsAttachment;
int ps_form_ui_init(struct PsAttachment *a);
void ps_form_ui_blur(struct PsAttachment *a);
int ps_form_ui_event(struct PsAttachment *a,const SDL_Event *event);
int ps_form_ui_render(struct PsAttachment *a,KitRenderFrame *frame);
void ps_form_ui_layout(struct PsAttachment *a);
#endif
