#include "attachment.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
const char *ps_attachment_open(PsAttachment *a,const char *path) {
    const char *error;
    if(a->workspace_mode&&strlen(path)>4&&!strcmp(path+strlen(path)-4,".psr"))return ps_workspace_open_recording(a,path);
    if(a->workspace_mode){if(a->workbench->draft_dirty)return "Apply or discard parameter edits before opening a file";if(!ps_workspace_pause(a))return a->workbench->notice;}
    if(a->workbench){ps_form_ui_blur(a);error=ps_workbench_open(a->workbench,path)?NULL:a->workbench->notice;}
    else error=ps_viewer_open(&a->viewer,path);
    (void)snprintf(a->notice,sizeof(a->notice),"%s",error?error:"Read-only copied artifact; no simulation owner");
    if(!error){KitUiInteractionEvent cancel={.type=KIT_UI_INTERACTION_CANCEL};KitUiInteractionResult ignored;
        (void)kit_ui_surface_route(&a->surface,&cancel,&ignored);a->dragging=0;a->scroll=0;ps_viewer_fit(&a->viewer,a->canvas.width,a->canvas.height);if(a->workspace_mode){ps_recording_stop(a->workspace.recording);a->workspace.record_view=0;a->workspace.record_current=0;snprintf(a->workspace.loaded,sizeof(a->workspace.loaded),"%s",a->workbench->session->experiment.name);a->workspace.failed=0;ps_workspace_story(a);ps_workspace_fit(a);}}
    return error;
}
int ps_attachment_layout(PsAttachment *a,int width,int height) {
    if(a->workspace_mode)return ps_workspace_layout(a,width,height);
    if(width<800||height<480)return 0;
    a->width=width;a->height=height;
    a->canvas=(KitRenderRect){12,100,(float)width-446,(float)height-140};
    a->inspector=(KitRenderRect){(float)width-420,100,408,(float)height-112};
    if(a->workbench){a->canvas.y=193;a->canvas.height=(float)height-233;a->inspector.y=193;a->inspector.height=(float)height-225;ps_form_ui_layout(a);}
    if(a->bead_mode){a->canvas=(KitRenderRect){12,132,(float)width-410,(float)height-172};a->inspector=(KitRenderRect){(float)width-386,132,374,(float)height-172};}
    kit_ui_surface_begin(&a->surface,1);
    for(unsigned i=0;i<(a->bead_mode?10u:a->workbench?PS_UI_BUTTONS:7u);i++){
        KitRenderRect bounds={12+(float)i*109,16,101,30};
        if(i>=7&&i<16)bounds=(KitRenderRect){12+(float)(i-7)*112,54,104,29};
        if(i>=16)bounds=(KitRenderRect){12+(float)(i-16)*112,96,104,27};
        if(i==21)bounds=(KitRenderRect){775,16,104,30};
        if(i>=22)bounds=(KitRenderRect){12+(float)(i-22)*112,132,104,29};
        int enabled=a->viewer.snapshot!=NULL;
        if(a->workbench){enabled=1;PsSession *s=a->workbench->session;
            if(i>=10&&i<=13)enabled=s->has_experiment&&!s->replay;
            if(i==10||i==13)enabled=enabled&&!s->clock.running;
            if(i==11)enabled=enabled&&s->clock.completed_steps<s->clock.total_steps;
            if(i==9||i>=16)enabled=!s->clock.running;
            if(i>=17&&i<=20)enabled=enabled&&s->has_experiment;
            if(i>=22)enabled=a->workbench->corpus_root[0]&&(i<24||!s->clock.running)&&(i!=25||ps_workbench_corpus_has_result(a->workbench));
            if(i==19)enabled=enabled&&!s->replay&&s->clock.completed_steps==s->clock.total_steps;
        }
        if(a->bead_mode){bounds=(KitRenderRect){12+i*108.0f,70,104,32};enabled=1;if(i==0)enabled=!a->bead_run.active&&!a->bead_run.failed&&a->workbench->session->clock.completed_steps<2000;if(i==1)enabled=a->bead_run.active;if(i==2)enabled=!a->bead_run.active&&a->workbench->session->clock.completed_steps<2000;}
        if(kit_ui_surface_register(&a->surface,(KitUiSurfaceKey){1,i+1},bounds,NULL,enabled,&a->buttons[i]).code!=CORE_OK)return 0;
    }
    return kit_ui_surface_end(&a->surface).code==CORE_OK;
}
void ps_attachment_action(PsAttachment *a,unsigned action) {
    if(a->workspace_mode){ps_workspace_action(a,action);return;}
    if(a->bead_mode){
        PsWorkbench *w=a->workbench;
        if(action==1)(void)ps_bead_start(w,&a->bead_run);
        if(action==2)(void)ps_bead_pause(w,&a->bead_run);
        if(action==3)(void)ps_bead_step(w,&a->bead_run);
        if(action==4)(void)ps_bead_reset(w,&a->bead_run);
        if(action==5)ps_bead_view_fit(a);
        if(action==6)a->viewer.selected=a->bead_run.scenario?1:a->viewer.selected==1?2:1;
        if(action==7){a->bead_details=!a->bead_details;a->scroll=0;}
        if(action==9){if(ps_bead_load_case(w,&a->bead_run,(a->bead_run.scenario+1)%3)){a->scroll=0;ps_bead_view_fit(a);}}
        if(action==10)ps_bead_speed(&a->bead_run);
        if(action==8){(void)ps_bead_pause(w,&a->bead_run);a->bead_mode=0;a->form.show_draft=0;}
        return;
    }
    if(a->workbench&&action>=8){PsWorkbench *w=a->workbench;ps_form_ui_blur(a);
        if(action==23||action==24)ps_workbench_corpus_select(w,action==23?-1:1);
        if(action==25||action==26){if(ps_workbench_corpus_open(w,action==26)){a->form.show_draft=action==25;a->scroll=0;ps_viewer_fit(&a->viewer,a->canvas.width,a->canvas.height);}}
        if(action==8){(void)ps_workbench_preset(w,(w->preset+1)%5);a->form.show_draft=1;}
        if(action==9||action==10)(void)ps_workbench_apply(w,action==9);
        if(action>=11&&action<=14){const char *ops[]={"step","run","pause","reset"};(void)ps_workbench_control(w,ops[action-11]);}
        if(action==15)a->form.show_draft=!a->form.show_draft;
        if(action==16){a->form.page=(a->form.page+1)%((PS_FORM_FIELDS+PS_FORM_PAGE_ROWS-1)/PS_FORM_PAGE_ROWS);a->form.show_draft=1;}
        if(action==17)(void)ps_attachment_open(a,w->path);
        if(action>=18&&action<=20){const char *ops[]={"scenario_save","checkpoint_save","result_export"};(void)ps_workbench_file(w,ops[action-18]);}
        if(action==21&&w->session->has_experiment){*w->draft=w->session->experiment;ps_workbench_fields(w);w->draft_dirty=0;}
        if(action==22&&w->draft_dirty){strcpy(w->notice,"Apply or use accepted draft before selecting another sphere");return;}
        if(action==22&&w->draft->physical.count){w->body=(w->body+1)%w->draft->physical.count;ps_workbench_fields(w);a->form.show_draft=1;}
        return;
    }
    PsViewer *v=&a->viewer;if(!v->snapshot)return;
    const PsClock *c=&v->snapshot->clock;uint64_t first=c->completed_steps+1-c->count;
    if(action==1)ps_viewer_fit(v,a->canvas.width,a->canvas.height);
    if(action==2)(void)ps_viewer_sample(v,first);
    if(action==3)(void)ps_viewer_sample(v,v->sample>first?v->sample-1:first);
    if(action==4)(void)ps_viewer_sample(v,v->sample<c->completed_steps?v->sample+1:c->completed_steps);
    if(action==5)(void)ps_viewer_sample(v,c->completed_steps);
    if(action==6||action==7){
        uint64_t ids[PS_PARTICLE_CAP+PS_TRACK_CAP];unsigned n=0,index=0;
        for(unsigned i=0;i<c->particles.count;i++)ids[n++]=c->particles.live[i].id;
        for(unsigned i=0;i<c->particles.track_count;i++)if(!ps_particle_find(&c->particles,c->particles.tracks[i].id))ids[n++]=c->particles.tracks[i].id;
        if(n){for(unsigned i=0;i<n;i++)if(ids[i]==v->selected)index=i;
            if(v->selected)index=action==7?(index+1)%n:(index+n-1)%n;
            v->selected=ids[index];
            if(!ps_particle_find(&c->particles,v->selected))for(unsigned i=0;i<c->particles.track_count;i++){
                const PsTrajectory *t=&c->particles.tracks[i];if(t->id==v->selected&&t->count)(void)ps_viewer_sample(v,t->entries[(t->first+t->count-1)%PS_TRACK_SAMPLES].sample);
            }
        }
    }
}
static int inside(KitRenderRect r,int x,int y){return kit_ui_point_in_rect(r,(float)x,(float)y);}
void ps_attachment_event(PsAttachment *a,const SDL_Event *event) {
    if(a->workspace_mode){if(ps_workspace_event(a,event))return;}
    else if(!a->bead_mode&&ps_form_ui_event(a,event))return;
    /* Publish the current semantic surface before each routed event. */
    if(!ps_attachment_layout(a,a->width,a->height))return;
    KitUiInteractionEvent normalized;KitUiInteractionResult result={0};
    if(kit_ui_interaction_event_from_sdl(event,&normalized)){
        if(kit_ui_surface_route(&a->surface,&normalized,&result).code!=CORE_OK)return;
        if(normalized.type==KIT_UI_INTERACTION_CANCEL)a->dragging=0;
        if(result.activated_id&&kit_ui_surface_take_activation(&a->surface,result.activated_id)){KitUiSurfaceKey key;if(kit_ui_surface_key(&a->surface,result.activated_id,&key))ps_attachment_action(a,(unsigned)key.value);}
        if(result.consumed)return;
    }
    if(event->type==SDL_MOUSEBUTTONDOWN&&event->button.button==SDL_BUTTON_LEFT&&inside(a->canvas,event->button.x,event->button.y))a->dragging=1;
    if(event->type==SDL_MOUSEBUTTONUP)a->dragging=0;
    CoreViewport3DCommand cmd={0};
    if(event->type==SDL_MOUSEMOTION&&a->dragging){
        if(SDL_GetModState()&KMOD_SHIFT){cmd.kind=CORE_VIEWPORT3D_COMMAND_PAN;cmd.value.pan.screen_dx=event->motion.xrel;cmd.value.pan.screen_dy=-event->motion.yrel;}
        else{cmd.kind=CORE_VIEWPORT3D_COMMAND_ORBIT;cmd.value.orbit.azimuth_delta_rad=event->motion.xrel*.008;cmd.value.orbit.elevation_delta_rad=event->motion.yrel*.008;}
    }
    if(event->type==SDL_MOUSEWHEEL){int x,y;SDL_GetMouseState(&x,&y);
        if(inside(a->inspector,x,y)){
            KitUiScrollResult scroll=kit_ui_eval_scroll(a->inspector,a->scroll,a->presentation.content_height,(float)event->wheel.y);
            a->scroll=scroll.offset_y;
        }else if(inside(a->canvas,x,y)){cmd.kind=CORE_VIEWPORT3D_COMMAND_ZOOM;cmd.value.zoom.factor=exp(fmax(-2,fmin(2,event->wheel.y*.12)));}
    }
    if(cmd.kind&&a->viewer.snapshot)(void)core_viewport3d_apply(&a->viewer.camera,&cmd,&a->viewer.camera);
    if(event->type==SDL_KEYDOWN&&!event->key.repeat){
        if(event->key.keysym.sym==SDLK_f)ps_attachment_action(a,a->bead_mode?5:1);
        if(!a->bead_mode&&event->key.keysym.sym==SDLK_LEFT)ps_attachment_action(a,3);
        if(!a->bead_mode&&event->key.keysym.sym==SDLK_RIGHT)ps_attachment_action(a,4);
    }
}

const char *ps_attachment_label(const PsAttachment *a,unsigned i){
    static const char *const names[PS_UI_BUTTONS]={"Fit view","First sample","Sample -","Sample +","Latest","Previous ID","Next ID","New preset","Validate","Apply draft","Step batch","Run batch","Pause","Reset","Draft / view","Next fields","Open/resume","Save scenario","Save checkpt","Export result","Use accepted","Next sphere","Example -","Example +","Load example","View result"};
    static const char *const bead[]={"Run experiment","Pause","Step 1 ms","Reset","Fit experiment","Select bead","Details","Workbench","Bounce case","1/8 speed"};
    if(a->bead_mode&&i==8)return a->bead_run.scenario==0?"Bounce case":a->bead_run.scenario==1?"Slide to roll":"Two beads";
    if(a->bead_mode&&i==9)return a->bead_run.slow?"1x speed":"1/8 speed";
    return a->bead_mode?bead[i]:names[i];
}
