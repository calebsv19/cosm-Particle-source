#ifndef PS_CONTACT_REST_INTERNAL_H
#define PS_CONTACT_REST_INTERNAL_H
#include "rest.h"
#include "physics/rigid3d/rigid_convex_manifold_solver_3d.h"
typedef struct {
    BallRigid3DContactCache cache;
    BallRigid3DConvexPreparedManifold prepared;
    unsigned a,b,plane;
    double gap;
} PsRestWorkConstraint;
typedef struct {
    PsRestStep result;PsContactPairs keys;
    BallRigidBody3D bodies[PS_REST_BODY_CAP+PS_PLANE_CAP];
    PsRestWorkConstraint constraints[PS_REST_CONSTRAINT_CAP];
    unsigned plane_order[PS_PLANE_CAP];
} PsRestWork;
const char *ps_rest_initialize(PsRestWork *work,const PsContactBody *input,unsigned count,const PsWorld *world);
const char *ps_rest_assemble_support(PsRestWork *work,const PsContactBody *input,const PsWorld *world,const PsRestPolicy *policy);
const char *ps_rest_assemble(PsRestWork *work,const PsContactBody *input,const PsWorld *world,const PsRestPolicy *policy);
const char *ps_rest_residuals(PsRestWork *work);
#endif
