"""Read-only registry reverse discovery of original NarrowPassage maps.
Loads only actual authored map referencers; never saves or changes actors."""
import unreal,json,hashlib
from pathlib import Path
out=Path(r'D:/0 Sirro/Reports/GP-040-A/CP520')
project=Path(r'D:/PWG')
classes=('/Game/POIKit/BP_AST_NarrowPassage','/AST_ParkourSystem/Blueprints/Actor/NarrowPassageActor')
reg=unreal.AssetRegistryHelpers.get_asset_registry();reg.search_all_assets(True)
opts=unreal.AssetRegistryDependencyOptions()
for k,v in dict(include_hard_package_references=True,include_soft_package_references=True,include_searchable_names=False,include_soft_management_references=False,include_hard_management_references=False).items():opts.set_editor_property(k,v)
def vec(v):return [v.x,v.y,v.z]
def trans(t):return dict(location=vec(t.translation),rotation=[t.rotation.x,t.rotation.y,t.rotation.z,t.rotation.w],scale=vec(t.scale3d))
def path(o):return o.get_path_name() if o else None
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
report=dict(references={},maps={},errors=[])
queue=[(c,0) for c in classes];seen=set();maps={}
while queue:
 p,depth=queue.pop(0)
 if p in seen:continue
 seen.add(p)
 if len(seen)>256:raise RuntimeError('bounded referencer budget')
 refs=reg.get_referencers(p,opts)
 if refs is None:raise RuntimeError('no referencer result '+p)
 report['references'][p]=list(map(str,refs))
 for q in map(str,refs):
  assets=reg.get_assets_by_package_name(q)
  if any(str(a.asset_class_path.asset_name)=='World' for a in assets):
   maps[q]=True
  elif depth<3 and any(str(a.asset_class_path.asset_name)=='Blueprint' for a in assets):
   queue.append((q,depth+1))
def disk(pkg):
 parts=pkg.strip('/').split('/')
 if parts[0]=='Game':return project/'Content'/('/'.join(parts[1:])+'.umap')
 candidates=list((project/'Plugins').glob(parts[0]+'/Content'))
 if len(candidates)==1:return candidates[0]/('/'.join(parts[1:])+'.umap')
 return None
assert len(maps)<=16,('map load bound',sorted(maps))
before={}
for q in sorted(maps):
 f=disk(q)
 if not f or not f.is_file():
  report['errors'].append(dict(package=q,reason='physical map path unavailable'));continue
 before[q]=(f,sha(f))
 try:
  w=unreal.EditorLoadingAndSavingUtils.load_map(q);assert w
  rows=[]
  for a in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors():
   cls=path(a.get_class())
   if 'NarrowPassage' not in cls:continue
   row=dict(name=a.get_name(),cls=cls,transform=trans(a.get_actor_transform()),splines=[],boxes=[])
   for c in a.get_components_by_class(unreal.SplineComponent):
    row['splines'].append(dict(name=c.get_name(),length=c.get_spline_length(),points=[vec(c.get_location_at_spline_point(i,unreal.SplineCoordinateSpace.WORLD)) for i in range(c.get_number_of_spline_points())]))
   for c in a.get_components_by_class(unreal.BoxComponent):
    row['boxes'].append(dict(name=c.get_name(),tags=list(map(str,c.component_tags)),location=vec(c.get_world_location()),half=vec(c.get_scaled_box_extent()),collision=str(c.get_collision_enabled()),visibility=str(c.get_collision_response_to_channel(unreal.CollisionChannel.ECC_VISIBILITY))))
   rows.append(row)
  report['maps'][q]=rows
 except Exception as e:report['errors'].append(dict(package=q,error=str(e)))
report['unchanged']=all(sha(f)==h for f,h in before.values())
report['discovered']=sorted(maps);report['scope']='actual reverse registry hard/soft package references, Blueprint chains depth3, at most16 actual World packages'
assert report['unchanged']
with (out/'narrow-ast-audit.json').open('x',encoding='utf-8') as f:json.dump(report,f,indent=2)
unreal.log('GP040_NARROW_AST maps=%d actors=%d errors=%d unchanged=1'%(len(report['maps']),sum(map(len,report['maps'].values())),len(report['errors'])))
