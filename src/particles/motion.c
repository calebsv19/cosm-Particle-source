#include "particles.h"
#include "../contact/profile.h"
#include "../field/field.h"
#include <math.h>
/* Mutates only caller-owned candidate storage. Never called by frozen reader. */
const char *ps_particles_step(PsParticles *s,const PsWorld *w,double dt,uint64_t sample) {
    for(unsigned t=0;t<s->track_count;t++)if(s->tracks[t].total==UINT64_MAX)return "trajectory_exhausted";
    if(w->contact.enabled){if(dt!=.001)return "contact_fixed_step";return ps_contact_runtime_step(s,w,sample);}
    if(w->field.enabled){if(sample*w->field.step>w->field.until)return "field_time_gap";if(w->field.policy==1)return "field_exact_interval_unsupported";}
    unsigned used=0;
    for(unsigned i=0;i<s->count;i++) {
        PsParticle p=s->live[i];
        int was_deposited=p.deposited;
        if(w->contact.enabled){if(dt!=.001)return "contact_fixed_step";return ps_contact_runtime_step(s,w,sample);}
    if(w->field.enabled){const char *error=ps_field_advance(&p,w,sample,s);if(error)return error;}
        else if(w->plane_count){const char *error=ps_boundary_advance(&p,w,dt,s);if(error)return error;}
        else for(unsigned k=0;k<3;k++) {
            p.x[k]+=(p.v[k]+0.5*w->gravity[k]*dt)*dt;p.v[k]+=w->gravity[k]*dt;
            if(!isfinite(p.x[k])||!isfinite(p.v[k])||fabs(p.x[k])>1e12||fabs(p.v[k])>1e12)return "particle_state_range";
        }
        int escaped=!p.deposited&&!ps_particle_inside(w,&p);
        for(unsigned t=0;t<s->track_count;t++)if(s->tracks[t].id==p.id)ps_track_append(&s->tracks[t],&p,sample,escaped?4:(!was_deposited&&p.deposited)?5:1);
        if(escaped) {
            if(s->escaped_count==UINT64_MAX)return "ledger_overflow";
            s->escaped_count++;s->escaped_mass+=p.mass;
        } else s->live[used++]=p;
    }
    s->count=used;return ps_ledger_valid(s)?NULL:"ledger_range";
}
