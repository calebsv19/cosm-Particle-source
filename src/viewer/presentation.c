#include "attachment.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
static const KitRenderColor colors[4]={{62,210,210,255},{245,170,62,255},{230,95,150,255},{170,130,245,255}};
static CoreResult measure(void *user,const char *text,float *width){
    KitRenderTextMetrics m;CoreResult r=kit_ui_measure_text(user,CORE_FONT_ROLE_UI_REGULAR,CORE_FONT_TEXT_SIZE_PARAGRAPH,text,&m);*width=m.width_px;return r;
}
static int rect(KitRenderFrame *f,KitRenderRect r,KitRenderColor c,float radius){KitRenderRectCommand cmd={r,radius,c,{0,0,1,1}};return kit_render_push_rect(f,&cmd).code==CORE_OK;}
static int line(KitRenderFrame *f,KitRenderVec2 a,KitRenderVec2 b,KitRenderColor c){KitRenderLineCommand cmd={a,b,1.4f,c,{0,0,1,1}};return kit_render_push_line(f,&cmd).code==CORE_OK;}
static int text(KitRenderFrame *f,float x,float y,const char *t){KitRenderTextCommand cmd={{x,y},t,CORE_FONT_ROLE_UI_REGULAR,CORE_FONT_TEXT_SIZE_PARAGRAPH,CORE_THEME_COLOR_TEXT_PRIMARY,{0,0,1,1}};return kit_render_push_text(f,&cmd).code==CORE_OK;}
static KitRenderVec2 project(PsAttachment *a,const double p[3]){double xy[2];ps_viewer_project(&a->viewer,p,a->canvas.width,a->canvas.height,xy);return (KitRenderVec2){a->canvas.x+(float)xy[0],a->canvas.y+(float)xy[1]};}
static int geometry(PsAttachment *a,KitRenderFrame *f){
    if(!a->viewer.snapshot)return text(f,32,140,"Drop a result/checkpoint file onto this window to open it.");
    const PsClock *c=&a->viewer.snapshot->clock;const PsWorld *w=&c->world;int ok=1;
    if(w->enabled){
        double corners[8][3];for(unsigned i=0;i<8;i++)for(unsigned j=0;j<3;j++)corners[i][j]=(i&(1u<<j))?w->max[j]:w->min[j];
        for(unsigned i=0;i<8;i++)for(unsigned j=0;j<3;j++)if(!(i&(1u<<j)))ok&=line(f,project(a,corners[i]),project(a,corners[i|(1u<<j)]),(KitRenderColor){95,109,128,255});
        for(unsigned k=0;k<w->plane_count;k++){
            KitRenderVec2 points[24];unsigned n=0;const PsPlane *plane=&w->planes[k];
            for(unsigned i=0;i<8;i++)for(unsigned j=0;j<3;j++)if(!(i&(1u<<j))){
                const double *p=corners[i],*q=corners[i|(1u<<j)];double dp=-plane->offset,dq=-plane->offset;
                for(unsigned z=0;z<3;z++){dp+=p[z]*plane->normal[z];dq+=q[z]*plane->normal[z];}
                if(((dp<=0&&dq>=0)||(dp>=0&&dq<=0))&&n<24){double t=fabs(dp-dq)>1e-15?dp/(dp-dq):0,x[3];for(unsigned z=0;z<3;z++)x[z]=p[z]+t*(q[z]-p[z]);points[n++]=project(a,x);}
            }
            if(n>2){KitRenderVec2 center={0,0};for(unsigned i=0;i<n;i++){center.x+=points[i].x/n;center.y+=points[i].y/n;}
                for(unsigned i=0;i<n;i++)for(unsigned j=i+1;j<n;j++)if(atan2(points[j].y-center.y,points[j].x-center.x)<atan2(points[i].y-center.y,points[i].x-center.x)){KitRenderVec2 t=points[i];points[i]=points[j];points[j]=t;}
                for(unsigned i=0;i<n;i++)ok&=line(f,points[i],points[(i+1)%n],(KitRenderColor){95,220,140,255});
                if(plane->collector[0])ok&=text(f,center.x,center.y,plane->collector);
            }
        }
    }
    for(unsigned i=0;i<c->particles.track_count;i++){
        const PsTrajectory *t=&c->particles.tracks[i];const PsTrajectoryEntry *prev=NULL;
        for(unsigned k=0;k<t->count;k++){
            const PsTrajectoryEntry *e=&t->entries[(t->first+k)%PS_TRACK_SAMPLES];
            if(prev&&e->sample==prev->sample+1)ok&=line(f,project(a,prev->particle.x),project(a,e->particle.x),colors[i%4]);prev=e;
        }
        if(prev&&(c->particles.track_count<=12||t->id==a->viewer.selected)){KitRenderVec2 p=project(a,prev->particle.x);(void)snprintf(a->captions[i],sizeof(a->captions[i]),"ID %llu @%llu%s",(unsigned long long)t->id,(unsigned long long)prev->sample,prev->event==3?" removed":prev->event==4?" escaped":"");ok&=text(f,p.x+9,p.y+12,a->captions[i]);}
    }
    unsigned count=a->viewer.sample==c->completed_steps?c->particles.count:c->particles.track_count;
    for(unsigned i=0;i<count;i++){
        const PsParticle *p=NULL;
        if(a->viewer.sample==c->completed_steps)p=&c->particles.live[i];
        else {const PsTrajectoryEntry *e=ps_viewer_entry(&c->particles.tracks[i],a->viewer.sample);if(e)p=&e->particle;}
        if(p){KitRenderVec2 q=project(a,p->x);float radius=(float)(p->radius*a->viewer.camera.scale_px_per_world_unit);if(p->id==a->viewer.selected)ok&=rect(f,(KitRenderRect){q.x-radius-2,q.y-radius-2,2*radius+4,2*radius+4},(KitRenderColor){245,245,245,255},radius+2);
            ok&=rect(f,(KitRenderRect){q.x-radius,q.y-radius,2*radius,2*radius},p->deposited?(KitRenderColor){95,220,140,255}:colors[i%4],radius);
            if(p->rotational){double endpoint[3];const double *o=p->orientation;
                /* First body axis of the stored unit quaternion; length is physical radius. */
                double axis[3]={1-2*(o[2]*o[2]+o[3]*o[3]),2*(o[1]*o[2]+o[0]*o[3]),2*(o[1]*o[3]-o[0]*o[2])};
                for(unsigned k=0;k<3;k++)endpoint[k]=p->x[k]+p->radius*axis[k];
                ok&=line(f,q,project(a,endpoint),(KitRenderColor){245,245,245,255});}
        }
    }
    return ok;
}
int ps_attachment_render(PsAttachment *a,KitRenderContext *render,KitRenderCommandBuffer *commands){
    if(a->workspace_mode)return ps_workspace_render(a,render,commands);
    if(a->bead_mode)return ps_bead_view_render(a,render,commands);
    KitRenderFrame f;commands->count=0;if(kit_render_begin_frame(render,(uint32_t)a->width,(uint32_t)a->height,commands,&f).code!=CORE_OK)return 0;
    KitRenderColor bg,panel;int ok=kit_render_resolve_theme_color(render,CORE_THEME_COLOR_SURFACE_0,&bg).code==CORE_OK;
    ok&=kit_render_resolve_theme_color(render,CORE_THEME_COLOR_SURFACE_1,&panel).code==CORE_OK;
    ok&=kit_render_push_clear(&f,bg).code==CORE_OK;ok&=rect(&f,a->canvas,panel,6);ok&=rect(&f,a->inspector,panel,6);
    for(unsigned i=0;i<(a->workbench?PS_UI_BUTTONS:7u);i++){
        const char *caption=ps_attachment_label(a,i);
        KitUiButtonSpec spec={caption,KIT_UI_BUTTON_VARIANT_DEFAULT,kit_ui_interaction_button_state(&a->surface.interaction,&a->buttons[i],0)};
        KitRenderTextMetrics metrics;KitUiButtonAppearance appearance;KitUiButtonLayout layout;
        ok&=kit_ui_measure_text(&a->ui,CORE_FONT_ROLE_UI_REGULAR,CORE_FONT_TEXT_SIZE_BASIC,caption,&metrics).code==CORE_OK;
        kit_ui_button_appearance_preset(KIT_UI_BUTTON_APPEARANCE_ROUNDED,&appearance);
        kit_ui_button_layout_init(&layout,(a->buttons[i].bounds.width-metrics.width_px)*.5f,a->buttons[i].bounds.height*.5f);
        ok&=kit_ui_draw_button_spec_appearance(&a->ui,&f,a->buttons[i].bounds,&spec,&layout,&appearance).code==CORE_OK;
    }
    ok&=kit_ui_interaction_draw_focus(&f,&a->surface.interaction,a->buttons,a->workbench?PS_UI_BUTTONS:7u,(KitRenderColor){100,205,240,255}).code==CORE_OK;
    ok&=text(&f,16,a->workbench?177:69,a->workbench?a->workbench->notice:a->notice[0]?a->notice:"Shared UI / Vulkan renderer - drop a result or checkpoint to open");
    if(a->workbench){const PsCorpusEntry *e=ps_workbench_selected_entry(a->workbench);
        (void)snprintf(a->example_caption,sizeof(a->example_caption),"%u/%u %s | %s",a->workbench->example+1,ps_workbench_corpus_count(a->workbench),e->title,e->scope);
        ok&=text(&f,465,150,a->example_caption);
    }
    ok&=kit_ui_clip_push(&a->ui,&f,a->canvas).code==CORE_OK;ok&=geometry(a,&f);
    if(a->workbench&&a->viewer.snapshot){const PsClock *c=&a->viewer.snapshot->clock;
        (void)snprintf(a->clock_caption,sizeof(a->clock_caption),"%s %s | step %llu/%llu | ticks %llu @ %llu/s | generation %llu",a->viewer.live?"Live":"Frozen",c->running?"running":"paused",(unsigned long long)c->completed_steps,(unsigned long long)c->total_steps,(unsigned long long)c->now.ticks,(unsigned long long)c->now.timebase.ticks_per_second,(unsigned long long)c->generation);
        ok&=text(&f,a->canvas.x+10,a->canvas.y+20,a->clock_caption);
    }
    ok&=kit_ui_clip_pop(&a->ui,&f).code==CORE_OK;
    ok&=text(&f,16,(float)a->height-18,a->workbench?"Run/Step: one explicit batch | render never advances time | drag: orbit | Shift: pan | wheel: zoom":"Read-only | drag: orbit | Shift-drag: pan | wheel: zoom | F: fit | arrows: stored sample");
    ok&=ps_form_ui_render(a,&f);
    if(a->workbench&&a->form.show_draft){CoreResult end=kit_render_end_frame(render,&f);return ok&&end.code==CORE_OK;}
    if(!ps_viewer_summary(&a->viewer,a->summary,sizeof(a->summary)))ok=0;
    KitUiTextEdit edit;KitUiTextPresentationOptions options={a->inspector,19,1,a->scroll,1,0,0};options.viewport.x+=10;options.viewport.y+=10;options.viewport.width-=20;options.viewport.height-=20;
    if(kit_ui_text_bind(&edit,a->summary,sizeof(a->summary),0).code!=CORE_OK)ok=0;
    if(kit_ui_text_presentation_build(&a->presentation,&edit,&options,measure,&a->ui).code!=CORE_OK)ok=0;
    KitUiTextPresentationColors palette={{80,140,210,120},{230,230,240,255},{120,180,220,255}};
    ok&=kit_ui_text_presentation_render(&a->ui,&f,&a->presentation,CORE_FONT_ROLE_UI_REGULAR,CORE_FONT_TEXT_SIZE_PARAGRAPH,CORE_THEME_COLOR_TEXT_PRIMARY,&palette).code==CORE_OK;
    CoreResult end=kit_render_end_frame(render,&f);return ok&&end.code==CORE_OK;
}
