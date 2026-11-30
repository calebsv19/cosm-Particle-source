/* Qualified P7 references; domain catalogue routing uses the existing dispatcher. */
#include "workbench.h"
static const PsCorpusEntry entries[PS_FRICTIONAL_CASES]={
    {"pair_slide","Pair slide","Isolated Coulomb / 0.004 s"},
    {"pair_stick","Pair stick","Isolated Coulomb / 0.004 s"},
    {"pair_unequal","Pair unequal","Isolated Coulomb / 0.004 s"},
    {"pair_spin_reverse","Pair spin reverse","Isolated Coulomb / 0.004 s"},
    {"plane_slide","Plane slide","Isolated Coulomb / 0.004 s"},
    {"plane_stick","Plane stick","Isolated Coulomb / 0.004 s"},
    {"plane_spin","Plane spin","Isolated Coulomb / 0.004 s"},
    {"plastic_threshold","Plastic threshold","Isolated Coulomb / 0.004 s"},
    {"gap_pair_spin","Gap pair spin","Isolated Coulomb / 0.004 s"},
    {"gap_plane_slide","Gap plane slide","Isolated Coulomb / 0.004 s"},
    {"separate_supported_airborne","Separate supported airborne","Support/flight / 2 s / quiet tail"},
    {"arrival_on_supported","Arrival on supported","Support/flight / 2 s / quiet tail"},
    {"lift_off_reimpact","Lift off reimpact","Support/flight / 2 s / quiet tail"},
    {"bounce_settle","Bounce settle","Support/flight / 2 s / quiet tail"},
    {"supported_rolling","Supported rolling","Support/flight / 2 s / moving"},
    {"arrival_on_supported_relabel","Arrival on supported relabel","Support/flight / 2 s / quiet tail"},
    {"arrival_on_supported_height_perturb","Arrival on supported height perturb","Support/flight / 2 s / quiet tail"},
    {"arrival_on_supported_oblique","Arrival on supported oblique","Support/flight / 2 s / moving"},
    {"refusal_isolated_support","Unsupported isolated support","Refusal / state retained"},
    {"refusal_transition_budget","Insufficient transition sweeps","Refusal at tick 141 / batch retained"},
};
const PsCorpusEntry *ps_workbench_frictional_entry(unsigned i){return i<PS_FRICTIONAL_CASES?&entries[i]:NULL;}
int ps_workbench_frictional_root(PsWorkbench *w,const char *root){if(!ps_workbench_corpus_root(w,root))return 0;w->dynamic_corpus=2;return 1;}
