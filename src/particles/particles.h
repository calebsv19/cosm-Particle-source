#ifndef PS_PARTICLES_H
#define PS_PARTICLES_H
#include "../document/json.h"
#include <stdint.h>
#include "../field/types.h"
#define PS_PARTICLE_CAP 4096u
#define PS_TRACK_CAP 64u
#define PS_TRACK_SAMPLES 256u
#define PS_DESCRIPTOR_BYTES (2u*1024u*1024u)
typedef struct { uint64_t id; unsigned material; double mass,radius,x[3],v[3]; unsigned deposited,collector_id; unsigned rotational; double omega[3],orientation[4]; } PsParticle;
#define PS_PLANE_CAP 6u
#define PS_IMPACT_CAP 8u
typedef struct { unsigned id; double normal[3],offset,restitution,capture_speed; char collector[33]; } PsPlane;
typedef struct { unsigned enabled,sweeps,capacity; double restitution,friction; } PsRestProfilePolicy;
typedef struct { unsigned enabled,constraints,active,sweeps; double dissipation,kick_work,position_work,integration_defect,normal_residual,tangent_residual,penetration; } PsContactLedger;
typedef struct { int enabled; PsRestProfilePolicy contact; double gravity[3],min[3],max[3]; unsigned plane_count; PsPlane planes[PS_PLANE_CAP]; PsField field; } PsWorld;
typedef struct { PsWorld world; unsigned count,tracked_count; PsParticle initial[PS_PARTICLE_CAP]; uint64_t tracked[PS_TRACK_CAP]; } PsParticleSpec;
typedef struct { uint64_t sample; unsigned event; PsParticle particle; } PsTrajectoryEntry;
typedef struct { uint64_t id,total; unsigned count,first; PsTrajectoryEntry entries[PS_TRACK_SAMPLES]; } PsTrajectory;
typedef struct {
    uint64_t highest_id,initial_count,created_count,escaped_count,removed_count;
    double initial_mass,created_mass,escaped_mass,removed_mass;
    unsigned count,track_count,bounded; uint64_t impacts; double impact_loss,deposition_loss;
    PsContactLedger contact; PsParticle live[PS_PARTICLE_CAP]; PsTrajectory tracks[PS_TRACK_CAP];
} PsParticles;
typedef struct { char *data; size_t size,used; int ok; } PsWriter;
void ps_write(PsWriter *w,const char *format,...);
int ps_scalar(const cJSON *j,double *out,double limit);
int ps_vector(const cJSON *j,double out[3],double limit);
const char *ps_particle_admit(const cJSON *j,int with_id,PsParticle *out);
int ps_particle_row(const PsParticle *p,char *out,size_t size);
int ps_particle_unrow(const char *row,PsParticle *out);
int ps_particle_inside(const PsWorld *w,const PsParticle *p);
const char *ps_spec_admit(const cJSON *j,PsParticleSpec *out);
void ps_spec_write(const PsParticleSpec *s,PsWriter *w);
void ps_particles_seed(const PsParticleSpec *spec,PsParticles *out);
const char *ps_particles_step(PsParticles *s,const PsWorld *w,double dt,uint64_t sample);
const char *ps_particles_create(PsParticles *s,const PsWorld *w,PsParticle p,int track,uint64_t sample);
const char *ps_particles_remove(PsParticles *s,uint64_t id,uint64_t sample);
const PsParticle *ps_particle_find(const PsParticles *s,uint64_t id);
void ps_track_append(PsTrajectory *t,const PsParticle *p,uint64_t sample,unsigned event);
const char *ps_planes_admit(const cJSON *j,PsWorld *out);
void ps_planes_write(const PsWorld *w,PsWriter *out);
double ps_plane_gap(const PsPlane *plane,const PsParticle *p);
double ps_gap_tolerance(const PsPlane *plane,const PsParticle *p);
const char *ps_boundary_particle(const PsWorld *w,const PsParticle *p,int initial);
int ps_boundary_feasible(const PsWorld *w);
void ps_gravity_flight(PsParticle *p,const double a[3],double t);
double ps_boundary_hit_time(double gap,double vn,double gn,double left,double tolerance);
const char *ps_boundary_advance(PsParticle *p,const PsWorld *w,double dt,PsParticles *state);
unsigned ps_deposited_count(const PsParticles *s);
double ps_deposited_mass(const PsParticles *s);
double ps_airborne_mass(const PsParticles *s);
int ps_ledger_valid(const PsParticles *s);
int ps_ledger_json(const PsParticles *s,char *out,size_t size);
int ps_particle_json(const PsParticle *p,char *out,size_t size);
int ps_trajectory_json(const PsParticles *s,uint64_t id,uint64_t entry,int latest,char *out,size_t size);
void ps_particles_write(const PsParticles *s,PsWriter *w);
const char *ps_particles_decode(const cJSON *j,const PsParticleSpec *spec,uint64_t completed,PsParticles *out);
#endif
