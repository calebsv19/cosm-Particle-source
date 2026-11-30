/* Read-only narrow profile validation, linked by the solver-free artifact reader. */
#include "three.h"
#include "profile.h"
#include <math.h>
const char *ps_three_state(const PsWorld *w,const PsParticle *p,unsigned n){
 if(n!=3)return "three_body_count";
 const char *e=ps_contact_state_valid(w,p,n);if(e)return e;
 if(w->plane_count||w->contact.restitution!=0||w->contact.friction!=0)return "three_force_or_law";
 for(unsigned k=0;k<3;k++)if(w->gravity[k]!=0)return "three_force_or_law";
 double low=INFINITY,high=0;
 for(unsigned i=0;i<3;i++){
  if(p[i].radius!=.125||p[i].mass<.25||p[i].mass>4||fabs(p[i].v[0])>2)return "three_body_envelope";
  low=fmin(low,p[i].mass);high=fmax(high,p[i].mass);
  for(unsigned k=0;k<3;k++)if(p[i].omega[k]!=0)return "three_spin_unsupported";
  for(unsigned k=1;k<3;k++)if(p[i].x[k]!=p[0].x[k]||p[i].v[k]!=0)return "three_axial_only";
 }
 if(high/low>16)return "three_mass_ratio";
 return NULL;
}
