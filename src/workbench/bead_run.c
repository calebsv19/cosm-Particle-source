/* App scheduling only: all accepted physics remains in the dispatcher. */
#include "bead_run.h"
#include <stdio.h>
#include <string.h>
static const char experiment[] =
"{\"experiment\":{\"schema\":\"particle_sim_experiment_v1\",\"profile\":\"sphere_contact_friction_v1\",\"name\":\""
"Arrival on supported\",\"coordinate_system\":\"right_handed_z_up_meters\",\"timebase\":{\"domain\":\"1\",\"ticks"
"_per_second\":\"1000\"},\"step_ticks\":\"1\",\"total_steps\":\"2000\",\"gravity\":[\"0\",\"0\",\"-9.81\"],\"escape_box\":"
"{\"min\":[\"-10\",\"-10\",\"-10\"],\"max\":[\"10\",\"10\",\"10\"]},\"tracked_ids\":[\"1\",\"2\"],\"particles\":[{\"id\":\"1\",\"m"
"aterial\":\"1\",\"mass\":\"1\",\"radius\":\"0.125\",\"position\":[\"0\",\"0\",\"0.125\"],\"velocity\":[\"0\",\"0\",\"0\"]},{\"id"
"\":\"2\",\"material\":\"1\",\"mass\":\"1\",\"radius\":\"0.125\",\"position\":[\"0\",\"0\",\"0.5\"],\"velocity\":[\"0\",\"0\",\"-0."
"2\"]}],\"planes\":[{\"id\":\"1\",\"normal\":[\"0\",\"0\",\"1\"],\"offset\":\"0\",\"restitution\":\"0\",\"collector\":\"\",\"capt"
"ure_speed\":\"0\"}],\"contact\":{\"law\":\"event_coulomb_support_plastic_0p1_v1\",\"restitution\":\"0\",\"friction"
"\":\"0.5\",\"sweeps\":\"64\",\"constraint_capacity\":\"76\",\"angular\":[{\"id\":\"1\",\"omega\":[\"0\",\"0\",\"0\"],\"orienta"
"tion\":[\"1\",\"0\",\"0\",\"0\"]},{\"id\":\"2\",\"omega\":[\"0\",\"0\",\"0\"],\"orientation\":[\"1\",\"0\",\"0\",\"0\"]}]}}}";
static const char bounce[] =
"{\"experiment\":{\"schema\":\"particle_sim_experiment_v1\",\"profile\":\"sphere_contact_friction_v1\",\"name\":\""
"Bounce settle\",\"coordinate_system\":\"right_handed_z_up_meters\",\"timebase\":{\"domain\":\"1\",\"ticks_per_se"
"cond\":\"1000\"},\"step_ticks\":\"1\",\"total_steps\":\"2000\",\"gravity\":[\"0\",\"0\",\"-9.81\"],\"escape_box\":{\"min\":"
"[\"-10\",\"-10\",\"-10\"],\"max\":[\"10\",\"10\",\"10\"]},\"tracked_ids\":[\"1\"],\"particles\":[{\"id\":\"1\",\"material\":\"1"
"\",\"mass\":\"1\",\"radius\":\"0.125\",\"position\":[\"0\",\"0\",\"0.14\"],\"velocity\":[\"0\",\"0\",\"-0.3\"]}],\"planes\":[{\""
"id\":\"1\",\"normal\":[\"0\",\"0\",\"1\"],\"offset\":\"0\",\"restitution\":\"0.5\",\"collector\":\"\",\"capture_speed\":\"0\"}]"
",\"contact\":{\"law\":\"event_coulomb_support_plastic_0p1_v1\",\"restitution\":\"0.5\",\"friction\":\"0.5\",\"sweep"
"s\":\"64\",\"constraint_capacity\":\"76\",\"angular\":[{\"id\":\"1\",\"omega\":[\"0\",\"0\",\"0\"],\"orientation\":[\"1\",\"0\""
",\"0\",\"0\"]}]}}}";
static const char rolling[] = "{\"experiment\":{\"schema\":\"particle_sim_experiment_v1\",\"profile\":\"sphere_contact_friction_v1\",\"name\":\"Supported rolling\",\"coordinate_system\":\"right_handed_z_up_meters\",\"timebase\":{\"domain\":\"1\",\"ticks_per_second\":\"1000\"},\"step_ticks\":\"1\",\"total_steps\":\"2000\",\"gravity\":[\"0\",\"0\",\"-9.81\"],\"escape_box\":{\"min\":[\"-10\",\"-10\",\"-10\"],\"max\":[\"10\",\"10\",\"10\"]},\"tracked_ids\":[\"1\"],\"particles\":[{\"id\":\"1\",\"material\":\"1\",\"mass\":\"1\",\"radius\":\"0.125\",\"position\":[\"0\",\"0\",\"0.125\"],\"velocity\":[\"0.001\",\"0\",\"0\"]}],\"planes\":[{\"id\":\"1\",\"normal\":[\"0\",\"0\",\"1\"],\"offset\":\"0\",\"restitution\":\"0\",\"collector\":\"\",\"capture_speed\":\"0\"}],\"contact\":{\"law\":\"event_coulomb_support_plastic_0p1_v1\",\"restitution\":\"0\",\"friction\":\"0.5\",\"sweeps\":\"64\",\"constraint_capacity\":\"76\",\"angular\":[{\"id\":\"1\",\"omega\":[\"0\",\"0\",\"0\"],\"orientation\":[\"1\",\"0\",\"0\",\"0\"]}]}}}";
int ps_bead_load_case(PsWorkbench *w,PsBeadRun *r,unsigned scenario){
 if(scenario>2)return 0;
 if(w->session->has_experiment&&w->session->clock.running&&!ps_bead_pause(w,r))return 0;
 if(!ps_workbench_call(w,"replace",scenario==2?rolling:scenario==1?bounce:experiment,1))return 0;
 *r=(PsBeadRun){.scenario=scenario,.slow=scenario==1};
 *w->draft=w->session->experiment;ps_workbench_fields(w);w->draft_dirty=0;w->viewer->selected=scenario?1:2;return 1;
}
int ps_bead_load(PsWorkbench *w,PsBeadRun *r){return ps_bead_load_case(w,r,0);}
void ps_bead_speed(PsBeadRun *r){r->slow=!r->slow;r->pacing_remainder=0;r->remainder_us=0;r->lagging=0;}
int ps_bead_start(PsWorkbench *w,PsBeadRun *r){
 if(!w->session->has_experiment||w->session->replay||r->failed||w->session->clock.completed_steps>=w->session->clock.total_steps)return 0;
 r->active=1;r->remainder_us=0;r->pacing_remainder=0;r->lagging=0;return 1;
}
int ps_bead_pause(PsWorkbench *w,PsBeadRun *r){
 r->active=0;r->remainder_us=0;r->pacing_remainder=0;
 return !w->session->clock.running||ps_workbench_call(w,"pause","{}",1);
}
int ps_bead_reset(PsWorkbench *w,PsBeadRun *r){
 if(!ps_bead_pause(w,r))return 0;
 if(!ps_workbench_call(w,"reset","{}",1))return 0;
 *r=(PsBeadRun){.scenario=r->scenario,.slow=r->slow};return 1;
}
int ps_bead_step(PsWorkbench *w,PsBeadRun *r){
 if(!ps_bead_pause(w,r))return 0;
 int ok=ps_workbench_call(w,"step","{\"steps\":\"1\"}",1);r->failed=!ok;return ok;
}
int ps_bead_pump(PsWorkbench *w,PsBeadRun *r,uint64_t elapsed_us){
 if(!r->active)return 0;
 /* At most 16 integer ticks per host turn. Discard excess wall time, never
    model ticks. A slow machine takes longer; it cannot change dt or skip state. */
 if(elapsed_us>16000){elapsed_us=16000;r->lagging=1;}
 if(r->slow){uint64_t paced=elapsed_us+r->pacing_remainder;r->pacing_remainder=paced%8;elapsed_us=paced/8;}
 uint64_t due=elapsed_us+r->remainder_us,steps=due/1000;r->remainder_us=due%1000;
 if(!steps)return 0;
 uint64_t left=w->session->clock.total_steps-w->session->clock.completed_steps;
 if(steps>left)steps=left;
 if(!steps){r->active=0;return 0;}
 char args[64];snprintf(args,sizeof(args),"{\"steps\":\"%llu\"}",(unsigned long long)steps);
 if(!ps_workbench_call(w,"run",args,1)){r->active=0;r->failed=1;return -1;}
 if(w->session->clock.completed_steps==w->session->clock.total_steps)r->active=0;
 return 1;
}
