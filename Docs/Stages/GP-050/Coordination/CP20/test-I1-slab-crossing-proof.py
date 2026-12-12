from pathlib import Path
import json,copy,runpy,hashlib
O=Path(__file__).parent
g=runpy.run_path(str(O/'I1-slab-crossing-proof.py'))
src=Path('D:/PWG/Plugins/AST_PWGv3/Source/AST_PWGv3/Public/WorldField/Visual/ShowcaseField.h')
assert 'if(z>=20&&z<30)return primary;' in src.read_text()
checks=1
def check(v):
    global checks
    assert v;checks+=1
def rejected(fn):
    global checks
    try: result=fn()
    except AssertionError:checks+=1
    else:check(not result['pass'])
for suffix,roles in [('G',('client',)),('H',('client','host'))]:
    p=O/('20261211-GP050-D1-128-0e157e4a270e-I1-PASSAGE-'+suffix)
    j=json.loads((p/'runtime-result.json').read_bytes());lo,hi=j['verdict']['aperture']['safeCenterCm']
    for who in roles:
        raw=[json.loads(line) for line in (p/(who+'-actual-descent.jsonl')).read_text().splitlines()]
        l=[x['local'] for x in raw if 'local' in x];a=[x['authority'] for x in raw if 'authority' in x]
        r=g['crossing'](l,a,lo,hi);check(r['pass'])
        old=any(x['pos']['z']<10 for x in r['local']) and any(x['root']['z']<10 for x in r['authority'])
        check(old==(not(suffix=='H' and who=='host')))
        for which in ('local','authority'):
            ll,aa=copy.deepcopy(l),copy.deepcopy(a)
            if which=='local':
                for x in ll:
                    if x['pos']['z']<20:x['pos']['x']=hi+.001
            else:
                for x in aa:
                    if x['root']['z']<20:x['root']['x']=lo-.001
            rejected(lambda:g['crossing'](ll,aa,lo,hi))
        ll=copy.deepcopy(l)
        for x in ll:x['grounded']=False
        rejected(lambda:g['crossing'](ll,a,lo,hi))
        aa=copy.deepcopy(a)
        for x in aa:x['root']['vz']=0
        rejected(lambda:g['crossing'](l,aa,lo,hi))
        aa=copy.deepcopy(a);aa[1]['seq']=aa[0]['seq']
        rejected(lambda:g['crossing'](l,aa,lo,hi))
        rejected(lambda:g['crossing'](l,[],lo,hi))
        print(suffix,who,'actual passage witnesses',len(r['local']),len(r['authority']),'legacy',old)
print('SLAB_WITNESS_TEST_PASS',checks,'checks',hashlib.sha256((O/'I1-slab-crossing-proof.py').read_bytes()).hexdigest())
