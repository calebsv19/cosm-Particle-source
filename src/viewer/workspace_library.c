/* App catalogue composition. Artifact admission remains in the dispatcher. */
#include "attachment.h"
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static const PsCorpusEntry templates[]={
 {"clock","Exact clock","Editable starter template"},{"gravity","Uniform gravity / free fall","Editable starter template"},
 {"collector","Floor collector","Editable starter template"},{"airflow","Analytical airflow collector","Editable starter template"},
 {"rolling","Contact: rolling spheres","Editable starter template"}};
static const PsCorpusEntry recordings[]={
 {"two-sphere-arrival","Recording: two-sphere arrival","Complete accepted-state replay"},
 {"bounce-settling","Recording: bounce and settling","Complete accepted-state replay"},
 {"supported-rolling","Recording: supported rolling","Complete accepted-state replay"},
 {"three-sphere-arrival","Recording: three-sphere arrival","Complete accepted-state replay"}};
static const PsCorpusEntry three={"three_sphere_arrival","Three-sphere plastic arrival","3 axial spheres / plastic simultaneous arrival / 2 s / quiet tail"};
void ps_workspace_init(PsAttachment *a){
 PsWorkspace *u=&a->workspace;memset(u,0,sizeof(*u));
 const char *vars[]={"PARTICLE_SIM_FRICTIONAL_CORPUS_ROOT","PARTICLE_SIM_DYNAMIC_CORPUS_ROOT","PARTICLE_SIM_CORPUS_ROOT"};
 for(unsigned bank=0;bank<4;bank++){
  unsigned n=bank==0?20:bank==1?28:bank==2?16:5;
  for(unsigned i=0;i<n;i++){
   PsLibraryItem *item=&u->items[u->count++];item->bank=bank;item->index=i;
   item->entry=bank==0?ps_workbench_frictional_entry(i):bank==1?ps_workbench_dynamic_entry(i):bank==2?ps_workbench_corpus_entry(i):&templates[i];
   item->result=bank==0?i<18:bank==1?i<26:bank==2?i<15:0;
   const char *root=bank<3?getenv(vars[bank]):NULL;if(root&&ps_path_valid(root))snprintf(item->root,sizeof(item->root),"%s",root);
  }
 }
 PsLibraryItem *demo=&u->items[u->count++];demo->bank=4;demo->entry=&three;
 (void)kit_ui_text_bind(&u->search_edit,u->search,sizeof(u->search),KIT_UI_TEXT_SINGLE_LINE);
 for(unsigned i=0;i<4;i++){PsLibraryItem *clip=&u->items[u->count++];clip->bank=5;clip->index=i;clip->entry=&recordings[i];const char *root=getenv("PARTICLE_SIM_RECORDING_ROOT");if(root&&ps_path_valid(root))snprintf(clip->root,sizeof(clip->root),"%s",root);}
 u->pending_open=-1;u->loaded_index=65;u->selected=65;u->speed=3;u->follow=0;snprintf(u->loaded,sizeof(u->loaded),"%s",a->workbench->session->experiment.name);
}
static int contains(const char *text,const char *query){
 for(;*text;text++){const char *a=text,*b=query;while(*a&&*b&&tolower((unsigned char)*a)==tolower((unsigned char)*b)){a++;b++;}if(!*b)return 1;}return !*query;
}
static int matches(const PsWorkspace *u,unsigned i){
 const PsLibraryItem *p=&u->items[i];
 if(u->filter==0&&!(p->bank==3||p->bank==4||i==11||i==13||i==14))return 0;
 if(u->filter==1&&p->bank>=3)return 0;
 if(u->filter==2&&p->bank!=3)return 0;
 if(u->filter==3&&p->bank!=5)return 0;
 if(u->filter==5&&(p->bank>=3||p->result))return 0;
 return contains(p->entry->title,u->search)||contains(p->entry->scope,u->search)||contains(p->entry->name,u->search);
}
unsigned ps_library_matches(const PsWorkspace *u,unsigned *indices,unsigned capacity){
 unsigned count=0;
 /* Put approachable demonstrations before the technical fixture banks. */
 for(unsigned pass=0;pass<2;pass++)for(unsigned i=0;i<u->count;i++){
  if((i>=64)!=(pass==0)||!matches(u,i))continue;
  if(count<capacity)indices[count]=i;count++;
 }
 return count;
}
int ps_library_open(PsAttachment *a,unsigned index,int result){
 PsWorkspace *u=&a->workspace;PsWorkbench *w=a->workbench;if(index>=u->count)return 0;
 if(w->draft_dirty){u->pending_open=(int)index;u->pending_result=result;strcpy(w->notice,"Unapplied parameters: choose Apply & open, Discard & open, or Cancel switch.");return 0;}
 const PsLibraryItem *p=&u->items[index];if(result&&!p->result){strcpy(w->notice,"This entry has no reference result. Open its initial state to test it.");return 0;}
 if(p->bank==5){char path[PS_PATH_BYTES];if(!p->root[0]){strcpy(w->notice,"Bundled recording bank unavailable in this launch.");return 0;}int n=snprintf(path,sizeof(path),"%s/%s.psr",p->root,p->entry->name);if(n<0||n>=(int)sizeof(path)||ps_workspace_open_recording(a,path))return 0;u->selected=u->loaded_index=index;return 1;}
 if(p->bank<3&&!p->root[0]){strcpy(w->notice,"This experiment bank is unavailable. Use the released desktop app.");return 0;}
 if(!ps_workspace_pause(a))return 0;
 int ok;
 if(p->bank==4){ok=ps_workbench_three(w);}
 else if(p->bank==3){ok=ps_workbench_preset(w,p->index)&&ps_workbench_apply(w,0);}
 else {char path[PS_PATH_BYTES];int n=snprintf(path,sizeof(path),"%s/%s-%s.psa",p->root,p->entry->name,result?"result":"scenario");ok=n>0&&n<(int)sizeof(path)&&ps_workbench_open(w,path);}
 if(!ok)return 0;
 ps_recording_stop(u->recording);u->record_view=0;
 u->selected=u->loaded_index=index;u->pending_open=-1;u->record_current=0;u->follow=0;u->failed=0;u->elapsed=0;u->tab=0;a->scroll=0;
 snprintf(u->loaded,sizeof(u->loaded),"%s",p->entry->title);a->viewer.selected=w->session->clock.particles.count?w->session->clock.particles.live[0].id:w->session->clock.particles.track_count?w->session->clock.particles.tracks[0].id:0;
 ps_workspace_story(a);ps_workspace_fit(a);
 if(result){uint64_t first,last;ps_workspace_history(a,&first,&last);(void)ps_viewer_sample(&a->viewer,first);snprintf(w->notice,sizeof(w->notice),"%s reference: %.6g to %.6g s available%s",first?"Partial":"Complete",(double)first*w->session->clock.step.ticks/w->session->clock.now.timebase.ticks_per_second,(double)last*w->session->clock.step.ticks/w->session->clock.now.timebase.ticks_per_second,first?"; beginning is not stored":"");}
 return 1;
}

const char *ps_library_description(const PsLibraryItem *p){
 if(p->bank==5)return "Complete recorded run.\n"
 "Click to open; Play reads saved poses.";
 if(p->bank==3){const char *desc[]={"Exact physical time, without particles.\nWatch elapsed ticks and progress.","Uniform gravity; no collision floor.\nWatch the path, height and escape.","Fall to a collecting floor.\nWatch height and deposited status.","Prescribed flow with weak drag.\nCompare flow and particle velocity.","Short slide-to-roll transition.\nInspect displacement, spin and slip."};return desc[p->index];}
 if(p->bank==4)return "Three free spheres arrive at 0.5005 s.\nPlastic group: 1 J loss; no floor.";
 if(p->bank<3&&!p->result)return "Expected refusal. Accepted state is\nretained when the limit is reached.";
 if(strstr(p->entry->name,"bounce"))return "Small rebounds lose energy, followed\nby a supported resting state.";
 if(strstr(p->entry->name,"rolling")||strstr(p->entry->name,"kick"))return "Inspect translation and spin. Rolling\ncan persist without resistance.";
 if(strstr(p->entry->name,"arrival_on_supported"))return "An incoming sphere meets a supported\nsphere. Inspect the contact response.";
 if(p->bank==3)return "Editable starting configuration.\nOpen, change parameters, then Apply.";
 if(p->bank==0)return "Inspect friction, spin and contact.\nScope and duration are shown below.";
 if(p->bank==1)return "Inspect arrivals and supported motion.\nOpen initial state or stored result.";
 return "Inspect a supported sphere system.\nOpen initial state or stored result.";
}
