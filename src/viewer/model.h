#ifndef PS_VIEWER_MODEL_H
#define PS_VIEWER_MODEL_H
#include "../experiment/artifact.h"
#include "core_viewport3d.h"
typedef struct {
    PsSnapshot *snapshot;
    uint64_t sample,selected;
    int live;
    CoreViewport3DState camera;
} PsViewer;
const char *ps_viewer_open(PsViewer *v,const char *path);
void ps_viewer_close(PsViewer *v);
int ps_viewer_sample(PsViewer *v,uint64_t sample);
const PsTrajectoryEntry *ps_viewer_entry(const PsTrajectory *t,uint64_t sample);
void ps_viewer_fit(PsViewer *v,double width,double height);
void ps_viewer_project(const PsViewer *v,const double x[3],double width,double height,double out[2]);
int ps_viewer_summary(const PsViewer *v,char *out,size_t size);
#endif
