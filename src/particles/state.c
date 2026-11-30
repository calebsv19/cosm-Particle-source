#include "particles.h"
#include "../contact/profile.h"
#include <float.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
const PsParticle *ps_particle_find(const PsParticles *s,uint64_t id) {
    for(unsigned i=0;i<s->count;i++)if(s->live[i].id==id)return &s->live[i];
    return NULL;
}
double ps_airborne_mass(const PsParticles *s){double m=0;for(unsigned i=0;i<s->count;i++)if(!s->live[i].deposited)m+=s->live[i].mass;return m;}
unsigned ps_deposited_count(const PsParticles *s){unsigned n=0;for(unsigned i=0;i<s->count;i++)n+=!!s->live[i].deposited;return n;}
double ps_deposited_mass(const PsParticles *s){double m=0;for(unsigned i=0;i<s->count;i++)if(s->live[i].deposited)m+=s->live[i].mass;return m;}
int ps_ledger_valid(const PsParticles *s) {
    if(s->initial_count>UINT64_MAX-s->created_count||s->escaped_count>UINT64_MAX-s->removed_count||
       s->escaped_count+s->removed_count>UINT64_MAX-s->count)return 0;
    if(s->initial_count+s->created_count!=s->count+s->escaped_count+s->removed_count)return 0;
    if(!isfinite(s->impact_loss)||s->impact_loss<0||s->impact_loss>1e24||!isfinite(s->deposition_loss)||s->deposition_loss<0||s->deposition_loss>1e24)return 0;
    if(!s->bounded&&(s->impacts||s->impact_loss||s->deposition_loss||ps_deposited_count(s)))return 0;
    const double v[]={s->initial_mass,s->created_mass,s->escaped_mass,s->removed_mass,ps_airborne_mass(s),ps_deposited_mass(s)};
    for(unsigned i=0;i<6;i++)if(!isfinite(v[i])||v[i]<0||v[i]>1e24)return 0;
    const uint64_t counts[]={s->initial_count,s->created_count,s->escaped_count,s->removed_count,s->count-ps_deposited_count(s),ps_deposited_count(s)};
    for(unsigned i=0;i<6;i++) {
        if(!counts[i]&&v[i]!=0)return 0;
        double tolerance=64*DBL_EPSILON*fmax(1,v[i]);
        if(v[i]+tolerance<(double)counts[i]*1e-12||v[i]-tolerance>(double)counts[i]*1e12)return 0;
    }
    double input=v[0]+v[1],output=v[2]+v[3]+v[4]+v[5];
    return isfinite(input)&&isfinite(output)&&input<=1e24&&output<=1e24&&fabs(input-output)<=64*DBL_EPSILON*fmax(1,fmax(input,output));
}
int ps_ledger_json(const PsParticles *s,char *out,size_t size) {
    PsWriter w={out,size,0,1};
    ps_write(&w,"{\"counts\":{\"initial\":\"%llu\",\"created\":\"%llu\",\"airborne\":\"%u\",\"deposited\":\"%u\",\"escaped\":\"%llu\",\"removed\":\"%llu\"},\"mass_kg\":{\"initial\":\"%.17g\",\"created\":\"%.17g\",\"airborne\":\"%.17g\",\"deposited\":\"%.17g\",\"escaped\":\"%.17g\",\"removed\":\"%.17g\"},\"highest_id\":\"%llu\",\"tracked_count\":%u}",(unsigned long long)s->initial_count,(unsigned long long)s->created_count,s->count-ps_deposited_count(s),ps_deposited_count(s),(unsigned long long)s->escaped_count,(unsigned long long)s->removed_count,s->initial_mass,s->created_mass,ps_airborne_mass(s),ps_deposited_mass(s),s->escaped_mass,s->removed_mass,(unsigned long long)s->highest_id,s->track_count);
    if(s->bounded&&w.ok){w.used--;ps_write(&w,",\"boundary\":{\"impacts\":\"%llu\",\"impact_loss_j\":\"%.17g\",\"deposition_loss_j\":\"%.17g\"}}",(unsigned long long)s->impacts,s->impact_loss,s->deposition_loss);}
    if(s->contact.enabled&&w.ok){w.used--;ps_write(&w,",\"contact\":");ps_contact_ledger_write(&s->contact,&w);ps_write(&w,"}");}
    return w.ok;
}
int ps_particle_json(const PsParticle *p,char *out,size_t size) {
    int n=snprintf(out,size,"{\"id\":\"%llu\",\"material\":\"%u\",\"mass\":\"%.17g\",\"radius\":\"%.17g\",\"position\":[\"%.17g\",\"%.17g\",\"%.17g\"],\"velocity\":[\"%.17g\",\"%.17g\",\"%.17g\"]}",(unsigned long long)p->id,p->material,p->mass,p->radius,p->x[0],p->x[1],p->x[2],p->v[0],p->v[1],p->v[2]);
    if(n<0||(size_t)n>=size)return 0;
    PsWriter w={out,size,(size_t)n-1,1};ps_write(&w,",\"status\":\"%s\",\"collector_id\":\"%u\"}",p->deposited?"deposited":"airborne",p->collector_id);
    if(p->rotational&&w.ok){w.used--;ps_write(&w,",\"omega\":[\"%.17g\",\"%.17g\",\"%.17g\"],\"orientation\":[\"%.17g\",\"%.17g\",\"%.17g\",\"%.17g\"]}",p->omega[0],p->omega[1],p->omega[2],p->orientation[0],p->orientation[1],p->orientation[2],p->orientation[3]);}
    return w.ok;
}
int ps_trajectory_json(const PsParticles *s,uint64_t id,uint64_t entry,int latest,char *out,size_t size) {
    const PsTrajectory *t=NULL;for(unsigned i=0;i<s->track_count;i++)if(s->tracks[i].id==id)t=&s->tracks[i];
    if(!t||!t->count)return 0;
    if(latest)entry=t->total-1;
    uint64_t first=t->total-t->count;if(entry<first||entry>=t->total)return 0;
    const PsTrajectoryEntry *e=&t->entries[(t->first+(unsigned)(entry-first))%PS_TRACK_SAMPLES];
    char particle[1024];if(!ps_particle_json(&e->particle,particle,sizeof(particle)))return 0;
    const char *events[]={"initial","step","created","removed","escaped","deposited"};
    int n=snprintf(out,size,"{\"entry\":\"%llu\",\"first_entry\":\"%llu\",\"total_entries\":\"%llu\",\"sample\":\"%llu\",\"event\":\"%s\",\"particle\":%s}",(unsigned long long)entry,(unsigned long long)first,(unsigned long long)t->total,(unsigned long long)e->sample,events[e->event],particle);
    return n>=0&&(size_t)n<size;
}
