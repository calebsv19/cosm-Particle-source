#include "particles.h"
#include "../field/field.h"
#include <string.h>
void ps_track_append(PsTrajectory *t,const PsParticle *p,uint64_t sample,unsigned event) {
    unsigned slot=(t->first+t->count)%PS_TRACK_SAMPLES;
    if(t->count==PS_TRACK_SAMPLES)t->first=(t->first+1)%PS_TRACK_SAMPLES;else t->count++;
    t->entries[slot]=(PsTrajectoryEntry){sample,event,*p};t->total++;
}
static void record(PsParticles *s,const PsParticle *p,uint64_t sample,unsigned event) {
    for(unsigned i=0;i<s->track_count;i++)if(s->tracks[i].id==p->id)ps_track_append(&s->tracks[i],p,sample,event);
}
void ps_particles_seed(const PsParticleSpec *spec,PsParticles *s) {
    memset(s,0,sizeof(*s));s->bounded=!!spec->world.plane_count;s->count=spec->count;s->initial_count=spec->count;
    memcpy(s->live,spec->initial,spec->count*sizeof(PsParticle));
    if(s->count)s->highest_id=s->live[s->count-1].id;
    s->initial_mass=ps_airborne_mass(s);s->track_count=spec->tracked_count;
    for(unsigned i=0;i<s->track_count;i++) {
        PsTrajectory *t=&s->tracks[i];t->id=spec->tracked[i];
        ps_track_append(t,ps_particle_find(s,t->id),0,0);
    }
}
const char *ps_particles_create(PsParticles *s,const PsWorld *w,PsParticle p,int track,uint64_t sample) {
    const char *field_error=ps_field_particle(&w->field,&p,sample*w->field.step);if(field_error)return field_error;
    if(s->count==PS_PARTICLE_CAP)return "particle_capacity";
    if(s->highest_id==UINT64_MAX)return "particle_id_exhausted";
    if(s->created_count==UINT64_MAX)return "ledger_overflow";
    if(track&&s->track_count==PS_TRACK_CAP)return "track_capacity";
    if(!ps_particle_inside(w,&p))return "particle_outside";
    const char *boundary=ps_boundary_particle(w,&p,1);if(boundary)return boundary;
    p.id=++s->highest_id;s->live[s->count++]=p;s->created_count++;s->created_mass+=p.mass;
    if(track){PsTrajectory *t=&s->tracks[s->track_count++];memset(t,0,sizeof(*t));t->id=p.id;ps_track_append(t,&p,sample,2);}
    return ps_ledger_valid(s)?NULL:"ledger_range";
}
const char *ps_particles_remove(PsParticles *s,uint64_t id,uint64_t sample) {
    unsigned slot=0;for(;slot<s->count&&s->live[slot].id!=id;slot++);
    if(slot==s->count)return "particle_unavailable";
    if(s->removed_count==UINT64_MAX)return "ledger_overflow";
    for(unsigned i=0;i<s->track_count;i++)if(s->tracks[i].id==id&&s->tracks[i].total==UINT64_MAX)return "trajectory_exhausted";
    s->removed_count++;s->removed_mass+=s->live[slot].mass;record(s,&s->live[slot],sample,3);
    memmove(s->live+slot,s->live+slot+1,(s->count-slot-1)*sizeof(PsParticle));s->count--;
    return ps_ledger_valid(s)?NULL:"ledger_range";
}
