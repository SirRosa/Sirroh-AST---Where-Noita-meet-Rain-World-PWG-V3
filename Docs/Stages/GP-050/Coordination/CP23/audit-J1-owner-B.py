"""Verify B against its actual host/AP/AP ownership, never infer from a
matching substring in the host's forwarded log."""
from pathlib import Path
import runpy,sys
O=Path(__file__).parent
s=(O/'audit-J1-owner.py').read_text(encoding='utf-8-sig')
a="assert r['ownerOutcome'] in (h if n!=3 else c)"
assert s.count(a)==1
s=s.replace(a,"assert r['ownerOutcome'] in (h if n==2 else c)")
a="chain=runpy.run_path(str(O/'audit-I1-product-chain.py'));chain['audit'](run)"
assert s.count(a)==1
s=s.replace(a,"""chain=runpy.run_path(str(O/'audit-I1-product-chain.py'));chain['audit'](run)
decoder=runpy.run_path(str(O/'I1B-aperture-proof.py'))
wal=Path('D:/PWGT')/run/'F5-Isolated'/'TerrainJournal'
bindings=v['nativeBindings']
for n,k,role,seq in ((2,'first_mutation','host',1),(3,'second_mutation','client',1),(4,'third_mutation','client',2)):
 row=v[k]
 m=decoder['target_from_record'](wal/(str(n)+'.record'),n,row['walSHA'],f(row['ownerOutcome'])['root'])
 assert m['principal']==bindings[role]['native'] and m['pawnGeneration']==bindings[role]['epoch'] and m['sequence']==seq""")
sys.argv=[str(O/'audit-J1-owner.py'),sys.argv[1] if len(sys.argv)>1 else '20261211-GP050-D1-128-45ccf700227d-J1-OWNER-B']
exec(compile(s,str(O/'audit-J1-owner.py'),'exec'),dict(__file__=str(O/'audit-J1-owner.py'),__name__='__main__'))
