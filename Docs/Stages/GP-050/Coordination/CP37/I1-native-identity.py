"""Bind actual native numeric player identities to verified local possessions.
No inference from connection GUID equality, no hard-coded native IDs.
"""
import math
def need(v,why):
    if not v:raise RuntimeError(why)
def finite_xyz(v):
    return all(isinstance(v[k],(int,float)) and math.isfinite(v[k]) for k in ('x','y','z'))
def close(root,pos,tolerance=1):
    return finite_xyz(root) and finite_xyz(pos) and all(abs(root[k]-pos[k])<tolerance for k in ('x','y','z'))
def index(roots):
    result={}
    for root in roots:
        n=root['player_id']
        need(type(n) is int and n>0 and n not in result,'invalid/duplicate native ID')
        need(finite_xyz(root),'nonfinite root')
        result[n]=root
    return result
def bind(poses,host_writer,client_writer):
    h,c=poses['host'],poses['client']
    need(h['role']=='host' and c['role']=='client','role mismatch')
    for pose,w in ((h,host_writer),(c,client_writer)):
        need(isinstance(w['player_id'],str) and len(w['player_id'])==32,'missing verified writer connection')
        need(pose['epoch']==w['pawn_epoch'] and pose['ready']==w['ready_epoch'],'writer epoch mismatch')
    need(host_writer['player_id']!=client_writer['player_id'],'duplicate writer connection')
    H,C=index(h['roots']),index(c['roots'])
    need(len(H)==len(C)==2 and set(H)==set(C),'different native player sets')
    need(all(r['role']==3 for r in H.values()),'host roots are not authoritative')
    ap=[n for n,r in C.items() if r['role']==2 and close(r,c['pos'])]
    need(len(ap)==1,'ambiguous actual AP')
    aid=ap[0];hid=next(n for n in H if n!=aid)
    need(C[hid]['role']==1 and close(H[hid],h['pos']) and close(H[aid],c['pos']),'authority/local possession mismatch')
    need(close(C[hid],h['pos']) and not close(H[aid],h['pos']),'ambiguous host possession')
    return {'host':{'native':hid,'epoch':h['epoch'],'ready':h['ready']},'client':{'native':aid,'epoch':c['epoch'],'ready':c['ready']}}
def authority_root(sample,bindings,who):
    host=bindings['host'];target=bindings[who]
    need(sample['role']=='host' and sample['epoch']==host['epoch'] and sample['ready']==host['ready'],'authority possession changed')
    H=index(sample['roots'])
    need(set(H)=={v['native'] for v in bindings.values()} and all(r['role']==3 for r in H.values()),'authority native set changed')
    return H[target['native']]
def local_root(sample,bindings,who):
    target=bindings[who]
    need(sample['role']==who and sample['epoch']==target['epoch'] and sample['ready']==target['ready'],'local possession changed')
    roots=index(sample['roots'])
    need(set(roots)=={v['native'] for v in bindings.values()},'local native set changed')
    r=roots[target['native']]
    need(r['role']==(3 if who=='host' else 2) and close(r,sample['pos'],2),'local native root mismatch')
    return r
