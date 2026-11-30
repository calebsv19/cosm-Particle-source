#include "model.h"
#include "../contact/profile.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define U(v) ((unsigned long long)(v))
const char *ps_viewer_open(PsViewer *v,const char *path) {
    PsSnapshot *s=calloc(1,sizeof(*s));if(!s)return "viewer_allocation";
    const char *error=ps_artifact_read(path,NULL,s);
    if(!error&&s->provenance.kind==PS_SCENARIO_FILE)error="viewer_requires_result_or_checkpoint";
    if(error){free(s);return error;}
    free(v->snapshot);v->snapshot=s;v->live=0;v->sample=s->clock.completed_steps;v->selected=0;
    ps_viewer_fit(v,800,600);return NULL;
}
void ps_viewer_close(PsViewer *v){free(v->snapshot);memset(v,0,sizeof(*v));}
int ps_viewer_sample(PsViewer *v,uint64_t sample) {
    PsObservation o;if(!v->snapshot||!ps_clock_observe(&v->snapshot->clock,v->snapshot->clock.generation,sample,&o))return 0;
    v->sample=sample;return 1;
}
const PsTrajectoryEntry *ps_viewer_entry(const PsTrajectory *t,uint64_t sample) {
    /* No fabricated interpolation or held airborne positions across missing samples. */
    const PsTrajectoryEntry *last=NULL;
    for(unsigned i=0;i<t->count;i++){
        const PsTrajectoryEntry *e=&t->entries[(t->first+i)%PS_TRACK_SAMPLES];
        if(e->sample==sample)last=e;
    }
    return last;
}
void ps_viewer_fit(PsViewer *v,double width,double height) {
    double lo[3]={-1,-1,-1},hi[3]={1,1,1};
    if(v->snapshot&&v->snapshot->clock.world.enabled){
        memcpy(lo,v->snapshot->clock.world.min,sizeof(lo));memcpy(hi,v->snapshot->clock.world.max,sizeof(hi));
    }
    CoreViewport3DVec3d center={(lo[0]+hi[0])/2,(lo[1]+hi[1])/2,(lo[2]+hi[2])/2};
    double span=hypot(hypot(hi[0]-lo[0],hi[1]-lo[1]),hi[2]-lo[2]);
    double scale=fmin(width,height)*.78/fmax(span,1e-9);
    (void)core_viewport3d_state_init(&v->camera,center,(CoreViewport3DOrientation){1.5707963267948966,-.24},fmin(1e12,fmax(1e-12,scale)),1e-12,1e12);
}
void ps_viewer_project(const PsViewer *v,const double x[3],double width,double height,double out[2]) {
    CoreViewport3DBasis b;(void)core_viewport3d_build_basis(&v->camera.orientation,&b);
    double a=x[0]-v->camera.target.x,c=x[1]-v->camera.target.y,d=x[2]-v->camera.target.z;
    out[0]=width/2+v->camera.scale_px_per_world_unit*(a*b.right.x+c*b.right.y+d*b.right.z);
    out[1]=height/2-v->camera.scale_px_per_world_unit*(a*b.screen_down.x+c*b.screen_down.y+d*b.screen_down.z);
}
int ps_viewer_summary(const PsViewer *v,char *out,size_t size) {
    if(!v->snapshot){return snprintf(out,size,"Open a Particle Sim result or checkpoint.\nRead-only viewer; no simulation session.")<(int)size;}
    const PsSnapshot *s=v->snapshot;const PsClock *c=&s->clock;
    PsObservation o;if(!ps_clock_observe(c,c->generation,v->sample,&o))return 0;
    CoreSimTimeRatio seconds;if(core_sim_time_point_to_seconds(o.time,&seconds)!=CORE_SIM_TIME_OK)return 0;
    const PsParticles *p=&c->particles;char selected[1100]="No particle selected";
    const PsParticle *found=NULL;const char *status="";
    if(v->selected&&v->sample==c->completed_steps){found=ps_particle_find(p,v->selected);status=found?(found->deposited?"deposited":c->world.contact.enabled?"contact-capable (see final ledger)":"airborne"):"";}
    if(!found)for(unsigned i=0;i<p->track_count;i++)if(p->tracks[i].id==v->selected){
        const PsTrajectoryEntry *e=ps_viewer_entry(&p->tracks[i],v->sample);
        if(e){found=&e->particle;status=e->event==3?"removed":e->event==4?"escaped":found->deposited?"deposited":c->world.contact.enabled?"contact-capable (see final ledger)":"airborne";}
    }
    if(found)(void)snprintf(selected,sizeof(selected),"Particle %llu · %s\nposition m: %.8g, %.8g, %.8g\nvelocity m/s: %.8g, %.8g, %.8g\nmass %.8g kg · radius %.8g m\ncollector ID %u",U(found->id),status,found->x[0],found->x[1],found->x[2],found->v[0],found->v[1],found->v[2],found->mass,found->radius,found->collector_id);
    else if(v->selected)(void)snprintf(selected,sizeof(selected),"Particle %llu: position unavailable at this sample",U(v->selected));
    int n=snprintf(out,size,
        "%s\n%s · %s %s\n\nExact sample %llu / %llu\nTicks %llu · rate %llu ticks/s\nSeconds %llu / %llu · domain %llu\nRetained observations %llu…%llu\nSample count %u · non-deposited %.9g kg\n\nStored final-state accounting (sample %llu)\nNon-deposited %u · deposited %u\nEscaped %llu · removed %llu\nMass kg: non-deposited %.9g · deposit %.9g\nescape %.9g · removed %.9g\n\n%s\n\nTrajectories: retained samples only.\nNo interpolation; gaps are not joined.\nEarlier untracked positions unavailable.\nDisplay: physical sphere radii.\nScale %.6g points/m · SI / Z-up\n\nArtifact %s\nEngine %s\nScenario %s\nSource instance %s\nCopied field %s",
        s->experiment.name,c->world.contact.enabled?"sphere contact/friction":c->world.field.enabled?(c->world.field.grid.enabled?"copied PhysicsSim airflow":"analytical airflow"):(c->world.enabled?"independent particles":"clock-only"),v->live?"live copied observation":"frozen",v->live?(c->running?"running":"paused"):ps_kind_name(s->provenance.kind),U(v->sample),U(c->completed_steps),U(o.time.ticks),U(o.time.timebase.ticks_per_second),U(seconds.numerator),U(seconds.denominator),U(o.time.timebase.domain),U(c->completed_steps+1-c->count),U(c->completed_steps),o.particle_count,o.airborne_mass,U(c->completed_steps),p->count-ps_deposited_count(p),ps_deposited_count(p),U(p->escaped_count),U(p->removed_count),ps_airborne_mass(p),ps_deposited_mass(p),p->escaped_mass,p->removed_mass,selected,v->camera.scale_px_per_world_unit,s->provenance.artifact_id,s->provenance.engine,s->provenance.scenario_id,s->provenance.source_instance,c->world.field.enabled?c->world.field.identity:"none");
    if(n<0||(size_t)n>=size)return 0;
    PsWriter writer={out,size,(size_t)n,1};
    if(found&&found->rotational)ps_write(&writer,"\n\nSelected spin rad/s: %.8g, %.8g, %.8g\nOrientation wxyz: %.8g, %.8g, %.8g, %.8g",found->omega[0],found->omega[1],found->omega[2],found->orientation[0],found->orientation[1],found->orientation[2],found->orientation[3]);
    if(c->world.contact.enabled){const PsContactLedger *l=&p->contact;
        ps_write(&writer,"\n\nContact law: %s%s\nFixed 1 ms | %s\nStored final diagnostics @%llu\nConstraints %u (includes gaps), active %u\nSweeps %u | residual n/t %.5g / %.5g m/s\nPenetration %.5g m\nCumulative loss %.8g J\nGravity work fields %.8g / %.8g J\nIntegration defect %.8g J\nNo persistent contact cache",ps_contact_law_name(&c->world.contact),c->world.contact.enabled==PS_CONTACT_THREE_LAW?", plastic at every speed":", plastic <=0.1 m/s",c->world.contact.enabled==PS_CONTACT_THREE_LAW?"exactly 3 axial spheres / 2 contact rows":c->world.contact.enabled==PS_CONTACT_TRANSITION_LAW?"max 2 bodies / 2 contacts":"max 8 spheres, 76 slots",U(c->completed_steps),l->constraints,l->active,l->sweeps,l->normal_residual,l->tangent_residual,l->penetration,l->dissipation,l->kick_work,l->position_work,l->integration_defect);
    }
    if(c->world.contact.enabled)ps_write(&writer,"\nLaw accounting: %s\nSampled pose/spin above; contact ledger is stored final-state data.",c->world.contact.enabled==PS_CONTACT_TRANSITION_LAW?"continuous gravity work; impact + friction loss":c->world.contact.enabled>=2?"continuous gravity work; impact loss":"discrete kick/support loss; integration defect explicit");
    if(c->world.contact.enabled==5)ps_write(&writer,"\nAxial three-sphere plastic law: restitution/friction=0 at every speed.\nNo forcing, plane, spin or warm history; <=2 groups / 64 total sweeps per tick.\nCertified simultaneous roots are grouped; touching neighbors join the coupled solve.\nOther profiles retain their 0.1 m/s restitution cutoff.\nNo general dense-contact or granular-pile claim.");
    if(c->world.contact.enabled==3)ps_write(&writer,"\nIsolated arrivals only; sustained support refuses. Isotropic Coulomb friction couples linear velocity and spin.");
    if(c->world.contact.enabled==4)ps_write(&writer,"\nSupport/flight envelope: max 2 bodies / 2 contacts; 64 total sweeps including trials.\nContinuous gravity work; impact + friction loss. Endpoint kinematic retraction is not physical loss.\nCurved-support new plane arrivals and general simultaneous groups refuse.\nSingle isotropic friction coefficient; no rolling resistance. Moving examples are not settled.\nSelected sample does not reconstruct contact status or a historical contact ledger.");
    return writer.ok;
}
