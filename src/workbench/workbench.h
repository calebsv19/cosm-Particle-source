#ifndef PS_WORKBENCH_H
#define PS_WORKBENCH_H
#include "../viewer/model.h"
#include "../runtime/command.h"
#define PS_CORPUS_CASES 16u
#define PS_FRICTIONAL_CASES 20u
#define PS_FRICTIONAL_QUALIFIED 18u
#define PS_DYNAMIC_CASES 28u
#define PS_DYNAMIC_QUALIFIED 26u
typedef struct { const char *name,*title,*scope; } PsCorpusEntry;
#define PS_FORM_FIELDS 35u
#define PS_FORM_BYTES 257u
typedef struct {
    PsSession *session;
    PsExperiment *draft;
    PsViewer *viewer;
    char *request;
    unsigned long long expected_revision,next_id;
    char instance[33],reply[PS_REPLY_BYTES],notice[256];
    char fields[PS_FORM_FIELDS][PS_FORM_BYTES],path[PS_PATH_BYTES];
    char corpus_root[PS_PATH_BYTES];
    unsigned preset,body,example,dynamic_corpus;
    int draft_dirty;
} PsWorkbench;
const PsCorpusEntry *ps_workbench_corpus_entry(unsigned index);
const PsCorpusEntry *ps_workbench_dynamic_entry(unsigned index);
const PsCorpusEntry *ps_workbench_selected_entry(const PsWorkbench *w);
unsigned ps_workbench_corpus_count(const PsWorkbench *w);
int ps_workbench_corpus_has_result(const PsWorkbench *w);
int ps_workbench_dynamic_root(PsWorkbench *w,const char *root);
const PsCorpusEntry *ps_workbench_frictional_entry(unsigned index);
int ps_workbench_frictional_root(PsWorkbench *w,const char *root);
void ps_workbench_refusal_notice(PsWorkbench *w,const char *op,const char *error);
int ps_workbench_corpus_root(PsWorkbench *w,const char *root);
void ps_workbench_corpus_select(PsWorkbench *w,int direction);
int ps_workbench_corpus_open(PsWorkbench *w,int result);
extern const char *const ps_form_labels[PS_FORM_FIELDS];
int ps_workbench_init(PsWorkbench *w,PsViewer *viewer);
void ps_workbench_close(PsWorkbench *w);
int ps_workbench_call(PsWorkbench *w,const char *op,const char *args,int mutation);
int ps_workbench_three(PsWorkbench *w);
int ps_workbench_preset(PsWorkbench *w,unsigned preset);
int ps_workbench_apply(PsWorkbench *w,int validate_only);
int ps_workbench_control(PsWorkbench *w,const char *op);
int ps_workbench_file(PsWorkbench *w,const char *op);
int ps_workbench_open(PsWorkbench *w,const char *path);
int ps_workbench_field_enabled(const PsWorkbench *w,unsigned field);
void ps_workbench_fields(PsWorkbench *w);
#endif
