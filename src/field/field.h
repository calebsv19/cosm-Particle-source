#ifndef PS_FIELD_H
#define PS_FIELD_H
#include "../particles/particles.h"
const char *ps_field_admit(const cJSON *j,PsField *f);
void ps_field_write(const PsField *f,PsWriter *w);
int ps_field_identity(PsField *f);
void ps_field_local(const PsField *f,const double x[3],double local[3]);
void ps_field_rotate(const PsField *f,const double local[3],double world[3]);
const char *ps_field_base(const PsField *f,uint64_t tick,double fraction,double out[3]);
const char *ps_field_sample(const PsField *f,uint64_t tick,double fraction,const double x[3],double out[3]);
const char *ps_field_particle(const PsField *f,const PsParticle *p,uint64_t tick);
double ps_drag_tau(const PsField *f,const PsParticle *p);
void ps_drag_flight(PsParticle *p,const double gravity[3],const double fluid[3],double tau,double dt);
const char *ps_field_certificate(const PsField *f,const PsParticle *p,const double gravity[3],const double fluid[3],double tau,uint64_t tick,double offset,double dt);
const char *ps_field_advance(PsParticle *p,const PsWorld *w,uint64_t sample,PsParticles *s);
const char *ps_boundary_drag(PsParticle *p,const PsWorld *w,double dt,PsParticles *s,uint64_t tick,const double fluid[3],double tau);
#endif
