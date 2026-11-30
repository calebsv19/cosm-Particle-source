"""Frozen P4f scene construction; no numerical implementation."""
import math

def particle(i,x,v=None,m=1):
 return dict(id=str(i),material='1',mass=str(m),radius='0.125',position=[format(z,'.17g') for z in x],velocity=[format(z,'.17g') for z in (v or [0,0,0])])
def plane(i,n,offset=0,e=0):return dict(id=str(i),normal=[format(z,'.17g') for z in n],offset=str(offset),restitution=str(e),collector='',capture_speed='0')
def make(name):
 e=dict(schema='particle_sim_experiment_v1',profile='sphere_contact_friction_v1',name='P4f '+name,coordinate_system='right_handed_z_up_meters',timebase=dict(domain='1',ticks_per_second='1000'),step_ticks='1',total_steps='1',gravity=['0']*3,escape_box=dict(min=['-2']*3,max=['2']*3),tracked_ids=[],particles=[],planes=[],contact=dict(law='cold_unilateral_coulomb_plastic_0p1_v1',restitution='0',friction='0.7',sweeps='64',constraint_capacity='76',angular=[]))
 r=.125
 if name in ('equal_mass_elastic','unequal_mass_lossy','oblique_spin'):
  e['particles']=[particle(1,[-r,0,0],[1,1 if name=='oblique_spin' else 0,0]),particle(2,[r,0,0],[-1,0,0],3 if name=='unequal_mass_lossy' else 1)]
  e['contact']['restitution']='1' if name=='equal_mass_elastic' else '0.5' if name=='unequal_mass_lossy' else '0';e['contact']['friction']='1' if name=='oblique_spin' else '0'
 elif name=='simultaneous_three':e['particles']=[particle(1,[-.25,0,0],[1,0,0]),particle(2,[0,0,0]),particle(3,[.25,0,0],[-1,0,0])]
 elif name=='maximum_eight':
  e['particles']=[particle(i+1,[(i&1)*.5,((i>>1)&1)*.5,1+((i>>2)&1)*.5]) for i in range(8)];e['planes']=[plane(2*k+s+1,[(1 if s==0 else -1) if j==k else 0 for j in range(3)],-9) for k in range(3) for s in range(2)];e['total_steps']='300'
 else:
  e['gravity']=['0','0','-9.81'];e['planes']=[plane(1,[0,0,1])]
  if name=='corner_support':e['particles']=[particle(1,[r,0,r])];e['gravity'][0]='-1';e['planes'].append(plane(2,[1,0,0]));e['total_steps']='10000'
  elif name=='incline_roll':
   n=[-math.sin(.2),0,math.cos(.2)];e['planes']=[plane(1,n)];e['particles']=[particle(1,[r*x for x in n])];e['total_steps']='1000'
  elif name=='lossy_settling':e['particles']=[particle(1,[0,0,.13],[0,0,-.2])];e['planes'][0]['restitution']='0.5';e['total_steps']='10000'
  elif name=='column_three':e['particles']=[particle(i+1,[0,0,r+2*r*i]) for i in range(3)];e['total_steps']='2000'
  elif name=='triangular_three':e['particles']=[particle(1,[-r,0,r]),particle(2,[r,0,r]),particle(3,[0,0,r+math.sqrt(3)*r])];e['total_steps']='2000'
  elif name=='tetrahedral_four':
   e['particles']=[particle(1,[-r,-r/math.sqrt(3),r]),particle(2,[r,-r/math.sqrt(3),r]),particle(3,[0,2*r/math.sqrt(3),r]),particle(4,[0,0,r+math.sqrt(8/3)*r])];e['total_steps']='2000'
  else:raise ValueError(name)
 for p in e['particles']:
  e['tracked_ids'].append(p['id']);e['contact']['angular'].append(dict(id=p['id'],omega=['0','0','1'] if name=='maximum_eight' else ['0']*3,orientation=['1','0','0','0']))
 return e
