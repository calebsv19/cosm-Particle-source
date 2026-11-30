/* Particle-domain scene and explanatory UI; shared owners draw every command. */
#include "attachment.h"
#include <math.h>
#include <stdio.h>
static int text(KitRenderFrame *f,float x,float y,const char *s){KitRenderTextCommand t={{x,y},s,CORE_FONT_ROLE_UI_REGULAR,CORE_FONT_TEXT_SIZE_PARAGRAPH,CORE_THEME_COLOR_TEXT_PRIMARY,{0,0,1,1}};return kit_render_push_text(f,&t).code==CORE_OK;}
static int rect(KitRenderFrame *f,KitRenderRect r,KitRenderColor c,float radius){KitRenderRectCommand q={r,radius,c,{0,0,1,1}};return kit_render_push_rect(f,&q).code==CORE_OK;}
static KitRenderVec2 project(PsAttachment *a,double x,double y,double z){double p[]={x,y,z},v[2];ps_viewer_project(&a->viewer,p,a->canvas.width,a->canvas.height,v);return (KitRenderVec2){a->canvas.x+(float)v[0],a->canvas.y+(float)v[1]};}
static int line(PsAttachment *a,KitRenderFrame *f,double x,double y,double z,double X,double Y,double Z,KitRenderColor c){KitRenderLineCommand l={project(a,x,y,z),project(a,X,Y,Z),1.4f,c,{0,0,1,1}};return kit_render_push_line(f,&l).code==CORE_OK;}
void ps_bead_view_fit(PsAttachment *a){
 (void)core_viewport3d_state_init(&a->viewer.camera,(CoreViewport3DVec3d){0,0,a->bead_run.scenario?.16:.32},(CoreViewport3DOrientation){1.5707963267948966,-.16},a->bead_run.scenario?fmin(a->canvas.width/.7,a->canvas.height/.45):fmin(a->canvas.width/1.4,a->canvas.height/.95),1e-12,1e12);
}
static CoreResult measure(void *u,const char *t,float *width){KitRenderTextMetrics m;CoreResult r=kit_ui_measure_text(u,CORE_FONT_ROLE_UI_REGULAR,CORE_FONT_TEXT_SIZE_PARAGRAPH,t,&m);*width=m.width_px;return r;}
int ps_bead_view_render(PsAttachment *a,KitRenderContext *render,KitRenderCommandBuffer *commands){
 commands->count=0;KitRenderFrame f;if(kit_render_begin_frame(render,a->width,a->height,commands,&f).code!=CORE_OK)return 0;
 int ok=kit_render_push_clear(&f,(KitRenderColor){20,23,30,255}).code==CORE_OK;
 ok&=text(&f,18,27,a->bead_run.scenario==2?"Slide to roll":a->bead_run.scenario?"Bounce and settle":"Two beads meet and settle");
 ok&=text(&f,18,51,a->bead_run.scenario==2?"Inspect contact slip, translation and spin. The transition occurs within the first 1 ms step.":a->bead_run.scenario?"Watch a small rebound, then rest. Switch to Two beads to compare a different qualified reference.":"The upper bead falls onto the supported bead. Watch the contact, then the quiet final state.");
 for(unsigned i=0;i<10;i++){
  const char *caption=ps_attachment_label(a,i);KitUiButtonSpec spec={caption,KIT_UI_BUTTON_VARIANT_DEFAULT,kit_ui_interaction_button_state(&a->surface.interaction,&a->buttons[i],0)};
  KitRenderTextMetrics m;KitUiButtonAppearance appearance;KitUiButtonLayout layout;ok&=kit_ui_measure_text(&a->ui,CORE_FONT_ROLE_UI_REGULAR,CORE_FONT_TEXT_SIZE_BASIC,caption,&m).code==CORE_OK;
  kit_ui_button_appearance_preset(KIT_UI_BUTTON_APPEARANCE_ROUNDED,&appearance);kit_ui_button_layout_init(&layout,(a->buttons[i].bounds.width-m.width_px)/2,16);
  ok&=kit_ui_draw_button_spec_appearance(&a->ui,&f,a->buttons[i].bounds,&spec,&layout,&appearance).code==CORE_OK;
 }
 const PsClock *c=&a->viewer.snapshot->clock;double seconds=(double)c->now.ticks/c->now.timebase.ticks_per_second;
 snprintf(a->clock_caption,sizeof(a->clock_caption),"%s  |  %.3f / 2.000 s  |  fixed 1 ms steps | %s%s",a->bead_run.failed?"Refused":c->completed_steps==2000?"Complete":a->bead_run.active?"Running":"Paused",seconds,a->bead_run.slow?"1/8 presentation speed":"1x presentation speed",a->bead_run.lagging?"  |  slower than wall time":"");
 ok&=text(&f,18,121,a->clock_caption);ok&=rect(&f,a->canvas,(KitRenderColor){27,32,41,255},0);
 ok&=kit_ui_clip_push(&a->ui,&f,a->canvas).code==CORE_OK;
 /* The green grid is a bounded drawing of the infinite collision plane. It
    is not extra geometry. Escape bounds +/-10 m remain outside this close view. */
 for(int i=-4;i<=4;i++){double t=i*.125;KitRenderColor color={62,105,99,255};ok&=line(a,&f,t,-.5,0,t,.5,0,color);ok&=line(a,&f,-.5,t,0,.5,t,0,color);}
 for(unsigned i=0;i<c->particles.count;i++){
  const PsParticle *p=&c->particles.live[i];KitRenderVec2 q=project(a,p->x[0],p->x[1],p->x[2]);float radius=(float)(p->radius*a->viewer.camera.scale_px_per_world_unit);
  if(p->id==a->viewer.selected)ok&=rect(&f,(KitRenderRect){q.x-radius-2,q.y-radius-2,2*radius+4,2*radius+4},(KitRenderColor){236,239,245,255},radius+2);
  ok&=rect(&f,(KitRenderRect){q.x-radius,q.y-radius,2*radius,2*radius},i?(KitRenderColor){244,176,74,255}:(KitRenderColor){65,188,190,255},radius);
  if(a->bead_run.scenario==2){const double *qrot=p->orientation;double dx=2*(qrot[1]*qrot[3]+qrot[0]*qrot[2]),dy=2*(qrot[2]*qrot[3]-qrot[0]*qrot[1]),dz=1-2*(qrot[1]*qrot[1]+qrot[2]*qrot[2]);ok&=line(a,&f,p->x[0],p->x[1],p->x[2],p->x[0]+p->radius*dx,p->x[1]+p->radius*dy,p->x[2]+p->radius*dz,(KitRenderColor){20,40,50,255});}
  if(p->id==a->viewer.selected){snprintf(a->captions[i],sizeof(a->captions[i]),"Bead %llu",(unsigned long long)p->id);ok&=text(&f,q.x+radius+12,q.y,a->captions[i]);}
 }
 ok&=text(&f,a->canvas.x+16,a->canvas.y+a->canvas.height-38,"Green grid: collision floor, z = 0 m");
 ok&=text(&f,a->canvas.x+16,a->canvas.y+a->canvas.height-16,"Escape limits: +/-10 m; outside this close view");
 ok&=kit_ui_clip_pop(&a->ui,&f).code==CORE_OK;
 if(a->bead_details){ok&=ps_viewer_summary(&a->viewer,a->summary,sizeof(a->summary));}
 else {
  const PsParticle *p=ps_particle_find(&c->particles,a->viewer.selected);double speed=p?hypot(hypot(p->v[0],p->v[1]),p->v[2]):0;
  if(a->bead_run.scenario==2){
   double vx=p?p->v[0]:0,omega=p?p->omega[1]:0,slip=p?vx-p->radius*omega:0;
   snprintf(a->summary,sizeof(a->summary),"SLIDE-TO-ROLL REFERENCE\n\nSolid sphere: 1 kg, radius 0.125 m\nInitial x velocity: 1 mm/s; no spin\nFloor friction: 0.5; gravity: 9.81 m/s2\n\nAT %.3f s\nDisplacement x: %.6f mm\nVelocity x: %+.6f mm/s\nSpin y: %+.9f rad/s\nR * spin y: %+.6f mm/s\nContact slip x: %+.9f mm/s\nState: %s\n\nSlip = velocity x - radius * spin y.\nZero slip means rolling without sliding;\nit does not mean the sphere is stopped.\n\nFriction reduces slip and increases spin.\nAnalytical transition: about 58.25 us,\nwithin the first 1 ms physical step.\nStep once to inspect the accepted roll;\nno intermediate poses are fabricated.\n\nNo rolling resistance or drag is modeled.\nOnce slip ends, rolling speed persists.\nAt 2 s, completion stops advancement,\nnot the physical motion.\n\nTravel is only about 1.43 mm in 2 s.\nSphere, displacement and orientation\nare drawn at their actual scale.",seconds,p?p->x[0]*1000:0,vx*1000,omega,p?p->radius*omega*1000:0,slip*1000,fabs(slip)>1e-10?"sliding":"rolling (nonzero speed)");
  }else if(a->bead_run.scenario){
   snprintf(a->summary,sizeof(a->summary),"BOUNCE REFERENCE\n\nOne sphere: 1 kg, radius 0.125 m\nInitial floor clearance: 15 mm\nInitial velocity: -0.3 m/s (down)\nGravity: 9.81 m/s2 downward\nFloor restitution: 0.5\n\nAT %.3f s\nSurface clearance: %.3f mm\nVertical velocity: %+.6f m/s\nMotion: %s\n\nPositive velocity means upward.\nThe first rebound rises about 4.9 mm.\n1/8 speed slows presentation only;\nphysical sizes and 1 ms steps stay fixed.\n\nThis law rebounds above 0.1 m/s\nclosing speed. At or below that cutoff,\nthe impact is plastic and can settle.\n\nEach impact loses kinetic energy.\nThere is no added damping or snapping.\n\nTwo beads has different geometry\nand zero restitution. These are two\nreference cases, not a controlled\none-parameter material comparison.\n\n%s",seconds,p?(p->x[2]-p->radius)*1000:0,p?p->v[2]:0,p&&p->v[2]>1e-8?"upward":p&&p->v[2]<-1e-8?"downward":"quiet vertically",c->completed_steps==2000?"Complete. Reset to repeat.":"Run, Pause or Step 1 ms to inspect.");
  }else snprintf(a->summary,sizeof(a->summary),"IDEALIZED CONTACT EXPERIMENT\n\nTwo spheres, each 1 kg\nRadius 0.125 m (diameter 0.25 m)\nGravity 9.81 m/s2 downward\n\nSELECTED BEAD %llu\nCenter height: %.6f m\nSurface above floor: %.6f m\nSpeed: %.6f m/s\nValues at %.3f s\n\n%s\n\nInitial gap between spheres: 0.125 m\nUpper bead velocity: 0.2 m/s downward.\n\nZero restitution: impact loses energy.\nThe floor carries the weight.\n\nContact support; no deposition.\nNo pose snapping or rolling resistance.\n\nDetails: contact and energy diagnostics.", (unsigned long long)a->viewer.selected,p?p->x[2]:0,p?p->x[2]-p->radius:0,speed,seconds,c->completed_steps==2000?"Run complete.\nReset to repeat this experiment.":"Run advances the experiment.\nPause holds the accepted state.\nStep advances exactly 1 ms.");
 }
 KitUiTextEdit edit;KitUiTextPresentationOptions opts={a->inspector,21,1,a->scroll,1,0,0};opts.viewport.x+=8;opts.viewport.width-=16;opts.viewport.y+=8;opts.viewport.height-=16;
 ok&=kit_ui_text_bind(&edit,a->summary,sizeof(a->summary),0).code==CORE_OK;ok&=kit_ui_text_presentation_build(&a->presentation,&edit,&opts,measure,&a->ui).code==CORE_OK;
 KitUiTextPresentationColors palette={{80,140,210,120},{230,230,240,255},{120,180,220,255}};
 ok&=kit_ui_text_presentation_render(&a->ui,&f,&a->presentation,CORE_FONT_ROLE_UI_REGULAR,CORE_FONT_TEXT_SIZE_PARAGRAPH,CORE_THEME_COLOR_TEXT_PRIMARY,&palette).code==CORE_OK;
 ok&=text(&f,18,a->height-16,a->bead_run.failed?a->workbench->notice:"Live experiment, not recorded playback | drag: orbit | Shift-drag: pan | wheel: zoom | F: fit");
 CoreResult end=kit_render_end_frame(render,&f);return ok&&end.code==CORE_OK;
}
