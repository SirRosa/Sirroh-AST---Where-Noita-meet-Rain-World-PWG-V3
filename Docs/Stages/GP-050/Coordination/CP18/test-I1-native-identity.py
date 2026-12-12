from pathlib import Path
import runpy,json,copy,hashlib
O=Path(__file__).parent
g=runpy.run_path(str(O/'I1-native-identity.py'))
checks=0
def check(v):
    global checks
    assert v;checks+=1
def reject(fn):
    global checks
    try:fn()
    except RuntimeError:checks+=1
    else:raise AssertionError('unexpected acceptance')
for suffix in ('E','F'):
    p=O/('20261211-GP050-D1-128-0e157e4a270e-I1-PASSAGE-'+suffix)
    j=json.loads((p/'runtime-result.json').read_bytes())['verdict']
    w=[json.loads((p/(r+'-ready.json')).read_bytes())['state'] for r in ('host','client')]
    b=g['bind'](j['possession'],*w)
    check(b['host']['native']==j['aperture']['first']['principal'])
    check(b['client']['native']==j['aperture']['second']['principal'])
    for stage in ('possession','before_first_cut','after_first_cut'):
        a=j[stage]
        check(g['authority_root'](a['host'],b,'client')['player_id']==b['client']['native'])
        for r in ('host','client'):check(g['local_root'](a[r],b,r)['player_id']==b[r]['native'])
    cases=[
      lambda x:x['host']['roots'].__setitem__(1,copy.deepcopy(x['host']['roots'][0])),
      lambda x:x['client']['roots'][1].__setitem__('role',1),
      lambda x:x['client']['roots'][1].__setitem__('player_id',str(b['client']['native'])),
      lambda x:x['host']['roots'][1].__setitem__('x',99999),
      lambda x:x['client'].__setitem__('epoch',999),
      lambda x:x['host']['roots'][1].__setitem__('role',2),
      lambda x:x['client']['roots'][1].__setitem__('z',float('nan')),
    ]
    for bad in cases:
        x=copy.deepcopy(j['possession']);bad(x);reject(lambda:g['bind'](x,*w))
    x=copy.deepcopy(j['before_first_cut']['host']);x['epoch']+=1;reject(lambda:g['authority_root'](x,b,'client'))
    x=copy.deepcopy(j['before_first_cut']['client']);x['roots'][1]['role']=1;reject(lambda:g['local_root'](x,b,'client'))
    # Numeric native IDs must be selected by actual role/position, not by order or constants.
    x=copy.deepcopy(j['possession'])
    for v in x.values():
        for r in v['roots']:r['player_id']+=100
        v['roots'].reverse()
    bb=g['bind'](x,*w)
    check(bb['host']['native']==b['host']['native']+100 and bb['client']['native']==b['client']['native']+100)
    print(suffix,'real possession/writer and actual pre/post-cut snapshots mapped',b)
print('IDENTITY_TEST PASS',checks,'checks',hashlib.sha256((O/'I1-native-identity.py').read_bytes()).hexdigest())