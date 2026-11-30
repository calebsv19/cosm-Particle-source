/* P6d catalogue uses only previously qualified descriptors/laws. */
#include "workbench.h"
static const PsCorpusEntry entries[PS_DYNAMIC_CASES]={
    {"arrival_touch_equal_elastic","Touching elastic pair","Event / 0.004 s"},
    {"arrival_gap_equal_elastic","Separated elastic pair","Event / 0.004 s"},
    {"arrival_gap_unequal_lossy","Unequal-mass lossy arrival","Event / 0.004 s"},
    {"arrival_gap_equal_plastic","Plastic pair arrival","Event / 0.004 s"},
    {"arrival_gap_oblique_frictionless","Oblique arrival","Event / 0.004 s"},
    {"arrival_plane_touch_lossy","Touching lossy floor","Event / 0.004 s"},
    {"arrival_plane_gap_lossy","Separated lossy floor","Event / 0.004 s"},
    {"arrival_separating_near_miss","Separating near miss","Event / 0.2 s"},
    {"arrival_late_oblique","Late oblique arrival","Event / 6 s"},
    {"arrival_pair_arrival_on_floor","Pair arrival on floor","Event / 0.02 s"},
    {"sustained_drop_floor","Floor drop","Cold Coulomb / 2 s"},
    {"sustained_drop_floor_relabel","Floor drop (relabelled)","Cold Coulomb / 2 s"},
    {"sustained_drop_floor_perturb","Floor drop (perturbed)","Cold Coulomb / 2 s"},
    {"sustained_drop_column_three","Column drop","Cold Coulomb / 2 s"},
    {"sustained_drop_column_three_relabel","Column drop (relabelled)","Cold Coulomb / 2 s"},
    {"sustained_drop_column_three_perturb","Column drop (perturbed)","Cold Coulomb / 2 s"},
    {"sustained_drop_tetra_four","Tetrahedron drop","Cold Coulomb / 2 s"},
    {"sustained_drop_tetra_four_relabel","Tetrahedron drop (relabelled)","Cold Coulomb / 2 s"},
    {"sustained_drop_tetra_four_perturb","Tetrahedron drop (perturbed)","Cold Coulomb / 2 s"},
    {"sustained_drop_two_tetra_eight","Eight-sphere drop","Cold Coulomb / 2 s"},
    {"sustained_drop_two_tetra_eight_relabel","Eight-sphere drop (relabelled)","Cold Coulomb / 2 s"},
    {"sustained_drop_two_tetra_eight_perturb","Eight-sphere drop (perturbed)","Cold Coulomb / 2 s"},
    {"sustained_floor_velocity_kick","Velocity / rolling","Cold Coulomb / 5 s"},
    {"sustained_floor_spin_kick","Spin / rolling","Cold Coulomb / 5 s"},
    {"sustained_tetra_original","Supported tetrahedron","Cold Coulomb / 2 s"},
    {"sustained_event_drop_floor","Event Floor drop","Event / 2 s"},
    {"refusal_event_nonuniform_column","Unsupported event support","Refusal / state retained"},
    {"refusal_one_sweep_tetra","Insufficient solver sweeps","Refusal / state retained"},
};
const PsCorpusEntry *ps_workbench_dynamic_entry(unsigned i){return i<PS_DYNAMIC_CASES?&entries[i]:NULL;}
unsigned ps_workbench_corpus_count(const PsWorkbench *w){return w->dynamic_corpus==2?PS_FRICTIONAL_CASES:w->dynamic_corpus?PS_DYNAMIC_CASES:PS_CORPUS_CASES;}
const PsCorpusEntry *ps_workbench_selected_entry(const PsWorkbench *w){return w->dynamic_corpus==2?ps_workbench_frictional_entry(w->example):w->dynamic_corpus?ps_workbench_dynamic_entry(w->example):ps_workbench_corpus_entry(w->example);}
int ps_workbench_corpus_has_result(const PsWorkbench *w){return w->example<(w->dynamic_corpus==2?PS_FRICTIONAL_QUALIFIED:w->dynamic_corpus?PS_DYNAMIC_QUALIFIED:PS_CORPUS_CASES-1);}
int ps_workbench_dynamic_root(PsWorkbench *w,const char *root){if(!ps_workbench_corpus_root(w,root))return 0;w->dynamic_corpus=1;return 1;}
