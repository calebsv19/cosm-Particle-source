/* App-owned catalogue/path routing; all admission and state changes use the existing dispatcher. */
#include "workbench.h"
#include <stdio.h>
#include <string.h>
static const PsCorpusEntry entries[PS_CORPUS_CASES]={
    {"tetra_original","Original tetrahedron","Qualified 10 s"},
    {"tetra_relabel","Relabelled tetrahedron","Qualified 10 s"},
    {"tetra_rotate_90","Tetrahedron rotated 90 deg","Qualified 10 s"},
    {"tetra_rotate_0p37","Tetrahedron rotated 0.37 rad","Qualified 10 s"},
    {"column_three","Three-sphere column","Qualified 10 s"},
    {"triangular_three","Three-sphere triangle","Qualified 10 s"},
    {"asymmetric_two_columns","Asymmetric two columns","Qualified 10 s"},
    {"mixed_radius_column","Mixed-radius column","Qualified 10 s"},
    {"two_tetra_eight","Two tetrahedra / eight spheres","Qualified 2 s / 76 constraints"},
    {"tetra_top_down_kick","Small downward top impulse","Qualified 10 s"},
    {"lossy_floor_settling","Lossy floor settling","Qualified 10 s"},
    {"floor_velocity_kick","Velocity kick / persistent roll","Qualified 10 s / persistent rolling"},
    {"floor_spin_kick","Spin kick / persistent roll","Qualified 10 s / persistent rolling"},
    {"tetra_unequal_mass","Unequal-mass tetrahedron","Qualified 10 s"},
    {"tetra_low_friction","Lower-friction tetrahedron","Qualified 10 s"},
    {"late_oblique","Unsupported: late oblique arrival","Unsupported arrival; refuses at step 5001; state retained"}
};
const PsCorpusEntry *ps_workbench_corpus_entry(unsigned index){return index<PS_CORPUS_CASES?&entries[index]:NULL;}
int ps_workbench_corpus_root(PsWorkbench *w,const char *root){
    if(!ps_path_valid(root)){strcpy(w->notice,"Examples unavailable: canonical corpus path required");return 0;}
    strcpy(w->corpus_root,root);w->example=0;w->dynamic_corpus=0;return 1;
}
void ps_workbench_corpus_select(PsWorkbench *w,int direction){
    unsigned count=ps_workbench_corpus_count(w);w->example=(w->example+(direction<0?count-1:1))%count;
    (void)snprintf(w->notice,sizeof(w->notice),"%s | %s",ps_workbench_selected_entry(w)->title,ps_workbench_selected_entry(w)->scope);
}
int ps_workbench_corpus_open(PsWorkbench *w,int result){
    if(!w->corpus_root[0]){strcpy(w->notice,"Examples unavailable: launch the packaged workbench");return 0;}
    if(w->session->clock.running){strcpy(w->notice,"Pause before loading an example");return 0;}
    if(result&&!ps_workbench_corpus_has_result(w)){strcpy(w->notice,"No qualified result; load the refusal example. Accepted state retained.");return 0;}
    char path[PS_PATH_BYTES];int n=snprintf(path,sizeof(path),"%s/%s-%s.psa",w->corpus_root,ps_workbench_selected_entry(w)->name,result?"result":"scenario");
    if(n<0||n>=(int)sizeof(path)){strcpy(w->notice,"Refused: example path limit");return 0;}
    return ps_workbench_open(w,path);
}
