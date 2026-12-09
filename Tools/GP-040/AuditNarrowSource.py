"""Read-only actual published NarrowPassage actor discovery, no asset save/spawn."""
import unreal,json,hashlib
from pathlib import Path
out=Path(r'D:/0 Sirro/Reports/GP-040-A/CP515')
root=Path(r'D:/PWG/Content/POIKit/Published')
assert out.is_dir()
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
files=sorted(root.glob('*.umap'))
before={str(p):sha(p) for p in files}
reg=unreal.AssetRegistryHelpers.get_asset_registry()
reg.search_all_assets(True)
opts=unreal.AssetRegistryDependencyOptions()
opts.set_editor_property('include_hard_package_references',True)
opts.set_editor_property('include_soft_package_references',True)
opts.set_editor_property('include_searchable_names',False)
opts.set_editor_property('include_soft_management_references',False)
opts.set_editor_property('include_hard_management_references',False)
classes=('/Game/POIKit/BP_AST_NarrowPassage','/AST_ParkourSystem/Blueprints/Actor/NarrowPassageActor')
def deps(p):
    x=reg.get_dependencies(p,opts)
    if x is None:raise RuntimeError('missing registry dependency result '+p)
    return sorted(map(str,x))
report={'maps':{},'sources':{},'errors':[]}
def vec(v):return [v.x,v.y,v.z]
def trans(t):return dict(location=vec(t.translation),rotation=[t.rotation.x,t.rotation.y,t.rotation.z,t.rotation.w],scale=vec(t.scale3d))
def path(o):return o.get_path_name() if o else None
for p in files:
    pkg='/Game/POIKit/Published/'+p.stem
    direct=deps(pkg)
    # Search only POI and actor Blueprint dependency chains, not unrelated
    # shared art/material dependencies. Explicitly record this scope.
    seen={pkg};queue=[(q,1) for q in direct if q.startswith(('/Game/POIKit/','/AST_ParkourSystem/Blueprints/Actor/'))]
    matches=set()
    while queue:
        q,depth=queue.pop(0)
        if q in seen:continue
        seen.add(q)
        if q in classes:matches.add(q);continue
        if depth<4:
            queue.extend((x,depth+1) for x in deps(q) if x.startswith(('/Game/POIKit/','/AST_ParkourSystem/Blueprints/Actor/')) and x not in seen)
        if len(seen)>512:raise RuntimeError('dependency budget '+pkg)
    report['maps'][pkg]=dict(direct=direct,sourceMatches=sorted(matches),visited=len(seen))
    if not matches:continue
    try:
        w=unreal.EditorLoadingAndSavingUtils.load_map(pkg);assert w
        editor=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
        rows=[]
        for a in editor.get_all_level_actors():
            cls=path(a.get_class())
            if not any(cls.startswith(x+'.') for x in classes) and 'NarrowPassage' not in cls:continue
            row=dict(name=a.get_name(),cls=cls,transform=trans(a.get_actor_transform()),splines=[],boxes=[])
            for c in a.get_components_by_class(unreal.SplineComponent):
                row['splines'].append(dict(name=c.get_name(),points=[vec(c.get_location_at_spline_point(i,unreal.SplineCoordinateSpace.WORLD)) for i in range(c.get_number_of_spline_points())]))
            for c in a.get_components_by_class(unreal.BoxComponent):
                row['boxes'].append(dict(name=c.get_name(),tags=list(map(str,c.component_tags)),location=vec(c.get_world_location()),half=vec(c.get_scaled_box_extent()),collision=str(c.get_collision_enabled()),visibility=str(c.get_collision_response_to_channel(unreal.CollisionChannel.ECC_VISIBILITY))))
            rows.append(row)
        report['sources'][pkg]=rows
    except Exception as e:report['errors'].append(dict(package=pkg,error=str(e)))
report['unchanged']=before=={str(p):sha(p) for p in files}
report['scope']='actual asset registry, hard and soft POI/actor dependencies depth4, actual actor enumeration in matching maps'
assert report['unchanged']
target=out/'narrow-source-audit.json'
with target.open('x',encoding='utf-8') as f:json.dump(report,f,indent=2)
unreal.log('GP040_NARROW_SOURCE_AUDIT maps=%d matches=%d actors=%d errors=%d unchanged=1'%(len(report['maps']),len(report['sources']),sum(map(len,report['sources'].values())),len(report['errors'])))
