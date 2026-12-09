"""Read-only inventory of real surrounding AST NarrowPassage collision.
Component bounds are a candidate filter, never a proof of physical shape."""
import unreal,json,hashlib
from pathlib import Path
out=Path(r'D:/0 Sirro/Reports/GP-040-A/CP523')
mapfile=Path(r'D:/PWG/Content/POIKit/L_AST_Showcase_PWG.umap')
before=hashlib.sha256(mapfile.read_bytes()).hexdigest()
w=unreal.EditorLoadingAndSavingUtils.load_map('/Game/POIKit/L_AST_Showcase_PWG');assert w
actors=unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
sources=[a for a in actors if a.get_name()=='NarrowPassageActor_C_0']
assert len(sources)==1
source=sources[0]
spline=source.get_components_by_class(unreal.SplineComponent)
assert len(spline)==1 and spline[0].get_number_of_spline_points()==2
a,b=[spline[0].get_location_at_spline_point(i,unreal.SplineCoordinateSpace.WORLD) for i in range(2)]
def vec(v):return [v.x,v.y,v.z]
def trans(t):return dict(location=vec(t.translation),rotation=[t.rotation.x,t.rotation.y,t.rotation.z,t.rotation.w],scale=vec(t.scale3d))
def path(o):return o.get_path_name() if o else None
lo=[min(a.x,b.x)-100,a.y-100,a.z-100];hi=[max(a.x,b.x)+100,a.y+100,a.z+250]
rows=[];errors=[]
# Search actual neighboring collision-bearing components, not just
# components owned by the passage itself. Read-only; no trace mutation,
# actor movement, dynamic spawn, asset save or collision configuration.
for actor in actors:
 for c in actor.get_components_by_class(unreal.PrimitiveComponent):
  try:
   if c.get_collision_enabled()==unreal.CollisionEnabled.NO_COLLISION:continue
   # get_component_bounds is a standard KismetSystemLibrary query.
   o,e,r=unreal.SystemLibrary.get_component_bounds(c)
   v,h=vec(o),vec(e)
   if any(v[i]+h[i]<lo[i] or v[i]-h[i]>hi[i] for i in range(3)):continue
   row=dict(actor=actor.get_name(),actorClass=path(actor.get_class()),component=c.get_name(),componentClass=path(c.get_class()),boundsCenter=v,boundsHalf=h,transform=trans(c.get_world_transform()),tags=list(map(str,c.component_tags)),collision=str(c.get_collision_enabled()),pawn=str(c.get_collision_response_to_channel(unreal.CollisionChannel.ECC_PAWN)),visibility=str(c.get_collision_response_to_channel(unreal.CollisionChannel.ECC_VISIBILITY)))
   if isinstance(c,unreal.StaticMeshComponent):row['mesh']=path(c.get_editor_property('static_mesh'))
   rows.append(row)
  except Exception as e:errors.append(dict(actor=actor.get_name(),component=c.get_name(),error=str(e)))
report=dict(source=path(source),spline=[vec(a),vec(b)],candidateBounds=[lo,hi],components=rows,errors=errors,sourceSHA256=before,unchanged=hashlib.sha256(mapfile.read_bytes()).hexdigest()==before)
assert report['unchanged']
with (out/'narrow-collision-inventory.json').open('x',encoding='utf-8') as f:json.dump(report,f,indent=2)
unreal.log('GP040_NARROW_COLLISION candidates=%d errors=%d unchanged=1'%(len(rows),len(errors)))
