from pathlib import Path
import hashlib, shutil, json
root=Path(__file__).resolve().parent
src=Path('D:/PWG/Plugins/AST_PWGv3/Source/AST_PWGv3/Public')
names=['WorldField/'+x+'.h' for x in ('Field','Contour','Publication','ConsumerA1','LifecycleA2','ActiveSetA','JointFixtureA','J1DigestA','J1FieldOwner','J3FieldWireA')]+['Integration/GP020GP030J1.h','Persistence/PWGv3PersistenceCore.h']
manifest={}
for n in names:
    p=src/n
    b=p.read_bytes()
    target=root/'src'/n
    target.parent.mkdir(parents=True,exist_ok=True)
    target.write_bytes(b)
    assert p.read_bytes()==b==target.read_bytes()
    manifest[n]={'sha256':hashlib.sha256(b).hexdigest(),'git_blob':hashlib.sha1(b'blob '+str(len(b)).encode()+b'\0'+b).hexdigest(),'bytes':len(b)}
(root/'dependencies.json').write_text(json.dumps(manifest,indent=2),encoding='utf-8')
print(json.dumps(manifest,indent=2))
