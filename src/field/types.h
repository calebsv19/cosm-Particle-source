#ifndef PS_FIELD_TYPES_H
#define PS_FIELD_TYPES_H
#include <stdint.h>
#define PS_FIELD_KNOTS 16u
#define PS_FIELD_SOLIDS 8u
typedef struct { double min[3],max[3]; } PsFieldBox;
typedef struct { uint64_t ticks; double velocity[3]; } PsFieldKnot;
#define PS_GRID_CELLS 512u
#define PS_GRID_SAMPLES 4u
typedef struct {
    int enabled,steady; unsigned n[3],cells,count;
    uint64_t domain,rate;
    double length[3],low[PS_GRID_SAMPLES][3],high[PS_GRID_SAMPLES][3];
    double faces[PS_GRID_SAMPLES][PS_GRID_CELLS][3],residual[PS_GRID_SAMPLES],divergence[PS_GRID_SAMPLES];
    char source_id[65],build_id[65],run_id[65],hash[PS_GRID_SAMPLES][65];
} PsGrid;
typedef struct {
    int enabled; unsigned policy,count,solid_count;
    uint64_t domain,rate,step,until;
    double viscosity,density,origin[3],rotation[3][3],gradient[3][3];
    PsFieldBox support,solids[PS_FIELD_SOLIDS]; PsFieldKnot knots[PS_FIELD_KNOTS];
    char identity[65]; PsGrid grid;
} PsField;
#endif
