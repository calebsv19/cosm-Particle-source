"""P0.4 independent wire/file qualification. Fixtures are owned by the caller."""
import copy
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
binary = Path(sys.argv[1]).resolve()
root = Path(sys.argv[2]).resolve()
root.mkdir(exist_ok=False)
foreign = Path(sys.argv[3]).resolve() if len(sys.argv)>3 else None
reader = binary.parent / 'particle_sim_result_reader'
checks = 0
agents = []
def check(ok, detail=None):
    global checks
    assert ok, detail
    checks += 1

def wire(op, args=None): return dict(schema='particle_sim_command_v1', op=op, args=args or {})

def scenario(total=12, step=7, rate=3, name='é' * 128):
    return dict(schema='particle_sim_experiment_v1', profile='clock_only_v1', name=name,
                coordinate_system='right_handed_z_up_meters',
                timebase=dict(domain='9007199254740993', ticks_per_second=str(rate)),
                step_ticks=str(step), total_steps=str(total), particles=[])

class Agent:
    def __init__(self):
        self.p = subprocess.Popen([str(binary), '--agent-stdio'], stdin=subprocess.PIPE, stdout=subprocess.PIPE)
        agents.append(self)
        first = self.read('inspect'); self.instance = first['instance']; self.rev = '0'; self.id = 1
    def send(self, req):
        self.p.stdin.write(json.dumps(req, ensure_ascii=False).encode() + b'\n'); self.p.stdin.flush()
        return json.loads(self.p.stdout.readline())
    def read(self, op, args=None):
        r = self.send(wire(op,args)); check(r['ok'],r); return r
    def mutate(self, op, args=None, error=None):
        before = self.read('inspect'); req = wire(op,args)
        req.update(instance=self.instance, expected_revision=self.rev, request_id=str(self.id))
        r = self.send(req)
        if error:
            check(not r['ok'] and (error is True or r['error']==error),r)
            check(self.read('inspect')==before, (op,r))
        else:
            check(r['ok'],r); self.rev=r['revision']; self.id+=1
        return req,r
    def inspect_file(self,path): return self.read('artifact_inspect',{'path':str(path)})
    def open(self,op,path):
        info=self.inspect_file(path)
        return self.mutate(op,{'path':str(path),'artifact_id':info['artifact']['artifact_id']})[1]
    def close(self):
        self.p.stdin.close();self.p.wait(timeout=10);check(self.p.returncode==0)

def unpack(path):
    data=path.read_bytes(); prefix,payload=data.split(b'\n\n',1)
    lines=prefix.decode().splitlines()
    check(lines[0]=='particle_sim_artifact_v1')
    check(int(lines[3].split()[1])==len(payload))
    check(lines[4].split()[1]==hashlib.sha256(payload).hexdigest())
    return lines,json.loads(payload)

def pack(kind, engine, payload):
    if not isinstance(payload,bytes):payload=json.dumps(payload,ensure_ascii=False,separators=(',',':')).encode()
    prefix=f'particle_sim_artifact_v1\nkind {kind}\nengine {engine}\npayload {len(payload)}\nsha256 {hashlib.sha256(payload).hexdigest()}\n\n'.encode()
    return prefix+payload

def normalized(clock):
    c=copy.deepcopy(clock);c['latest'].pop('generation');return c

def readonly_failure(agent,path):
    before=agent.read('inspect');original=path.read_bytes() if path.is_file() and not path.is_symlink() else None
    r=agent.send(wire('artifact_inspect',{'path':str(path)}));check(not r['ok'],r)
    check(agent.read('inspect')==before)
    if original is not None:check(path.read_bytes()==original)

try:
    a,b,c=Agent(),Agent(),Agent()
    model=scenario()
    a.mutate('replace',{'experiment':model})
    sp=root/'scenario.psa';cp=root/'checkpoint.psa';rp=root/'result.psa'
    _,saved=a.mutate('scenario_save',{'path':str(sp)})
    check(saved['artifact']['artifact_id']==hashlib.sha256(sp.read_bytes()).hexdigest())
    check(saved['publication']['temporary_removed'] and isinstance(saved['publication']['directory_synced'],bool))
    lines,payload=unpack(sp)
    canonical=json.dumps(model,ensure_ascii=False,separators=(',',':')).encode()
    check(payload['scenario_id']==hashlib.sha256(canonical).hexdigest())
    b.open('scenario_open',sp)
    check(b.read('inspect')['experiment']==model)
    a.mutate('step',{'steps':'5'})
    _,saved=a.mutate('checkpoint_save',{'path':str(cp)})
    native_info=a.inspect_file(cp);check(native_info['checkpoint_compatible'])
    _,cp_payload=unpack(cp);check(cp_payload['state']['ticks']=='35')
    check(cp_payload['state']['samples']==[[str(i),str(i*7)] for i in range(6)])
    b.open('checkpoint_open',cp)
    check(normalized(a.read('time')['clock'])==normalized(b.read('time')['clock']))
    check(b.read('inspect')['origin']['source_generation']=='1')
    check(b.read('time')['clock']['latest']['generation']=='2')
    # Continuation equals uninterrupted clock/history; source files are not consulted.
    sp.unlink()
    for agent in (a,b):agent.mutate('step',{'steps':'7'})
    check(normalized(a.read('time')['clock'])==normalized(b.read('time')['clock']))
    for i in range(13):
        x=a.read('observe',{'generation':'1','sample':str(i)})['observation']
        y=b.read('observe',{'generation':'2','sample':str(i)})['observation']
        x.pop('generation');y.pop('generation');check(x==y)
    req,result=b.mutate('result_export',{'path':str(rp)})
    check(result['artifact']['parent_artifact_id']==native_info['artifact']['artifact_id'])
    before=b.read('inspect');raw=rp.read_bytes()
    check(b.send(req)['duplicate']);check(b.read('inspect')==before and rp.read_bytes()==raw)
    b.mutate('result_export',{'path':str(rp)},error='file_publish_refused')
    check(rp.read_bytes()==raw)
    opened=c.open('result_open',rp);check(opened['replay'])
    check(normalized(c.read('time')['clock'])==normalized(b.read('time')['clock']))
    for op,args in [('step',{'steps':'1'}),('run',{'steps':'1'}),('pause',{}),('reset',{}),
                    ('checkpoint_save',{'path':str(root/'forbidden.psa')}),('result_export',{'path':str(root/'forbidden.psa')})]:
        c.mutate(op,args,error='frozen_result')
        check(not (root/'forbidden.psa').exists())
    standalone=subprocess.run([str(reader),str(rp),'3'],capture_output=True,text=True,timeout=10)
    check(standalone.returncode==0,standalone.stderr)
    frozen=json.loads(standalone.stdout);check(frozen['observation']['ticks']=='21')
    # The standalone reader has no mutable clock, advance or dispatcher symbols.
    symbols=subprocess.check_output(['nm',str(reader)],text=True)
    for symbol in ('_ps_clock_advance','_ps_clock_init','_ps_dispatch'):
        check(symbol not in symbols,symbol)
    # Existing files, folders, symlinks and symlink parents are preserved.
    sentinel=root/'sentinel';sentinel.write_bytes(b'keep-existing-data')
    b.mutate('scenario_save',{'path':str(sentinel)},error='file_publish_refused')
    check(sentinel.read_bytes()==b'keep-existing-data')
    directory=root/'directory';directory.mkdir()
    b.mutate('scenario_save',{'path':str(directory)},error='file_publish_refused')
    link=root/'symlink';link.symlink_to(sentinel)
    b.mutate('scenario_save',{'path':str(link)},error='file_publish_refused');check(link.is_symlink())
    parentlink=root/'parentlink';parentlink.symlink_to(directory,target_is_directory=True)
    b.mutate('scenario_save',{'path':str(parentlink/'new')},error='file_parent_refused')
    check(not (directory/'new').exists())
    fifo=root/'fifo';os.mkfifo(fifo)
    readonly_failure(c,fifo);readonly_failure(c,link);readonly_failure(c,directory)
    # Parse, semantic and identity failures, including checksummed but wrong content.
    result_lines,result_payload=unpack(rp);engine=result_lines[2].split()[1]
    bad_cases=[b'',b'garbage',raw[:-1],raw+b'\n',raw[:-1]+bytes([raw[-1]^1])]
    for field,value in [('scenario_id','0'*64),('schema','unknown')]:
        bad=copy.deepcopy(result_payload);bad[field]=value;bad_cases.append(pack('result',engine,bad))
    for field,value in [('ticks','83'),('completed_steps','13'),('mode','running'),('generation','0')]:
        bad=copy.deepcopy(result_payload);bad['state'][field]=value;bad_cases.append(pack('result',engine,bad))
    bad=copy.deepcopy(result_payload);bad['state']['samples'][1][1]='999';bad_cases.append(pack('result',engine,bad))
    bad=copy.deepcopy(result_payload);bad['state']['samples'].pop();bad_cases.append(pack('result',engine,bad))
    bad=copy.deepcopy(result_payload);bad['experiment']['profile']='physical';bad_cases.append(pack('result',engine,bad))
    bad_cases.append(pack('result',engine,json.dumps(result_payload).replace('"ticks": "84"','"ticks":"84","ticks":"84"').encode()))
    for i,blob in enumerate(bad_cases):
        path=root/f'bad-{i}.psa';path.write_bytes(blob);readonly_failure(c,path)
        c.mutate('result_open',{'path':str(path),'artifact_id':hashlib.sha256(blob).hexdigest()},error=True)
    wrong_engine=root/'wrong-engine-checkpoint.psa'
    wrong_engine.write_bytes(pack('checkpoint','0'*64,cp_payload))
    info=b.inspect_file(wrong_engine);check(not info['checkpoint_compatible'])
    b.mutate('checkpoint_open',{'path':str(wrong_engine),'artifact_id':info['artifact']['artifact_id']},error='checkpoint_engine_mismatch')
    # A frozen result accepts another producer engine, retaining its identity.
    other_result=root/'other-engine-result.psa';other_result.write_bytes(pack('result','0'*64,result_payload))
    c.open('result_open',other_result);check(c.read('inspect')['origin']['engine_id']=='0'*64)
    moved=root/'changed-after-inspection.psa';moved.write_bytes(raw)
    info=c.inspect_file(moved);moved.write_bytes(pack('result','1'*64,result_payload))
    c.mutate('result_open',{'path':str(moved),'artifact_id':info['artifact']['artifact_id']},error='artifact_id_mismatch')
    b.mutate('checkpoint_open',{'path':str(rp),'artifact_id':hashlib.sha256(raw).hexdigest()},error='artifact_kind_mismatch')
    # All4096 retained records survive a checkpoint and a completed result.
    d=Agent();d.mutate('replace',{'experiment':scenario(5000,3,7,'ring')})
    for _ in range(4):d.mutate('run',{'steps':'1024'})
    d.mutate('pause');ring_cp=root/'ring-checkpoint.psa';d.mutate('checkpoint_save',{'path':str(ring_cp)})
    e=Agent();e.open('checkpoint_open',ring_cp)
    check(normalized(d.read('time')['clock'])==normalized(e.read('time')['clock']))
    for agent in (d,e):agent.mutate('run',{'steps':'1024'})
    check(normalized(d.read('time')['clock'])==normalized(e.read('time')['clock']))
    ring_result=root/'ring-result.psa';e.mutate('result_export',{'path':str(ring_result)})
    check(len(unpack(ring_result)[1]['state']['samples'])==4096)
    frozen=subprocess.run([str(reader),str(ring_result),'905'],capture_output=True,text=True,timeout=10)
    check(frozen.returncode==0 and json.loads(frozen.stdout)['observation']['ticks']=='2715')
    # Maximum admitted tick survives disk, reader and exact-time resume/import.
    f=Agent();f.mutate('replace',{'experiment':scenario(1,18446744073709551615,1000000000,'maximum')})
    f.mutate('step',{'steps':'1'});maximum=root/'max.psa';f.mutate('checkpoint_save',{'path':str(maximum)})
    f.open('checkpoint_open',maximum);check(f.read('time')['clock']['latest']['ticks']=='18446744073709551615')
    # Inclusive16MiB file admission; +1 byte is refused before parser allocation.
    padded=root/'limit.psa';scenario_payload=dict(schema='particle_sim_scenario_v1',scenario_id=hashlib.sha256(canonical).hexdigest(),experiment=model)
    small=json.dumps(scenario_payload,ensure_ascii=False,separators=(',',':')).encode();target=16777216
    pad=target-len(pack('scenario',engine,small))
    for _ in range(4):pad+=target-len(pack('scenario',engine,small+b' '*pad))
    padded.write_bytes(pack('scenario',engine,small+b' '*pad));check(padded.stat().st_size==target)
    c.inspect_file(padded)
    oversized=root/'over-limit.psa';oversized.write_bytes(padded.read_bytes()+b' ');readonly_failure(c,oversized)
    if foreign:
        foreign_cp=foreign/'checkpoint.psa';foreign_result=foreign/'result.psa'
        info=c.inspect_file(foreign_cp);check(not info['checkpoint_compatible'])
        c.mutate('checkpoint_open',{'path':str(foreign_cp),'artifact_id':info['artifact']['artifact_id']},error='checkpoint_engine_mismatch')
        c.open('result_open',foreign_result)
        p=subprocess.run([str(reader),str(foreign_result)],capture_output=True,text=True,timeout=10)
        check(p.returncode==0)
    check(not list(root.glob('.particle-sim-*')))
    print(f'PASS: {checks} persistence wire/file checks; scenario/native continuation, SHA256 identity, frozen reader without advance symbols, immutable publication, IO refusal, corruption/engine/semantic validation, 4096 records, uint64 and16MiB boundaries')
finally:
    for a in agents:a.close()
