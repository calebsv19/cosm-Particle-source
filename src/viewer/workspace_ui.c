/* Particle Sim workspace composition on the established shared UI/render stack. */
#include "attachment.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "kit_ui_text_edit_sdl.h"
#define U(v) ((unsigned long long)(v))
static int text(KitRenderFrame *f,float x,float y,const char *s){KitRenderTextCommand t={{x,y},s,CORE_FONT_ROLE_UI_REGULAR,CORE_FONT_TEXT_SIZE_BASIC,CORE_THEME_COLOR_TEXT_PRIMARY,{0,0,1,1}};return kit_render_push_text(f,&t).code==CORE_OK;}
static int box(KitRenderFrame *f,KitRenderRect r,KitRenderColor c,float radius){KitRenderRectCommand q={r,radius,c,{0,0,1,1}};return kit_render_push_rect(f,&q).code==CORE_OK;}
static CoreResult measure(void *u,const char *s,float *width){KitRenderTextMetrics m;CoreResult r=kit_ui_measure_text(u,CORE_FONT_ROLE_UI_REGULAR,CORE_FONT_TEXT_SIZE_BASIC,s,&m);*width=m.width_px;return r;}
static int control(PsAttachment *a,unsigned action,KitRenderRect r,const char *label,int enabled){
 PsWorkspace *u=&a->workspace;unsigned i=u->control_count++;if(i>=PS_WORKSPACE_CONTROLS)return 0;
 snprintf(u->labels[i],sizeof(u->labels[i]),"%s",label);
 return kit_ui_surface_register(&a->surface,(KitUiSurfaceKey){2,action},r,NULL,enabled,&u->controls[i]).code==CORE_OK;
}
int ps_workspace_layout(PsAttachment *a,int width,int height){
 int resized=a->width!=width||a->height!=height;
 if(width<1000||height<700)return 0;a->width=width;a->height=height;PsWorkspace *u=&a->workspace;u->control_count=0;
 a->canvas=(KitRenderRect){300,94,(float)width-660,(float)height-230};
 a->inspector=(KitRenderRect){(float)width-348,142,336,(float)height-186};
 char *path_target=u->tab==3&&!u->files?u->record_path:a->workbench->path;if(a->form.edits[PS_FORM_FIELDS].text!=path_target)(void)kit_ui_text_bind(&a->form.edits[PS_FORM_FIELDS],path_target,PS_PATH_BYTES,KIT_UI_TEXT_SINGLE_LINE);
 ps_form_ui_layout(a);a->form.bounds[PS_FORM_PAGE_ROWS]=u->tab==3&&!u->files?(KitRenderRect){a->inspector.x+12,(float)height-130,312,30}:u->files?(KitRenderRect){a->inspector.x+12,190,312,30}:(KitRenderRect){-10000,-10000,1,1};
 u->search_bounds=(KitRenderRect){12,72,272,30};u->timeline=(KitRenderRect){310,(float)height-85,a->canvas.width-20,14};
 kit_ui_surface_begin(&a->surface,1);
 const char *filters[]={"Demos","Tests","Templates","Recordings","All","Refusals"};
 for(unsigned i=0;i<6;i++){char label[40];snprintf(label,sizeof(label),"%s%s",filters[i],u->filter==i?" *":"");if(!control(a,30+i,(KitRenderRect){12+(i%3)*92.f,112+(i/3)*32.f,88,28},label,1))return 0;}
 unsigned indices[PS_LIBRARY_COUNT],count=ps_library_matches(u,indices,PS_LIBRARY_COUNT),rows=(unsigned)((height-400)/34);if(rows<1)rows=1;
 unsigned pages=(count+rows-1)/rows;if(!pages)pages=1;if(u->page>=pages)u->page=pages-1;
 for(unsigned row=0;row<rows&&u->page*rows+row<count;row++){
  unsigned index=indices[u->page*rows+row];const PsLibraryItem *p=&u->items[index];char caption[160];
  snprintf(caption,sizeof(caption),"%s%.34s",index==u->selected?"> ":"",p->entry->title);
  if(!control(a,1000+index,(KitRenderRect){12,185+row*34.f,272,30},caption,1))return 0;
 }
 control(a,21,(KitRenderRect){12,(float)height-136,130,27},"Previous page",u->page>0);
 control(a,22,(KitRenderRect){154,(float)height-136,130,27},"Next page",u->page+1<pages);
 control(a,19,(KitRenderRect){12,(float)height-99,272,30},"Restart initial state",1);
 control(a,20,(KitRenderRect){12,(float)height-63,272,30},"Open reference (may be partial)",u->items[u->selected].result);
 control(a,9,(KitRenderRect){12,20,72,30},"File",1);
 control(a,4,(KitRenderRect){(float)width-452,20,86,30},"Frame scene",1);
 control(a,10,(KitRenderRect){(float)width-352,20,154,30},u->show_bounds?"Bounds: shown":"Bounds: hidden",1);
 control(a,23,(KitRenderRect){(float)width-184,20,172,30},u->follow?"Follow motion: on":"Follow motion: off",1);
 control(a,6,(KitRenderRect){(float)width-348,98,78,30},u->tab==0&&!u->files?"State *":"State",1);
 control(a,7,(KitRenderRect){(float)width-264,98,78,30},u->tab==1&&!u->files?"Params *":"Params",!u->record_view);
 control(a,8,(KitRenderRect){(float)width-180,98,78,30},u->tab==2&&!u->files?"Details *":"Details",1);
 control(a,50,(KitRenderRect){(float)width-96,98,84,30},u->tab==3&&!u->files?"Record *":"Record",1);
 float y=(float)height-121;
 control(a,1,(KitRenderRect){310,y,94,30},u->active?"Pause":!u->record_view&&!a->workbench->session->replay&&a->workbench->session->clock.completed_steps==a->workbench->session->clock.total_steps?(u->record_current?"Replay":"Restart"):"Play",u->record_view||!u->failed);
 control(a,2,(KitRenderRect){414,y,70,30},"Step",!u->active&&(u->record_view||!u->failed));
 control(a,3,(KitRenderRect){494,y,74,30},"Reset",1);
 char pace[40];snprintf(pace,sizeof(pace),"Watch %.4gx",ps_workspace_speed(a));
 control(a,5,(KitRenderRect){578,y,100,30},u->speed==0?"1/8x":u->speed==1?"1x":u->speed==2?"4x":pace,1);
 float nav=(float)height-50;
 control(a,13,(KitRenderRect){310,nav,70,26},"Earliest",!u->active);
 control(a,11,(KitRenderRect){390,nav,70,26},"Previous",!u->active);
 control(a,12,(KitRenderRect){470,nav,70,26},"Next",!u->active);
 control(a,14,(KitRenderRect){550,nav,70,26},"Latest",!u->active);
 if(u->tab==1&&!u->files){
  control(a,15,(KitRenderRect){a->inspector.x+8,(float)height-110,150,28},"Apply changes",!u->active);
  control(a,16,(KitRenderRect){a->inspector.x+170,(float)height-110,150,28},"Discard edits",!u->active);
  control(a,17,(KitRenderRect){a->inspector.x+8,(float)height-74,150,28},"Next fields",1);
  control(a,18,(KitRenderRect){a->inspector.x+170,(float)height-74,150,28},"Next sphere",!u->active);
 }
 if(u->tab==3&&!u->files){
  control(a,51,(KitRenderRect){a->inspector.x+12,148,312,30},"Record & play from time zero",!u->record_view&&!u->active&&!u->failed&&!a->workbench->draft_dirty&&!a->workbench->session->replay&&!a->workbench->session->clock.completed_steps);
  control(a,52,(KitRenderRect){a->inspector.x+12,184,312,30},"Stop capture",u->recording&&u->recording->status==PS_RECORD_CAPTURING);
  control(a,53,(KitRenderRect){a->inspector.x+12,220,312,30},"Replay recording",u->recording&&u->recording->count&&!u->active);
  control(a,54,(KitRenderRect){a->inspector.x+12,256,312,30},"Return to live",u->record_view);
  control(a,55,(KitRenderRect){a->inspector.x+12,(float)height-88,150,30},"Save .psr",u->recording&&!u->active);
  control(a,56,(KitRenderRect){a->inspector.x+174,(float)height-88,150,30},"Open .psr",!u->active);
 }
 if(u->pending_open>=0){
  control(a,60,(KitRenderRect){a->canvas.x+12,a->canvas.y+150,170,32},"Apply & open",1);
  control(a,61,(KitRenderRect){a->canvas.x+12,a->canvas.y+190,170,32},"Discard & open",1);
  control(a,62,(KitRenderRect){a->canvas.x+12,a->canvas.y+230,170,32},"Cancel switch",1);
 }
 if(u->files){const char *labels[]={"Open / resume","Save scenario","Save checkpoint","Export result"};for(unsigned i=0;i<4;i++)control(a,40+i,(KitRenderRect){a->inspector.x+12,240+i*42.f,312,30},labels[i],!u->active&&(i==0||!u->record_view));}
 if(resized&&a->viewer.snapshot)ps_workspace_fit(a);
 return kit_ui_surface_end(&a->surface).code==CORE_OK;
}
void ps_workspace_action(PsAttachment *a,unsigned action){
 PsWorkspace *u=&a->workspace;PsWorkbench *w=a->workbench;PsClock *c=&w->session->clock;
 if(ps_workspace_record_action(a,action))return;
 if(action>=1000&&action<1000+u->count){ps_form_ui_blur(a);u->search_focus=0;(void)ps_library_open(a,action-1000,0);return;}
 if(action>=60&&action<=62){int index=u->pending_open,result=u->pending_result;if(action==62){u->pending_open=-1;return;}if(index<0)return;if(!ps_workspace_pause(a))return;if(action==60&&!ps_workbench_apply(w,0))return;if(action==61){*w->draft=w->session->experiment;ps_workbench_fields(w);w->draft_dirty=0;}(void)ps_library_open(a,(unsigned)index,result);return;}
 if(action>=30&&action<36){u->filter=action-30;u->page=0;return;}
 ps_form_ui_blur(a);u->search_focus=0;
 if(action==1){
  if(u->active){(void)ps_workspace_pause(a);return;}
  if(w->draft_dirty){strcpy(w->notice,"Apply changes or Discard edits before playback.");return;}
  if(!w->session->replay&&c->completed_steps==c->total_steps){
   if(u->record_current&&u->recording&&u->recording->status==PS_RECORD_COMPLETE){(void)ps_workspace_record_action(a,53);u->active=1;return;}
   if(!ps_workbench_call(w,"reset","{}",1))return;u->record_current=0;ps_workspace_fit(a);
  }
  if(w->session->replay){uint64_t first,last;ps_workspace_history(a,&first,&last);if(a->viewer.sample>=last)(void)ps_viewer_sample(&a->viewer,first);u->active=1;}
  else if(c->completed_steps<c->total_steps&&!u->failed){ps_workspace_auto_record(a);u->active=1;u->elapsed=0;a->viewer.sample=c->completed_steps;}
 }
 if(action==2){if(!ps_workspace_pause(a))return;ps_workspace_auto_record(a);if(w->session->replay){uint64_t first,last;ps_workspace_history(a,&first,&last);if(a->viewer.sample<last)(void)ps_viewer_sample(&a->viewer,a->viewer.sample+1);}else if(c->completed_steps<c->total_steps){if(!ps_workbench_call(w,"step","{\"steps\":\"1\"}",1)){u->failed=1;ps_recording_stop(u->recording);}else if(u->recording&&u->recording->status==PS_RECORD_CAPTURING)(void)ps_recording_append(u->recording,w->session);}}
 if(action==3){ps_recording_stop(u->recording);u->record_current=0;if(!ps_workspace_pause(a))return;if(w->session->replay){uint64_t first,last;ps_workspace_history(a,&first,&last);(void)ps_viewer_sample(&a->viewer,first);}else if(ps_workbench_call(w,"reset","{}",1))u->failed=0;ps_workspace_fit(a);}
 if(action==4){u->follow=0;ps_workspace_fit(a);}
 if(action==5){u->speed=(u->speed+1)%4;u->elapsed=0;}
 if(action>=6&&action<=8){u->tab=action-6;u->files=0;a->form.show_draft=u->tab==1;a->scroll=0;}
 if(action==9){u->files=!u->files;a->form.show_draft=!u->files&&u->tab==1;a->scroll=0;}
 if(action==23)u->follow=!u->follow;
 if(action==10)u->show_bounds=!u->show_bounds;
 if(action>=11&&action<=14&&!u->active){uint64_t first,last;ps_workspace_history(a,&first,&last);uint64_t at=a->viewer.sample;
  uint64_t sample=action==13?first:action==14?last:action==11?(at>first?at-1:first):(at<last?at+1:last);(void)ps_workspace_seek(a,sample);}
 if(action==15&&!u->active){if(ps_workspace_pause(a)&&ps_workbench_apply(w,0)){ps_recording_stop(u->recording);u->record_current=0;u->failed=0;snprintf(u->loaded,sizeof(u->loaded),"%s",w->session->experiment.name);ps_workspace_story(a);ps_workspace_fit(a);}}
 if(action==16){*w->draft=w->session->experiment;ps_workbench_fields(w);w->draft_dirty=0;strcpy(w->notice,"Unapplied edits discarded; accepted experiment retained.");}
 if(action==17)a->form.page=(a->form.page+1)%4;
 if(action==18&&w->draft->physical.count&&!w->draft_dirty){w->body=(w->body+1)%w->draft->physical.count;ps_workbench_fields(w);}
 if(action==19||action==20)(void)ps_library_open(a,u->selected,action==20);
 if(action==21&&u->page)u->page--;if(action==22)u->page++;

 if(action>=40&&action<=43){
  if(action==40&&w->draft_dirty){strcpy(w->notice,"Apply or discard parameter edits before opening a file.");return;}
  if(!ps_workspace_pause(a)||!ps_workspace_dialog(w->path,sizeof(w->path),action!=40,0))return;
  if(action==40&&strlen(w->path)>4&&!strcmp(w->path+strlen(w->path)-4,".psr")){(void)ps_workspace_open_recording(a,w->path);return;}
  if(!ps_workspace_pause(a))return;
  if(action==40){if(w->draft_dirty){strcpy(w->notice,"Apply or discard edits before opening a file.");return;}if(!ps_attachment_open(a,w->path)){u->failed=0;snprintf(u->loaded,sizeof(u->loaded),"%s",w->session->experiment.name);a->viewer.selected=c->particles.count?c->particles.live[0].id:0;u->files=0;u->tab=0;u->record_current=0;ps_workspace_story(a);ps_workspace_fit(a);}}
  else {const char *ops[]={"scenario_save","checkpoint_save","result_export"};(void)ps_workbench_file(w,ops[action-41]);}
 }
}
int ps_workspace_event(PsAttachment *a,const SDL_Event *event){
 PsWorkspace *u=&a->workspace;
 if(event->type==SDL_MOUSEBUTTONDOWN&&event->button.button==SDL_BUTTON_LEFT){
  if(kit_ui_point_in_rect(u->search_bounds,event->button.x,event->button.y)){ps_form_ui_blur(a);u->search_focus=1;SDL_StartTextInput();return 1;}
  u->search_focus=0;
  if(!u->active&&kit_ui_point_in_rect(u->timeline,event->button.x,event->button.y)){
   uint64_t first,last;ps_workspace_history(a,&first,&last);double fraction=fmax(0,fmin(1,(event->button.x-u->timeline.x)/u->timeline.width));
   (void)ps_workspace_seek(a,first+(uint64_t)(fraction*(last-first)));return 1;
  }
  if(kit_ui_point_in_rect(a->canvas,event->button.x,event->button.y)){
   double best=1e20;uint64_t id=0;
   unsigned count=ps_workspace_display_count(a);for(unsigned i=0;i<count;i++){const PsParticle *p=ps_workspace_display_body(a,i);if(!p)continue;double xy[2];ps_viewer_project(&a->viewer,p->x,a->canvas.width,a->canvas.height,xy);double d=hypot(event->button.x-a->canvas.x-xy[0],event->button.y-a->canvas.y-xy[1]);if(d<fmax(8,p->radius*a->viewer.camera.scale_px_per_world_unit)&&d<best){best=d;id=p->id;}}
   if(id)a->viewer.selected=id;
  }
 }
 if(u->search_focus){KitUiTextEventResult r=kit_ui_text_event_sdl(&u->search_edit,event);if(r.changed)u->page=0;if(r.submit||r.cancel){u->search_focus=0;SDL_StopTextInput();}if(r.consumed)return 1;}
 if(u->files||u->tab==1||u->tab==3){if(ps_form_ui_event(a,event))return 1;}
 if(event->type==SDL_MOUSEMOTION&&a->dragging)u->follow=0;
 if(event->type==SDL_MOUSEWHEEL){int x,y;SDL_GetMouseState(&x,&y);if(u->tab!=1&&!u->files&&x>=a->inspector.x&&y>=a->inspector.y){KitRenderRect area=a->inspector;if(u->tab==3){area.y=310;area.height=a->height-460;}KitUiScrollResult result=kit_ui_eval_scroll(area,a->scroll,a->presentation.content_height,(float)event->wheel.y);a->scroll=result.offset_y;return 1;}if(x<288){if(event->wheel.y<0)u->page++;else if(u->page)u->page--;return 1;}}
 if(event->type==SDL_KEYDOWN&&!event->key.repeat&&a->form.active<0){
  if(event->key.keysym.sym==SDLK_SPACE){ps_workspace_action(a,1);return 1;}
  if(event->key.keysym.sym==SDLK_f){ps_workspace_fit(a);return 1;}
  if(event->key.keysym.sym==SDLK_LEFT||event->key.keysym.sym==SDLK_RIGHT){ps_workspace_action(a,event->key.keysym.sym==SDLK_LEFT?11:12);return 1;}
 }
 return 0;
}
static KitRenderVec2 project(PsAttachment *a,const double p[3]){double xy[2];ps_viewer_project(&a->viewer,p,a->canvas.width,a->canvas.height,xy);return (KitRenderVec2){a->canvas.x+(float)xy[0],a->canvas.y+(float)xy[1]};}
static int line(PsAttachment *a,KitRenderFrame *f,const double p[3],const double q[3],KitRenderColor color){KitRenderLineCommand l={project(a,p),project(a,q),1.2f,color,{0,0,1,1}};return kit_render_push_line(f,&l).code==CORE_OK;}
static int geometry(PsAttachment *a,KitRenderFrame *f){
 const PsWorld *w=ps_workspace_display_world(a);int ok=1;
 for(unsigned plane=0;plane<w->plane_count;plane++){
  const PsPlane *p=&w->planes[plane];double n[3],v[3],t[3],center[3]={a->viewer.camera.target.x,a->viewer.camera.target.y,a->viewer.camera.target.z};
  memcpy(n,p->normal,sizeof(n));double dot=-p->offset;for(unsigned k=0;k<3;k++)dot+=center[k]*n[k];for(unsigned k=0;k<3;k++)center[k]-=dot*n[k];
  double seed[3]={0,0,1};if(fabs(n[2])>.9){seed[0]=1;seed[2]=0;}
  for(unsigned k=0;k<3;k++)t[k]=n[(k+1)%3]*seed[(k+2)%3]-n[(k+2)%3]*seed[(k+1)%3];double norm=hypot(hypot(t[0],t[1]),t[2]);for(unsigned k=0;k<3;k++)t[k]/=norm;
  for(unsigned k=0;k<3;k++)v[k]=n[(k+1)%3]*t[(k+2)%3]-n[(k+2)%3]*t[(k+1)%3];
  double span=fmax(a->canvas.width,a->canvas.height)/a->viewer.camera.scale_px_per_world_unit;
  for(int i=-5;i<=5;i++)for(unsigned axis=0;axis<2;axis++){double x[3],y[3];for(unsigned k=0;k<3;k++){double across=axis?t[k]:v[k],along=axis?v[k]:t[k];x[k]=center[k]+across*i*span/10-along*span;y[k]=center[k]+across*i*span/10+along*span;}ok&=line(a,f,x,y,(KitRenderColor){49,91,87,255});}
 }
 if(a->workspace.show_bounds){double corners[8][3];for(unsigned i=0;i<8;i++)for(unsigned j=0;j<3;j++)corners[i][j]=(i&(1u<<j))?w->max[j]:w->min[j];for(unsigned i=0;i<8;i++)for(unsigned j=0;j<3;j++)if(!(i&(1u<<j)))ok&=line(a,f,corners[i],corners[i|(1u<<j)],(KitRenderColor){90,100,120,255});}
 unsigned count=ps_workspace_display_count(a);
 for(unsigned i=0;i<count;i++){
  const PsParticle *p=ps_workspace_display_body(a,i);if(!p)continue;KitRenderVec2 xy=project(a,p->x);float radius=(float)(p->radius*a->viewer.camera.scale_px_per_world_unit);float marker=fmaxf(5,radius);
  if(p->id==a->viewer.selected)ok&=box(f,(KitRenderRect){xy.x-marker-2,xy.y-marker-2,2*marker+4,2*marker+4},(KitRenderColor){235,240,248,255},marker+2);
  ok&=box(f,(KitRenderRect){xy.x-radius,xy.y-radius,2*radius,2*radius},(KitRenderColor){65,188,190,255},radius);
  if(radius<5)ok&=box(f,(KitRenderRect){xy.x-3,xy.y-3,6,6},(KitRenderColor){65,188,190,255},3);
  if(p->rotational){const double *q=p->orientation;double end[3]={p->x[0]+p->radius*2*(q[1]*q[3]+q[0]*q[2]),p->x[1]+p->radius*2*(q[2]*q[3]-q[0]*q[1]),p->x[2]+p->radius*(1-2*(q[1]*q[1]+q[2]*q[2]))};ok&=line(a,f,p->x,end,(KitRenderColor){20,40,50,255});}
  if(i<PS_TRACK_CAP&&(count<=12||p->id==a->viewer.selected)){snprintf(a->captions[i],sizeof(a->captions[i]),"Sphere %llu",U(p->id));ok&=text(f,count==3&&!w->plane_count?xy.x-radius:xy.x+marker+8,count==3&&!w->plane_count?xy.y-radius-12:xy.y,a->captions[i]);}
 }
 return ok;
}
int ps_workspace_render(PsAttachment *a,KitRenderContext *render,KitRenderCommandBuffer *commands){
 if(!ps_workspace_layout(a,a->width,a->height))return 0;
 PsWorkspace *u=&a->workspace;const PsClock *c=&a->viewer.snapshot->clock;
 commands->count=0;KitRenderFrame f;if(kit_render_begin_frame(render,a->width,a->height,commands,&f).code!=CORE_OK)return 0;int ok=kit_render_push_clear(&f,(KitRenderColor){20,23,30,255}).code==CORE_OK;
 ok&=box(&f,(KitRenderRect){0,62,292,(float)a->height-62},(KitRenderColor){25,29,37,255},0);
 snprintf(u->status,sizeof(u->status),"%s  |  %s%s",u->record_view?u->recording->name:u->loaded,u->record_view?"RECORDING / solver-free":a->workbench->session->replay?"Reference result":u->failed?"Refused":u->active?"Running":c->completed_steps==c->total_steps?"Complete":"Paused",a->workbench->draft_dirty?"  |  unapplied parameter edits":"");
 ok&=kit_ui_clip_push(&a->ui,&f,(KitRenderRect){96,8,(float)a->width-556,48}).code==CORE_OK;ok&=text(&f,100,39,u->status);ok&=kit_ui_clip_pop(&a->ui,&f).code==CORE_OK;ok&=box(&f,a->canvas,(KitRenderColor){27,32,41,255},0);
 ok&=kit_ui_clip_push(&a->ui,&f,a->canvas).code==CORE_OK;ok&=geometry(a,&f);ok&=ps_workspace_overlay(a,&f);
 if(u->pending_open>=0)ok&=text(&f,a->canvas.x+12,a->canvas.y+128,"Unapplied parameters: resolve edits before switching.");ok&=kit_ui_clip_pop(&a->ui,&f).code==CORE_OK;
 for(unsigned i=0;i<u->control_count;i++){
  KitUiButtonSpec spec={u->labels[i],KIT_UI_BUTTON_VARIANT_DEFAULT,kit_ui_interaction_button_state(&a->surface.interaction,&u->controls[i],0)};
  KitUiButtonAppearance appearance;KitUiButtonLayout layout;KitRenderTextMetrics m;
  ok&=kit_ui_measure_text(&a->ui,CORE_FONT_ROLE_UI_REGULAR,CORE_FONT_TEXT_SIZE_BASIC,u->labels[i],&m).code==CORE_OK;
  kit_ui_button_appearance_preset(KIT_UI_BUTTON_APPEARANCE_ROUNDED,&appearance);kit_ui_button_layout_init(&layout,8,16);
  ok&=kit_ui_draw_button_spec_appearance(&a->ui,&f,u->controls[i].bounds,&spec,&layout,&appearance).code==CORE_OK;
 }
 ok&=box(&f,u->search_bounds,(KitRenderColor){35,41,52,255},3);
 KitUiTextPresentationOptions search_options={u->search_bounds,20,1,0,0,u->search_focus,1};search_options.viewport.x+=6;search_options.viewport.width-=12;
 ok&=kit_ui_text_presentation_build(&u->search_view,&u->search_edit,&search_options,measure,&a->ui).code==CORE_OK;
 KitUiTextPresentationColors search_colors={{70,120,180,150},{240,240,245,255},{120,180,220,255}};
 ok&=kit_ui_text_presentation_render(&a->ui,&f,&u->search_view,CORE_FONT_ROLE_UI_REGULAR,CORE_FONT_TEXT_SIZE_BASIC,CORE_THEME_COLOR_TEXT_PRIMARY,&search_colors).code==CORE_OK;
 if(!u->search[0]&&!u->search_focus)ok&=text(&f,20,92,"Search experiments...");
 unsigned indices[PS_LIBRARY_COUNT],count=ps_library_matches(u,indices,PS_LIBRARY_COUNT);snprintf(a->example_caption,sizeof(a->example_caption),"%u matches | selected: %.21s",count,u->items[u->selected].entry->title);ok&=text(&f,12,177,a->example_caption);
 const PsRecordFrame *shown=ps_workspace_record_frame(a);uint64_t rate=shown?u->recording->rate:c->now.timebase.ticks_per_second,step_ticks=shown?u->recording->step_ticks:c->step.ticks,total=shown?u->recording->total_steps:c->total_steps;
 snprintf(a->clock_caption,sizeof(a->clock_caption),"%.6g / %.6g s | step %.6g s%s",(double)(shown?shown->ticks:a->viewer.sample*c->step.ticks)/rate,(double)total*step_ticks/rate,(double)step_ticks/rate,u->recording&&u->recording->status==PS_RECORD_CAPTURING?" | recording every step":u->recording&&u->recording->status==PS_RECORD_EXHAUSTED?" | capture budget exhausted":"");
 ok&=text(&f,310,81,a->clock_caption);
 snprintf(u->scope,sizeof(u->scope),"%.45s",u->items[u->selected].entry->scope);ok&=text(&f,12,a->height-153,u->scope);
 const char *description=ps_library_description(&u->items[u->selected]);
 /* Separate fixed backing for the two preview lines, alive through frame submission. */
 char *preview=a->notice;snprintf(preview,sizeof(a->notice),"%s",description);char *second=strchr(preview,'\n');if(second){*second++=0;ok&=text(&f,12,a->height-177,second);}ok&=text(&f,12,a->height-198,preview);
 ok&=box(&f,u->timeline,(KitRenderColor){55,66,82,255},3);uint64_t first,last;ps_workspace_history(a,&first,&last);
 float fraction=last>first?fmaxf(0,fminf(1,((float)ps_workspace_sample(a)-(float)first)/(float)(last-first))):1;
 ok&=box(&f,(KitRenderRect){u->timeline.x+fraction*(u->timeline.width-5),u->timeline.y-3,5,20},(KitRenderColor){90,190,200,255},2);
 snprintf(u->history,sizeof(u->history),"%s %.6g..%.6g s | %s",u->record_view||u->record_current?"Recorded":"Retained",(double)first*step_ticks/rate,(double)last*step_ticks/rate,first?"PARTIAL: beginning unavailable":last<total?"run in progress":"complete interval");ok&=text(&f,310,a->height-60,u->history);
 if(u->files){ok&=text(&f,a->inspector.x+12,160,"FILES | buttons open a file chooser");ok&=ps_form_ui_render(a,&f);}
 else if(u->tab==1)ok&=ps_form_ui_render(a,&f);
 else {
  if(u->tab==3){ps_workspace_recording_text(a);ok&=ps_form_ui_render(a,&f);ok&=text(&f,a->inspector.x+12,a->height-143,"Recording path (or use Open / Save)");}
  else if(u->tab==2&&u->record_view){snprintf(u->detail,sizeof(u->detail),"RECORDING PROVENANCE\n\nEngine %s\nScenario %s\nSource instance %s\n\nThese are copied accepted poses.\nNo contact ledger or solver checkpoint\nis reconstructed from this recording.",u->recording->engine,u->recording->scenario,u->recording->instance);}
  else if(u->tab==2){if(!ps_viewer_summary(&a->viewer,u->detail,sizeof(u->detail)))ok=0;}else ps_workspace_state_text(a);
  KitUiTextEdit edit;KitUiTextPresentationOptions opts={a->inspector,21,1,a->scroll,1,0,0};if(u->tab==3){opts.viewport.y=310;opts.viewport.height=a->height-460;}opts.viewport.x+=8;opts.viewport.width-=16;
  ok&=kit_ui_text_bind(&edit,u->detail,sizeof(u->detail),0).code==CORE_OK;
  ok&=kit_ui_text_presentation_build(&a->presentation,&edit,&opts,measure,&a->ui).code==CORE_OK;
  KitUiTextPresentationColors colors={{80,140,210,120},{230,230,240,255},{120,180,220,255}};
  ok&=kit_ui_text_presentation_render(&a->ui,&f,&a->presentation,CORE_FONT_ROLE_UI_REGULAR,CORE_FONT_TEXT_SIZE_BASIC,CORE_THEME_COLOR_TEXT_PRIMARY,&colors).code==CORE_OK;
 }
 ok&=text(&f,310,a->height-12,a->workbench->notice);
 CoreResult end=kit_render_end_frame(render,&f);return ok&&end.code==CORE_OK;
}
