#ifndef PS_CONTACT_REST_H
#define PS_CONTACT_REST_H
#include "step.h"
#define PS_REST_BODY_CAP 8u
#define PS_REST_CONSTRAINT_CAP 76u
#define PS_REST_DT .001
#define PS_REST_VELOCITY_TOL 1e-8
/* Homogeneous spheres: isotropic I=2mr²/5. Quaternion order w,x,y,z. */
typedef struct { PsParticle sphere;double omega[3],orientation[4]; } PsContactBody;
typedef struct { double restitution,friction;unsigned sweeps,constraint_capacity; } PsRestPolicy;
typedef struct {
    uint64_t a,b;unsigned plane_id;
    double gap,normal_impulse,tangent_impulse[3],target_closing,closing_after,slip_after;
} PsRestConstraint;
typedef struct {
    unsigned count,constraint_count,active_constraints,sweeps;
    double energy_before,gravity_kick_work,dissipation,gravity_position_work,integration_defect;
    double normal_residual,tangent_residual,penetration;
    PsContactBody bodies[PS_REST_BODY_CAP];PsRestConstraint constraints[PS_REST_CONSTRAINT_CAP];
} PsRestStep;
/* Native-only sphere_contact_friction_v1 candidate law. One fixed positive .001s
 * semi-implicit step, common gravity, cold-started unilateral/Coulomb constraints.
 * Inputs/entire output preserved on refusal, distinct storage. No hidden persistent
 * cache: accumulated impulses exist only during this bounded step. Governing state
 * is body pose/linear/angular velocity plus unchanged world/policy. No schema/UI.
 * All unordered pairs and reflective planes receive normal gap/dt constraints;
 * friction/restitution activate only at the declared 1nm contact residual. */
const char *ps_contact_constrained_step(const PsContactBody *bodies,unsigned count,
    const PsWorld *world,const PsRestPolicy *policy,PsRestStep *out);
#endif
