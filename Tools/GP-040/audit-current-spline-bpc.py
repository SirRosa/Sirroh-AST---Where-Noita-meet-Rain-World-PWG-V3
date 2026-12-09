# Run only in read-only Unreal Python commandlet; never save an asset.
import unreal as u,json,hashlib
from pathlib import Path
p=Path(r'D:/PWG')
o=Path(r'D:/0 Sirro/Reports/GP-040-A/CP482')
assetPath='/AST_ParkourSystem/Blueprints/ActorComponent/BPC_ParkourSystem.BPC_ParkourSystem'
index=p/'Saved/ChatGPT/PWGv3/GP-000/20261128-GP000A-01/GP-000-X/X2/export-index-private.json'
rec=next(x for x in json.loads(index.read_text(encoding='utf-8-sig'))['rows'] if x['asset_path']==assetPath)
assetFile=p/rec['package_file']
sha=lambda f:hashlib.sha256(f.read_bytes()).hexdigest()
before=sha(assetFile)
assert before=='b87dcde6855fc1b977d9719800b235f893e6ffda1d7b07115ca2519aa5f12588'
assert hasattr(u,'BlueprintAnalyzerLibrary')
bp=u.load_asset(assetPath)
assert bp and bp.get_path_name()==assetPath
analysis=u.BlueprintAnalyzerLibrary.analyze_blueprint(bp)
g=json.loads(u.BlueprintAnalyzerLibrary.export_to_json(analysis))
nodes=g.get('Nodes',[]);edges=g.get('Connections',[])
wanted={n['GraphName'] for n in nodes if any(k in n['GraphName'].lower() for k in ('beam','narrow','spline'))}
assert {'BeamMovement','NarrowPassageMovement','Check Beam Walk','Check Narrow Passage'}.issubset(wanted)
picked=[n for n in nodes if n['GraphName'] in wanted]
guids={n['NodeGuid'] for n in picked}
links=[e for e in edges if e['FromNodeGuid'] in guids or e['ToNodeGuid'] in guids]
# Only relevant graph evidence, no unrelated asset exports.
assert sha(assetFile)==before
out=dict(asset=assetPath,assetSHA256=before,graphs=sorted(wanted),nodes=picked,connections=links)
f=o/'current-spline-bpc-audit.json'
assert not f.exists()
f.write_text(json.dumps(out,ensure_ascii=True,indent=2),encoding='utf-8')
u.log('GP040_C10_BPC_READ_ONLY_AUDIT graphs=%d nodes=%d connections=%d sha=%s'%(len(wanted),len(picked),len(links),sha(f)))
