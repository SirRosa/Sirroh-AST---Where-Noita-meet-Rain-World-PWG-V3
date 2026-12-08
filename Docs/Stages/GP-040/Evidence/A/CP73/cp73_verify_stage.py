from pathlib import Path
import hashlib,json,subprocess
r=Path(r'D:/0 Sirro/Reports/GP-040-A')
p=Path(r'D:/PWG/Plugins/AST_PWGv3/Source/AST_PWGv3')
def blob(b):return hashlib.sha1(f'blob {len(b)}\0'.encode()+b).hexdigest()
prior=json.loads((r/'CP71-post.json').read_text())
post=json.loads((r/'CP72-staged-post.json').read_text())
dep='Private/Physics2D/GP020Terrain/J3TraversalDependency32.h'
post[dep]='affc96c750c806e13f08c42a374f3dbd16d1947e'
assert prior.keys()==post.keys()
changed=[f for f in prior if prior[f]!=post[f]]
assert set(changed)=={'Public/Traversal/BoundFieldTraversal.h','Private/Physics2D/GP020D32/Runtime32.inl',dep}
assert all(blob((p/f).read_bytes())==v for f,v in prior.items())
for f in changed:
 src=r/('CP73-staged' if f==dep else 'CP72-staged')/f
 assert blob(src.read_bytes())==post[f]
print('CP71 live preimage and CP73 candidate verified; changed:',changed)
(r/'CP73-staged-post.json').write_text(json.dumps(post,indent=2))
# No write to D:/PWG without explicit execution after exclusive slot confirmation.
