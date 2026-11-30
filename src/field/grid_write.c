#include "grid.h"
void ps_grid_write(const PsField *f,PsWriter *w){
    const PsGrid *g=&f->grid;ps_write(w,"{\"schema\":\"particle_sim_physics_sim_airflow_v1\",\"analytical\":");PsField analytic=*f;analytic.grid.enabled=0;ps_field_write(&analytic,w);
    ps_write(w,",\"expected\":{\"source_id\":\"%s\",\"build_id\":\"%s\",\"run_id\":\"%s\"},\"source\":{\"program\":\"physics_sim\",\"profile\":\"periodic3d_unforced_v1\",\"source_id\":\"%s\",\"build_id\":\"%s\",\"run_id\":\"%s\",\"coordinate_system\":\"right_handed_z_up_meters\",\"units\":\"si_m_kg_s\",\"layout\":\"lower_mac_xyz\",\"boundary\":\"periodic_xyz\",\"obstacles\":\"none\",\"sampling\":\"containing_cell_adjacent_faces\",\"domain\":\"%llu\",\"ticks_per_second\":\"%llu\",\"grid\":[\"%u\",\"%u\",\"%u\"],\"length\":[\"%.17g\",\"%.17g\",\"%.17g\"],\"density\":\"%.17g\",\"viscosity\":\"%.17g\",\"accepted\":true,\"steady_reuse\":%s,\"history\":[",g->source_id,g->build_id,g->run_id,g->source_id,g->build_id,g->run_id,(unsigned long long)g->domain,(unsigned long long)g->rate,g->n[0],g->n[1],g->n[2],g->length[0],g->length[1],g->length[2],f->density,f->viscosity,g->steady?"true":"false");
    for(unsigned i=0;i<g->count;i++){
        ps_write(w,"%s{\"ticks\":\"%llu\",\"sequence\":\"%u\",\"residual\":\"%.17g\",\"divergence\":\"%.17g\",\"payload_sha256\":\"%s\",\"faces\":[",i?",":"",(unsigned long long)f->knots[i].ticks,i+1,g->residual[i],g->divergence[i],g->hash[i]);
        for(unsigned q=0;q<g->cells;q++)ps_write(w,"%s\"%.17g;%.17g;%.17g\"",q?",":"",g->faces[i][q][0],g->faces[i][q][1],g->faces[i][q][2]);ps_write(w,"]}");
    }ps_write(w,"]}}");
}
