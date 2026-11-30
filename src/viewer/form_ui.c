#include "attachment.h"
#include "kit_ui_native_text_sdl.h"
#include <stdio.h>
#include <string.h>
static CoreResult measure(void *user,const char *text,float *width){KitRenderTextMetrics m;CoreResult r=kit_ui_measure_text(user,CORE_FONT_ROLE_UI_REGULAR,CORE_FONT_TEXT_SIZE_BASIC,text,&m);*width=m.width_px;return r;}
static int label(KitRenderFrame *f,float x,float y,const char *s){KitRenderTextCommand t={{x,y},s,CORE_FONT_ROLE_UI_REGULAR,CORE_FONT_TEXT_SIZE_BASIC,CORE_THEME_COLOR_TEXT_PRIMARY,{0,0,1,1}};return kit_render_push_text(f,&t).code==CORE_OK;}
int ps_form_ui_init(PsAttachment *a){
    a->form.active=-1;a->form.show_draft=1;
    for(unsigned i=0;i<=PS_FORM_FIELDS;i++)if(kit_ui_text_bind(&a->form.edits[i],i==PS_FORM_FIELDS?a->workbench->path:a->workbench->fields[i],i==PS_FORM_FIELDS?PS_PATH_BYTES:PS_FORM_BYTES,KIT_UI_TEXT_SINGLE_LINE).code!=CORE_OK)return 0;
    return 1;
}
void ps_form_ui_blur(PsAttachment *a){if(a->form.active>=0)kit_ui_text_cancel_composition(&a->form.edits[a->form.active]);a->form.active=-1;SDL_StopTextInput();}
void ps_form_ui_layout(PsAttachment *a){
    float spacing=(a->inspector.height-48)/PS_FORM_PAGE_ROWS;if(spacing>54)spacing=54;
    for(unsigned i=0;i<PS_FORM_PAGE_ROWS;i++)a->form.bounds[i]=(KitRenderRect){a->inspector.x+12,a->inspector.y+48+i*spacing,a->inspector.width-24,25};
    a->form.bounds[PS_FORM_PAGE_ROWS]=(KitRenderRect){582,96,(float)a->width-594,27};
}
static void focus(PsAttachment *a,unsigned field){
    ps_form_ui_blur(a);a->form.active=(int)field;KitUiTextEdit *e=&a->form.edits[field];
    (void)kit_ui_text_bind(e,e->text,e->capacity,KIT_UI_TEXT_SINGLE_LINE);
    (void)kit_ui_text_position(e,strlen(e->text),strlen(e->text));SDL_StartTextInput();a->dragging=0;
}
int ps_form_ui_event(PsAttachment *a,const SDL_Event *event){
    if(!a->workbench)return 0;
    if(event->type==SDL_WINDOWEVENT&&(event->window.event==SDL_WINDOWEVENT_FOCUS_LOST||event->window.event==SDL_WINDOWEVENT_HIDDEN||event->window.event==SDL_WINDOWEVENT_SIZE_CHANGED)){ps_form_ui_blur(a);return 0;}
    if(event->type==SDL_MOUSEBUTTONDOWN&&event->button.button==SDL_BUTTON_LEFT){
        for(unsigned row=0;row<=PS_FORM_PAGE_ROWS;row++){
            unsigned field=row==PS_FORM_PAGE_ROWS?PS_FORM_FIELDS:a->form.page*PS_FORM_PAGE_ROWS+row;
            if(field>PS_FORM_FIELDS||(row<PS_FORM_PAGE_ROWS&&field>=PS_FORM_FIELDS)||(row<PS_FORM_PAGE_ROWS&&(!a->form.show_draft||!ps_workbench_field_enabled(a->workbench,field))))continue;
            if(kit_ui_point_in_rect(a->form.bounds[row],(float)event->button.x,(float)event->button.y)){
                focus(a,field);size_t pos;
                if(kit_ui_text_presentation_hit(&a->form.views[row],(float)event->button.x,(float)event->button.y,measure,&a->ui,&pos).code==CORE_OK)(void)kit_ui_text_position(&a->form.edits[field],pos,pos);
                return 1;
            }
        }
        ps_form_ui_blur(a);
    }
    if(a->form.active<0)return 0;
    if(event->type==SDL_KEYDOWN&&event->key.keysym.sym==SDLK_TAB){
        unsigned field=(unsigned)a->form.active;
        for(unsigned i=0;i<=PS_FORM_FIELDS;i++){
            field=(field+(event->key.keysym.mod&KMOD_SHIFT?PS_FORM_FIELDS:1))%(PS_FORM_FIELDS+1);
            if(field==PS_FORM_FIELDS||ps_workbench_field_enabled(a->workbench,field))break;
        }
        if(field<PS_FORM_FIELDS){a->form.show_draft=1;a->form.page=field/PS_FORM_PAGE_ROWS;}focus(a,field);return 1;
    }
    KitUiTextEventResult result=kit_ui_text_event_sdl(&a->form.edits[a->form.active],event);
    if(result.changed&&a->form.active<(int)PS_FORM_FIELDS&&a->form.active!=5){a->workbench->draft_dirty=1;strcpy(a->workbench->notice,"Draft edited; accepted scenario unchanged. Validate, then Apply.");}
    if(result.status.code!=CORE_OK)strcpy(a->workbench->notice,"Text edit refused: input or capacity limit; previous text retained");
    if(result.submit||result.cancel)ps_form_ui_blur(a);
    return result.consumed;
}
static int field(PsAttachment *a,KitRenderFrame *f,unsigned row,unsigned index){
    KitRenderRect bounds=a->form.bounds[row];int active=a->form.active==(int)index;
    KitRenderRectCommand box={bounds,0,{30,33,42,255},{0,0,1,1}};
    if(active)box.color=(KitRenderColor){45,61,76,255};
    int ok=kit_render_push_rect(f,&box).code==CORE_OK;
    KitUiTextPresentationOptions opts={bounds,20,1,0,0,active,1};opts.viewport.x+=5;opts.viewport.width-=10;
    ok&=kit_ui_text_presentation_build(&a->form.views[row],&a->form.edits[index],&opts,measure,&a->ui).code==CORE_OK;
    KitUiTextPresentationColors colors={{70,120,180,150},{240,240,245,255},{120,180,220,255}};
    ok&=kit_ui_text_presentation_render(&a->ui,f,&a->form.views[row],CORE_FONT_ROLE_UI_REGULAR,CORE_FONT_TEXT_SIZE_BASIC,CORE_THEME_COLOR_TEXT_PRIMARY,&colors).code==CORE_OK;
    if(active){SDL_Window *window=SDL_GetKeyboardFocus();if(window)(void)kit_ui_native_text_rect_sdl(window,&a->form.views[row],(float)a->width,(float)a->height,NULL);}
    return ok;
}
int ps_form_ui_render(PsAttachment *a,KitRenderFrame *f){
    if(!a->workbench)return 1;
    int ok=1;
    if(!a->workspace_mode||a->workspace.files||a->workspace.tab==3)ok=field(a,f,PS_FORM_PAGE_ROWS,PS_FORM_FIELDS);
    if(!a->workspace_mode&&!a->workbench->path[0])ok&=label(f,590,114,"Absolute .psa path for save or open/resume");
    if(!a->form.show_draft)return ok;
    const PsWorkbench *w=a->workbench;
    (void)snprintf(a->form.caption,sizeof(a->form.caption),"Draft %s | %u/%u | sphere %u | %s",w->draft->physical.world.contact.enabled==5?"three axial plastic":w->draft->physical.world.contact.enabled==4?"Coulomb support/flight":w->draft->physical.world.contact.enabled==3?"Coulomb isolated":w->draft->physical.world.contact.enabled==2?"event frictionless":w->draft->physical.world.contact.enabled?"cold Coulomb":w->draft->physical.world.field.grid.enabled?"copied field":w->draft->physical.world.field.enabled?"analytical airflow":w->draft->physical.world.plane_count?"collector":w->draft->physical.world.enabled?"gravity":"clock",a->form.page+1,(PS_FORM_FIELDS+PS_FORM_PAGE_ROWS-1)/PS_FORM_PAGE_ROWS,w->body+1,w->draft_dirty?"unapplied":"accepted");
    ok&=label(f,a->inspector.x+12,a->inspector.y+18,a->form.caption);
    for(unsigned row=0;row<PS_FORM_PAGE_ROWS;row++){
        unsigned index=a->form.page*PS_FORM_PAGE_ROWS+row;if(index>=PS_FORM_FIELDS)break;
        ok&=label(f,a->form.bounds[row].x,a->form.bounds[row].y-5,ps_form_labels[index]);ok&=field(a,f,row,index);
    }
    return ok;
}
