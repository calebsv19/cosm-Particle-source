/* Experiment presentation policy. Never advances a solver or invents a pose. */
#include "attachment.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
void ps_workspace_story(PsAttachment *a){
 PsWorkspace *u=&a->workspace;const PsExperiment *e=&a->workbench->session->experiment;
 const char *name=u->record_view?u->recording->name:e->name;
 u->story=!strcmp(name,"Exact clock")?1:!strcmp(name,"Gravity spheres")?2:!strcmp(name,"Floor collector")?3:!strcmp(name,"Analytical airflow collector")?4:!strcmp(name,"Contact: rolling spheres")?5:0;
 const PsWorld *w=ps_workspace_display_world(a);unsigned count=ps_workspace_display_count(a);int any=0;
 for(unsigned i=0;i<count;i++){const PsParticle *p=ps_workspace_display_body(a,i);if(!p)continue;for(unsigned k=0;k<3;k++){double lo=p->x[k]-p->radius,hi=p->x[k]+p->radius;if(!any||lo<u->frame_lo[k])u->frame_lo[k]=lo;if(!any||hi>u->frame_hi[k])u->frame_hi[k]=hi;}any=1;}
 if(!any)for(unsigned k=0;k<3;k++){u->frame_lo[k]=-1;u->frame_hi[k]=1;}
 if(u->story>=2&&u->story<=4){double lo[3]={-1,-1,u->story==2?w->min[2]-.5:-.5},hi[3]={3,1,5};
  if(!u->record_view){for(unsigned i=0;i<e->physical.count;i++){const PsParticle *p=&e->physical.initial[i];for(unsigned k=0;k<3;k++){lo[k]=fmin(lo[k],p->x[k]-p->radius-.5);hi[k]=fmax(hi[k],p->x[k]+p->radius+.5);}}if(w->plane_count&&fabs(w->planes[0].normal[2])>.99)lo[2]=fmin(lo[2],w->planes[0].offset-.5);}
  memcpy(u->frame_lo,lo,sizeof(lo));memcpy(u->frame_hi,hi,sizeof(hi));}
 else if(w->plane_count){if(u->frame_lo[2]>0)u->frame_lo[2]=0;u->frame_hi[2]+=fmax(.15,(u->frame_hi[2]-u->frame_lo[2])*.3);}
 u->follow=0;
}
double ps_workspace_speed(const PsAttachment *a){
 const PsWorkspace *u=&a->workspace;if(u->speed<3)return u->speed==0?.125:u->speed==1?1:4;
 const PsClock *c=&a->workbench->session->clock;double duration=u->record_view?(double)u->recording->total_steps*u->recording->step_ticks/u->recording->rate:(double)c->total_steps*c->step.ticks/c->now.timebase.ticks_per_second;
 /* Give short experiments four seconds of presentation, preserving exact ticks. */
 return duration>0?fmin(1,duration/4):1;
}
void ps_workspace_auto_record(PsAttachment *a){
 PsWorkspace *u=&a->workspace;PsSession *s=a->workbench->session;
 if(s->replay||s->clock.completed_steps||s->clock.total_steps>=PS_RECORD_FRAMES||s->clock.particles.count>PS_RECORD_BODIES)return;
 PsRecording *candidate=NULL;if(!ps_recording_begin(s,&candidate)){ps_recording_free(u->recording);u->recording=candidate;u->record_current=1;}
}
static int text(KitRenderFrame *f,float x,float y,const char *s){KitRenderTextCommand t={{x,y},s,CORE_FONT_ROLE_UI_REGULAR,CORE_FONT_TEXT_SIZE_BASIC,CORE_THEME_COLOR_TEXT_PRIMARY,{0,0,1,1}};return kit_render_push_text(f,&t).code==CORE_OK;}
static int stroke(KitRenderFrame *f,float x,float y,float xx,float yy,KitRenderColor color){KitRenderLineCommand l={{x,y},{xx,yy},1.4f,color,{0,0,1,1}};return kit_render_push_line(f,&l).code==CORE_OK;}
static void project(PsAttachment *a,const double p[3],float *x,float *y){double xy[2];ps_viewer_project(&a->viewer,p,a->canvas.width,a->canvas.height,xy);*x=a->canvas.x+(float)xy[0];*y=a->canvas.y+(float)xy[1];}
static int worldline(PsAttachment *a,KitRenderFrame *f,const double p[3],const double q[3],KitRenderColor c){float x,y,xx,yy;project(a,p,&x,&y);project(a,q,&xx,&yy);return stroke(f,x,y,xx,yy,c);}
static double now(const PsAttachment *a){const PsRecordFrame *f=ps_workspace_record_frame(a);const PsClock *c=&a->viewer.snapshot->clock;return f?(double)f->ticks/a->workspace.recording->rate:(double)a->viewer.sample*c->step.ticks/c->now.timebase.ticks_per_second;}
int ps_workspace_overlay(PsAttachment *a,KitRenderFrame *f){
 PsWorkspace *u=&a->workspace;const PsClock *c=&a->viewer.snapshot->clock;int ok=1;float left=a->canvas.x+16,top=a->canvas.y+24;
 const char *purpose[]={"Observe the accepted physical state","Exact clock | no particles in this experiment","Uniform gravity | free fall, no collision floor","Floor collector | fall, impact, deposition","Airflow collector | prescribed flow with weak drag","Slide to roll | short transition, small displacement"};
 ok&=text(f,left,top,purpose[u->story]);
 const PsWorld *w=ps_workspace_display_world(a);double scale=a->viewer.camera.scale_px_per_world_unit;double unit=pow(10,floor(log10(100/scale)));if(unit*scale<40)unit*=5;
 snprintf(u->overlay[0],180,"%.5g m | fixed world scale%s",unit,u->follow?" | following":"");
 float base=a->canvas.y+a->canvas.height-22;ok&=stroke(f,left,base,left+(float)(unit*scale),base,(KitRenderColor){180,195,215,255});ok&=text(f,left,base-12,u->overlay[0]);
 if(u->story==1){
  snprintf(u->overlay[1],180,"Elapsed physical time: %.6f s",now(a));snprintf(u->overlay[2],180,"Accepted step: %llu / %llu",(unsigned long long)ps_workspace_sample(a),(unsigned long long)c->total_steps);snprintf(u->overlay[3],180,"Rate: %llu ticks/s | step: %llu ticks",(unsigned long long)c->now.timebase.ticks_per_second,(unsigned long long)c->step.ticks);
  ok&=text(f,left,top+80,u->overlay[1]);ok&=text(f,left,top+115,u->overlay[2]);ok&=text(f,left,top+150,u->overlay[3]);
  double fraction=(double)ps_workspace_sample(a)/c->total_steps;KitRenderRectCommand bar={{left,top+180,(float)(fraction*(a->canvas.width-32)),16},4,{65,188,190,255},{0,0,1,1}};ok&=kit_render_push_rect(f,&bar).code==CORE_OK;return ok;
 }
 /* Side-view metric reference is an annotation, never a collision surface. */
 if(u->story>=2&&u->story<=4){
  double x=-.5;for(int z=u->story==2?-10:0;z<=4;z+=2){double p[3]={x,0,z},q[3]={x+.12,0,z};ok&=worldline(a,f,p,q,(KitRenderColor){100,120,150,255});float px,py;project(a,p,&px,&py);unsigned k=(unsigned)(z+10)/2+5;snprintf(u->overlay[k],180,"%d m",z);ok&=text(f,px-36,py,u->overlay[k]);}
  double p[3]={x,0,u->story==2?-10:0},q[3]={x,0,4};ok&=worldline(a,f,p,q,(KitRenderColor){100,120,150,255});
  if(w->plane_count)snprintf(u->overlay[20],180,"Green plane: collision floor, z = %.5g m",w->planes[0].offset);
  else snprintf(u->overlay[20],180,"Ruler: reference only | lower escape bound %.5g m",w->min[2]);
  ok&=text(f,left,top+22,u->overlay[20]);
  if(u->record_view)snprintf(u->overlay[4],180,"Pose recording | forces are not stored");else snprintf(u->overlay[4],180,"Gravity z: %+.4g m/s2%s",a->workbench->session->experiment.physical.world.gravity[2],u->story==4?" | prescribed airflow":"");ok&=text(f,left,top+44,u->overlay[4]);
 }
 /* Trace sampled accepted positions. Complete recordings retain every tick. */
 const PsRecording *r=u->recording;int recorded=r&&(u->record_view||u->record_current);unsigned end=recorded?(u->record_view?u->record_cursor:r->count-1):0;
 if(recorded){
  unsigned stride=end/240+1;
  for(unsigned b=0;b<r->frames[0].count;b++){const PsParticle *last=NULL;for(unsigned i=0;i<=end;i+=stride){const PsRecordFrame *frame=&r->frames[i];const PsParticle *p=NULL;for(unsigned j=0;j<frame->count;j++)if(frame->bodies[j].id==r->frames[0].bodies[b].id)p=&frame->bodies[j];if(p&&last)ok&=worldline(a,f,last->x,p->x,(KitRenderColor){105,145,170,255});last=p;}}
 }else for(unsigned b=0;b<c->particles.track_count;b++){const PsTrajectory *track=&c->particles.tracks[b];const PsParticle *last=NULL;for(unsigned i=0;i<track->count;i++){const PsTrajectoryEntry *e=&track->entries[(track->first+i)%PS_TRACK_SAMPLES];if(e->sample>a->viewer.sample)break;if(last)ok&=worldline(a,f,last->x,e->particle.x,(KitRenderColor){105,145,170,255});last=&e->particle;}}
 unsigned count=ps_workspace_display_count(a),deposited=0;const PsParticle *selected=NULL;for(unsigned i=0;i<count;i++){const PsParticle *p=ps_workspace_display_body(a,i);if(!p)continue;if(p->deposited)deposited++;if(p->id==a->viewer.selected)selected=p;}
 if(!count&&u->story){ok&=text(f,left,top+80,"Sphere escaped the world bounds. The run clock continues.");ok&=text(f,left,top+102,"Use Reset or the recorded timeline to inspect the fall.");}
 else if(deposited){snprintf(u->overlay[16],180,"Deposited on floor: %u sphere%s",deposited,deposited==1?"":"s");ok&=text(f,left,top+80,u->overlay[16]);}
 if(selected){
  /* Direction arrow is normalized and explicitly labelled, not a scaled velocity length. */
  double speed=hypot(hypot(selected->v[0],selected->v[1]),selected->v[2]);if(speed>1e-9){double tip[3];for(unsigned k=0;k<3;k++)tip[k]=selected->x[k]+selected->v[k]/speed*45/scale;float x,y,xx,yy;project(a,selected->x,&x,&y);project(a,tip,&xx,&yy);ok&=stroke(f,x,y,xx,yy,(KitRenderColor){240,194,94,255});double norm=hypot(xx-x,yy-y);if(norm>1){double dx=(xx-x)/norm,dy=(yy-y)/norm;ok&=stroke(f,xx,yy,xx-(float)(8*dx+4*dy),yy-(float)(8*dy-4*dx),(KitRenderColor){240,194,94,255});}snprintf(u->overlay[17],180,"Velocity direction | %.5g m/s",speed);ok&=text(f,left,top+66,u->overlay[17]);}
  if(u->story==5){
   double initial=a->workbench->session->experiment.physical.initial[0].x[0];if(recorded)for(unsigned j=0;j<r->frames[0].count;j++)if(r->frames[0].bodies[j].id==selected->id)initial=r->frames[0].bodies[j].x[0];double mm=(selected->x[0]-initial)*1000;
   snprintf(u->overlay[18],180,"Displacement x: %+.6g mm | slip: %+.5g m/s",mm,selected->v[0]-selected->radius*selected->omega[1]);ok&=text(f,left,top+44,u->overlay[18]);
   ok&=text(f,left,top+100,"Displacement instrument | 0 to 10 mm (magnified)");
   ok&=stroke(f,left,top+120,left+240,top+120,(KitRenderColor){100,120,150,255});float at=left+(float)fmax(0,fmin(240,mm*24));ok&=stroke(f,at,top+108,at,top+132,(KitRenderColor){240,194,94,255});
  }
 }
 if(u->failed)ok&=text(f,left,top+100,"Run refused at the supported limit; accepted state retained.");
 if(!u->record_view&&!a->workbench->session->replay&&c->total_steps>=PS_RECORD_FRAMES)ok&=text(f,left,base-62,"Long run: live history is bounded; full capture exceeds 4097 states.");
 if(u->story==4&&!u->record_view){double flow=a->workbench->session->experiment.physical.world.field.knots[0].velocity[0];snprintf(u->overlay[21],180,"Flow x: %+.5g m/s | compare particle vx in State",flow);ok&=text(f,left,top+88,u->overlay[21]);}
 if(!u->record_view&&a->workbench->session->replay){uint64_t first,last;ps_workspace_history(a,&first,&last);snprintf(u->overlay[19],180,"%s reference history: %.6g to %.6g s",first?"PARTIAL":"Complete",(double)first*c->step.ticks/c->now.timebase.ticks_per_second,(double)last*c->step.ticks/c->now.timebase.ticks_per_second);ok&=text(f,left,base-40,u->overlay[19]);}
 return ok;
}
void ps_workspace_state_text(PsAttachment *a){
 PsWorkspace *u=&a->workspace;const PsClock *c=&a->viewer.snapshot->clock;const PsParticle *p=NULL;unsigned deposited=0;
 for(unsigned i=0;i<ps_workspace_display_count(a);i++){const PsParticle *b=ps_workspace_display_body(a,i);if(b&&b->deposited)deposited++;if(b&&b->id==a->viewer.selected)p=b;}
 char values[1500],flow[180]="Small rings are selection markers.\nPhysical sphere radius is unchanged.\nArrow shows velocity direction only.";
 if(u->story==4&&!u->record_view)snprintf(flow,sizeof(flow),"Flow x: %+.6g m/s; weak drag here.\nCompare particle vx with flow velocity.",a->workbench->session->experiment.physical.world.field.knots[0].velocity[0]);if(u->story==1)snprintf(values,sizeof(values),"CLOCK INSTRUMENT\nRate: %llu ticks/s\nTicks per step: %llu\nNo particles in this experiment.",(unsigned long long)c->now.timebase.ticks_per_second,(unsigned long long)c->step.ticks);
 else if(p){double x0=p->x[0];for(unsigned i=0;i<a->workbench->session->experiment.physical.count;i++)if(a->workbench->session->experiment.physical.initial[i].id==p->id)x0=a->workbench->session->experiment.physical.initial[i].x[0];if(u->record_view)for(unsigned i=0;i<u->recording->frames[0].count;i++)if(u->recording->frames[0].bodies[i].id==p->id)x0=u->recording->frames[0].bodies[i].x[0];
 snprintf(values,sizeof(values),"SPHERE %llu | %s\n\nPosition (m):\n x %+.6g   y %+.6g\n z %+.6g\nVelocity (m/s):\n x %+.6g   y %+.6g\n z %+.6g\nSpeed: %.6g m/s\nDisplacement x: %+.6g mm\nSpin y: %+.6g rad/s\nSlip / axial vx: %+.6g m/s\nMass: %.6g kg | radius: %.6g m",(unsigned long long)p->id,p->deposited?"deposited":"accepted",p->x[0],p->x[1],p->x[2],p->v[0],p->v[1],p->v[2],hypot(hypot(p->v[0],p->v[1]),p->v[2]),(p->x[0]-x0)*1000,p->omega[1],ps_workspace_display_world(a)->plane_count?p->v[0]-p->radius*p->omega[1]:p->v[0],p->mass,p->radius);
 }else snprintf(values,sizeof(values),"%s\nUse Reset or the timeline to inspect\nan earlier accepted state.",ps_workspace_display_count(a)?"Select a sphere in the viewport.":c->world.enabled?"No bodies remain: sphere escaped.":"No particles in this experiment.");
 uint64_t first,last;ps_workspace_history(a,&first,&last);
 snprintf(u->detail,sizeof(u->detail),"%s\n%s | %.6g s\nStep %llu / %llu\n\n%s\n\nVisible: %u | deposited: %u\n%s\n\n%s\n\n%s",u->record_view?u->recording->name:u->loaded,u->record_view?"Recorded accepted state":a->workbench->session->replay?"Reference samples":a->viewer.sample==c->completed_steps?"Live accepted state":"Retained accepted state",now(a),(unsigned long long)ps_workspace_sample(a),(unsigned long long)(u->record_view?u->recording->total_steps:c->total_steps),values,ps_workspace_display_count(a),deposited,u->failed?"Run refused; accepted state retained.":c->completed_steps==c->total_steps?"Declared duration complete.":"",first?"PARTIAL history: beginning unavailable.":u->record_current||u->record_view?"Recorded from time zero; exact poses.":"History starts at time zero.",flow);
}
