"""Existing headless dispatcher composition reused by the interactive host."""
COMMON = ['src/app/lifecycle.c', 'src/runtime/runtime.c', 'src/runtime/command.c', 'src/runtime/control.c', 'src/particles/commands.c', 'src/particles/motion.c', 'src/particles/mutations.c', 'src/runtime/transport.c', 'src/document/json.c', 'src/document/schema.c', 'src/runtime/clock.c', 'src/runtime/observation.c', 'src/runtime/command_request.c', 'src/experiment/store.c', 'src/experiment/artifact.c', 'src/experiment/artifact_decode.c', 'src/experiment/persistence.c', 'src/particles/scalars.c', 'src/particles/spec.c', 'src/particles/state.c', 'src/particles/codec.c', 'src/particles/boundary_schema.c', 'src/particles/boundary_geometry.c', 'src/particles/impact.c', 'src/field/grid_schema.c', 'src/field/grid_write.c', 'src/field/grid_sample.c', 'src/field/schema.c', 'src/field/sample.c', 'src/field/flight.c', 'src/field/certify.c', 'src/field/integrate.c', 'src/field/commands.c']

# Existing contact primitives and admitted bounded contact profile composition.
COMMON += ['src/contact/pairs.c', 'src/contact/sweep.c']

COMMON += ['src/particles/flight.c','src/particles/impact_time.c','src/contact/toi.c','src/contact/response.c','src/contact/events.c']

COMMON += ['src/contact/world.c','src/contact/rest.c','src/contact/rest_constraints.c']

COMMON += ['src/contact/event_support.c','src/contact/event_step.c']

COMMON += ['src/contact/profile.c','src/contact/ledger.c','src/contact/runtime.c']

# P7b isolated event-Coulomb composition; existing laws retain their owners.
COMMON += ['src/contact/coulomb_step.c','src/contact/coulomb_response.c','src/contact/coulomb_events.c']
COMMON += ['src/contact/transition_project.c', 'src/contact/transition_segment.c', 'src/contact/transition.c']
COMMON += ['src/contact/transition_smooth.c']
COMMON += ['src/contact/transition_retract.c']

COMMON += ['src/contact/three_profile.c','src/contact/three_step.c','src/contact/three_response.c']
