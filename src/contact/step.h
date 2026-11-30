#ifndef PS_CONTACT_STEP_H
#define PS_CONTACT_STEP_H
#include "pairs.h"
#define PS_CONTACT_EVENT_CAP 256u
#define PS_CONTACT_ROOT_CAP 64u
#define PS_CONTACT_GAP_TOL 1e-9
#define PS_CONTACT_TIME_TOL 1e-12
#define PS_CONTACT_SPEED_TOL 1e-10
typedef struct { double lo,hi; int hit; } PsContactTime;
typedef struct { double restitution; unsigned candidate_capacity,contact_capacity,event_budget,root_budget; } PsContactPolicy;
typedef struct { uint64_t a,b; unsigned plane_id; double time_lo,time_hi; } PsContactEvent;
typedef struct {
    unsigned count,events,groups,pair_impacts,plane_impacts;
    double pair_loss,plane_loss,max_time_width;
    PsParticle bodies[PS_CONTACT_BODY_CAP];
    PsContactEvent event[PS_CONTACT_EVENT_CAP];
} PsContactStep;
/* Native-only P4c seam, no runtime profile or serialization. One common uniform
 * gravity, reflective planes, no collectors/airflow/rest/friction. Returns NULL on
 * success. Complete output and input are preserved on failure; storage distinct.
 * dt in [0,.001], quotas <=2016/256/64. Approximate event offsets have certified
 * separating/inside brackets, except explicit initial contact residuals. Ambiguous
 * grazing/horizon roots and shared-body simultaneous groups refuse. */
const char *ps_contact_advance(const PsParticle *bodies,unsigned count,const PsWorld *world,
    double dt,const PsContactPolicy *policy,PsContactStep *out);
/* Guarded immutable Ball seam; ordered a.id<b.id, central spherical impact only.
 * Both particles and loss are preserved on failure; use distinct storage. */
const char *ps_contact_pair_response(PsParticle *a,PsParticle *b,double restitution,double *loss);
/* Internal event-time primitives. Inputs previously validated by discovery/world
 * admission; no direct public transport. Output is preserved on error. */
const char *ps_contact_pair_time(const PsParticle *a,const PsParticle *b,double left,unsigned budget,PsContactTime *out);
const char *ps_contact_plane_time(const PsParticle *p,const PsPlane *q,const double gravity[3],double left,unsigned budget,PsContactTime *out);
#endif
