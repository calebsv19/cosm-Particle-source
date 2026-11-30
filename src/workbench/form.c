#include "workbench.h"
#include "../field/field.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
const char *const ps_form_labels[PS_FORM_FIELDS]={
    "Name","Time domain","Ticks / second","Ticks / model step","Total model steps","Steps per command (1..1024)",
    "Gravity X (m/s²)","Gravity Y (m/s²)","Gravity Z (m/s²)","Selected sphere mass (kg)","Selected sphere radius (m)",
    "Initial X (m)","Initial Y (m)","Initial Z (m)","Initial VX (m/s)","Initial VY (m/s)","Initial VZ (m/s)",
    "Steady flow X (m/s)","Steady flow Y (m/s)","Steady flow Z (m/s)","Viscosity (Pa s)","Fluid density (kg/m³)",
    "First plane offset (m)","Restitution (0..1)","Capture speed (m/s)","Contact friction (0..1)","Pair restitution (0..1)","Solver sweeps (1..64)",
    "Spin X (rad/s)","Spin Y (rad/s)","Spin Z (rad/s)","Orientation W","Orientation X","Orientation Y","Orientation Z"};
int ps_workbench_field_enabled(const PsWorkbench *w,unsigned i){
    if(i<6)return 1;
    const PsParticleSpec *s=&w->draft->physical;
    if(i<9)return s->world.enabled;
    if(i<17)return s->count!=0;
    if(i<20)return s->world.field.enabled&&!s->world.field.grid.enabled&&s->world.field.count==1;
    if(i<22)return s->world.field.enabled&&!s->world.field.grid.enabled;
    if(i>=25)return s->world.contact.enabled&&(i<28||s->count);
    if(i==24&&s->world.contact.enabled)return 0;
    return s->world.plane_count!=0;
}
void ps_workbench_fields(PsWorkbench *w){
    if(w->body>=w->draft->physical.count)w->body=0;
    PsExperiment *e=w->draft;PsParticleSpec *s=&e->physical;PsParticle *p=&s->initial[w->body<s->count?w->body:0];PsField *f=&s->world.field;PsPlane *b=&s->world.planes[0];
    (void)snprintf(w->fields[0],PS_FORM_BYTES,"%s",e->name);
    unsigned long long values[4]={e->domain,e->ticks_per_second,e->step_ticks,e->total_steps};
    for(unsigned i=0;i<4;i++)(void)snprintf(w->fields[i+1],PS_FORM_BYTES,"%llu",values[i]);
    for(unsigned i=6;i<PS_FORM_FIELDS;i++){
        double v=i<9?s->world.gravity[i-6]:i==9?p->mass:i==10?p->radius:i<14?p->x[i-11]:i<17?p->v[i-14]:i<20?f->knots[0].velocity[i-17]:i==20?f->viscosity:i==21?f->density:i==22?b->offset:i==23?b->restitution:i==24?b->capture_speed:i==25?s->world.contact.friction:i==26?s->world.contact.restitution:i==27?s->world.contact.sweeps:i<31?p->omega[i-28]:p->orientation[i-31];
        (void)snprintf(w->fields[i],PS_FORM_BYTES,"%.17g",v);
        if(!ps_workbench_field_enabled(w,i))strcpy(w->fields[i],"(not applicable)");
    }
}
int ps_workbench_preset(PsWorkbench *w,unsigned preset){
    if(preset>4)return 0;
    PsExperiment *e=w->draft;memset(e,0,sizeof(*e));w->preset=preset;w->body=0;
    const char *names[]={"Exact clock","Gravity spheres","Floor collector","Analytical airflow collector","Contact: rolling spheres"};strcpy(e->name,names[preset]);
    e->domain=1;e->ticks_per_second=100;e->step_ticks=1;e->total_steps=500;
    if(preset){PsParticleSpec *s=&e->physical;s->world.enabled=1;s->world.gravity[2]=-9.81;
        for(unsigned i=0;i<3;i++){s->world.min[i]=-10;s->world.max[i]=10;}
        s->count=1;s->tracked_count=1;s->tracked[0]=1;
        s->initial[0]=(PsParticle){.id=1,.material=1,.mass=.25,.radius=.01,.x={0,0,4},.v={1,0,0}};
        if(preset>=2){s->world.plane_count=1;s->world.planes[0]=(PsPlane){.id=1,.normal={0,0,1},.restitution=.5,.capture_speed=10};strcpy(s->world.planes[0].collector,"floor");}
        if(preset==3){PsField *f=&s->world.field;f->enabled=1;f->viscosity=.001;f->density=.000001;f->count=1;f->policy=2;f->until=500;
            for(unsigned i=0;i<3;i++){f->rotation[i][i]=1;f->support.min[i]=-100;f->support.max[i]=100;}
            f->knots[0].velocity[0]=.5;
        }
    }
    if(preset==4){PsParticleSpec *s=&e->physical;e->ticks_per_second=1000;e->step_ticks=1;e->total_steps=200;
        s->world.contact=(PsRestProfilePolicy){1,64,76,0,.5};s->world.planes[0].collector[0]=0;s->world.planes[0].capture_speed=0;s->world.planes[0].restitution=0;
        s->count=2;s->tracked_count=2;s->tracked[1]=2;
        s->initial[0]=(PsParticle){.id=1,.material=1,.mass=1,.radius=.125,.x={-.5,0,.125},.v={.05,0,0},.rotational=1,.orientation={1,0,0,0}};
        s->initial[1]=s->initial[0];s->initial[1].id=2;s->initial[1].x[0]=.5;s->initial[1].v[0]=0;
        for(unsigned k=0;k<3;k++){s->world.min[k]=-2;s->world.max[k]=2;}
    }
    ps_workbench_fields(w);w->draft_dirty=1;
    (void)snprintf(w->notice,sizeof(w->notice),"Draft: %s | Validate, then Apply while paused",names[preset]);return 1;
}
int ps_workbench_apply(PsWorkbench *w,int validate_only){
    PsExperiment *candidate=malloc(sizeof(*candidate));char *descriptor=malloc(PS_DESCRIPTOR_BYTES),*args=malloc(PS_DESCRIPTOR_BYTES+32);int ok=0;
    if(!candidate||!descriptor||!args)goto done;
    *candidate=*w->draft;
    strcpy(candidate->name,w->fields[0]);
    unsigned long long *times[4]={&candidate->domain,&candidate->ticks_per_second,&candidate->step_ticks,&candidate->total_steps};
    for(unsigned i=1;i<5;i++){cJSON *value=cJSON_CreateString(w->fields[i]);int valid=value&&ps_json_u64(value,times[i-1]);cJSON_Delete(value);
        if(!valid){(void)snprintf(w->notice,sizeof(w->notice),"Refused draft: %s requires a canonical integer",ps_form_labels[i]);goto done;}}
    for(unsigned i=6;i<PS_FORM_FIELDS;i++)if(ps_workbench_field_enabled(w,i)){
        double v;cJSON *value=cJSON_CreateString(w->fields[i]);int valid=value&&ps_scalar(value,&v,1e12);cJSON_Delete(value);
        if(!valid){(void)snprintf(w->notice,sizeof(w->notice),"Refused draft: %s requires a finite scalar",ps_form_labels[i]);goto done;}
        PsParticleSpec *s=&candidate->physical;PsParticle *p=&s->initial[w->body<s->count?w->body:0];PsField *f=&s->world.field;PsPlane *b=&s->world.planes[0];
        if(i<9)s->world.gravity[i-6]=v;else if(i==9)p->mass=v;else if(i==10)p->radius=v;
        else if(i<14)p->x[i-11]=v;else if(i<17)p->v[i-14]=v;else if(i<20)f->knots[0].velocity[i-17]=v;
        else if(i==20)f->viscosity=v;else if(i==21)f->density=v;else if(i==22)b->offset=v;else if(i==23)b->restitution=v;else if(i==24)b->capture_speed=v;else if(i==25)s->world.contact.friction=v;else if(i==26)s->world.contact.restitution=v;
        else if(i==27){if(v<1||v>64||(unsigned)v!=v){strcpy(w->notice,"Refused: sweeps requires integer 1..64");goto done;}s->world.contact.sweeps=(unsigned)v;}
        else if(i<31)p->omega[i-28]=v;else p->orientation[i-31]=v;
    }
    if(!ps_experiment_json(candidate,descriptor,PS_DESCRIPTOR_BYTES)){strcpy(w->notice,"Refused: descriptor_limit");goto done;}
    (void)snprintf(args,PS_DESCRIPTOR_BYTES+32,"{\"experiment\":%s}",descriptor);
    if(!ps_workbench_call(w,validate_only?"validate":"replace",args,!validate_only))goto done;
    /* The dispatcher readmits every field. Stage the accepted native descriptor only after commit. */
    if(!validate_only){*w->draft=w->session->experiment;ps_workbench_fields(w);w->draft_dirty=0;w->viewer->selected=0;ps_viewer_fit(w->viewer,800,600);}
    else strcpy(w->notice,"Draft valid (descriptor only). Apply commits and resets model time.");
    ok=1;
done:free(candidate);free(descriptor);free(args);return ok;
}
