"""Independent static force/torque/cone witnesses and rolling-impulse references."""
import json,math,sys
from pathlib import Path
def add(a,b):return [x+y for x,y in zip(a,b)]
def scale(a,s):return [s*x for x in a]
def sub(a,b):return add(a,scale(b,-1))
def dot(a,b):return sum(x*y for x,y in zip(a,b))
def norm(a):return math.sqrt(dot(a,a))
def cross(a,b):return [a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]]
def witness(e,kind,name):
 ps=e['particles'];pos=[[float(x) for x in p['position']] for p in ps];mass=[float(p['mass']) for p in ps];radius=[float(p['radius']) for p in ps];mu=float(e['contact']['friction']);g=9.81
 if kind.startswith('rolling_'):
  m=mass[0];r=radius[0];v=float(ps[0]['velocity'][0]);omega=float(e['contact']['angular'][0]['omega'][1]);I=.4*m*r*r;J=-(v-r*omega)/(1/m+r*r/I);vf=v+J/m;wf=omega-r*J/I;assert abs(J)<=mu*m*g*.001 and abs(vf-r*wf)<1e-15
  return dict(type='analytical rolling impulse',impulse_Ns=J,final_velocity_mps=vf,final_spin_radps=wf,final_x_m=vf*.001*int(e['total_steps']),note='rolling persists without rolling resistance')
 if kind=='settling':return dict(type='damped floor terminal reference',final_z_m=radius[0],final_speed_mps=0)
 forces=[[0.,0.,-m*g] for m in mass];torques=[[0.,0.,0.] for _ in ps];ratios=[];gaps=[]
 def apply(i,F,arm):forces[i]=add(forces[i],F);torques[i]=add(torques[i],cross(arm,F))
 if 'tetra' in name or name=='triangular_three':
  groups=[[i for i,x in enumerate(pos) if x[0]<0],[i for i,x in enumerate(pos) if x[0]>=0]] if name=='two_tetra_eight' else [list(range(len(ps)))]
  for group in groups:
   top=max(group,key=lambda i:pos[i][2]);base=[i for i in group if i!=top];center=[pos[top][0],pos[top][1],0];N=mass[top]*g/len(base)
   for i in base:
    d=sub(pos[top],pos[i]);length=norm(d);n=scale(d,1/length);rad=sub([pos[i][0],pos[i][1],0],center);rad=scale(rad,1/norm(rad));a=math.hypot(n[0],n[1]);b=n[2];T=N*a/(1+b);t=add(scale(rad,b),[0,0,a]);F=add(scale(n,N),scale(t,T));apply(top,F,scale(n,-radius[top]));apply(i,scale(F,-1),scale(n,radius[i]));apply(i,add(scale(rad,-T),[0,0,mass[i]*g+N]),[0,0,-radius[i]]);ratios.extend([T/N,T/(mass[i]*g+N)]);gaps.extend([length-radius[i]-radius[top],pos[i][2]-radius[i]])
 else:
  columns={}
  for i,x in enumerate(pos):columns.setdefault(tuple(x[:2]),[]).append(i)
  for group in columns.values():
   group.sort(key=lambda i:pos[i][2]);bottom=group[0];apply(bottom,[0,0,g*sum(mass[i] for i in group)],[0,0,-radius[bottom]]);gaps.append(pos[bottom][2]-radius[bottom])
   for k in range(1,len(group)):
    lo,hi=group[k-1:k+1];N=g*sum(mass[i] for i in group[k:]);apply(hi,[0,0,N],[0,0,-radius[hi]]);apply(lo,[0,0,-N],[0,0,radius[lo]]);gaps.append(pos[hi][2]-pos[lo][2]-radius[hi]-radius[lo])
 result=dict(type='static feasible force/torque/Coulomb witness',max_force_defect_N=max(map(norm,forces)),max_torque_defect_Nm=max(map(norm,torques)),max_friction_ratio=max(ratios,default=0),mu=mu,max_support_contact_gap_m=max(map(abs,gaps),default=0));assert result['max_force_defect_N']<1e-12 and result['max_torque_defect_Nm']<1e-12 and result['max_friction_ratio']<=mu and result['max_support_contact_gap_m']<=1e-9,(name,result)
 return result
if __name__=='__main__':
 root=Path(sys.argv[1]);out=Path(sys.argv[2]);assert not out.exists();m=json.loads((root/'manifest.json').read_text());result={c['name']:witness(json.loads((root/c['file']).read_text()),c['kind'],c['name']) for c in m['cases']};out.write_text(json.dumps(result,indent=2)+'\n');print('PASS15 independent references')
