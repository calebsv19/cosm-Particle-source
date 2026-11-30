#ifndef PS_GRID_H
#define PS_GRID_H
#include "field.h"
const char *ps_grid_admit(const cJSON *j,PsField *f);
void ps_grid_write(const PsField *f,PsWriter *w);
int ps_grid_hash(const PsGrid *g,unsigned sample,char out[65]);
void ps_grid_cell(const PsGrid *g,unsigned sample,unsigned q,double out[3]);
const char *ps_grid_sample(const PsField *f,uint64_t tick,double fraction,const double local[3],double out[3]);
const char *ps_grid_bounds(const PsField *f,uint64_t tick,double start,double end,double lo[3],double hi[3]);
#endif
