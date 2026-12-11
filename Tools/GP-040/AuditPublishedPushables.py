"""Read-only authored POI catalogue and actor asset audit; no map/save modifications."""
import unreal,json,os
from pathlib import Path
out=Path(r'D:/0 Sirro/Reports/GP-040-A/CP425')
assert out.is_dir()
report={'tables':{},'levels':{},'classes':{},'errors':[]}
def prop(o,name):
    return o.get_editor_property(name)
def path(o):
    return o.get_path_name() if o else None
def vec(v):
    return [v.x,v.y,v.z]
def trans(t):
    return {'location':vec(t.translation),'rotation':[t.rotation.x,t.rotation.y,t.rotation.z,t.rotation.w],'scale':vec(t.scale3d)}
def safe(label,fn):
    try:return fn()
    except Exception as e:
        report['errors'].append({'scope':label,'error':str(e)})
        return None
def cdo_audit(name):
    cls=unreal.load_class(None,name)
    assert cls
    obj=unreal.get_default_object(cls)
    return {'class':path(cls),'cdo':path(obj),'tags':[str(x) for x in obj.tags],
        'components':[{'name':x.get_name(),'class':path(x.get_class())} for x in obj.get_components_by_class(unreal.ActorComponent)]}
t=unreal.load_asset('/Game/POIKit/Catalog/DT_UserUndergroundPOIs')
rows=json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(t))
picked={row['Name']:row['SectionLevel'].split('.')[0] for row in rows
        if row.get('Category')=='Pushable_U' and 'Pushable_U_0' in row['Name']}
def read_map(p):
    w=unreal.EditorLoadingAndSavingUtils.load_map(p)
    assert w
    editor=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    result=[]
    for a in editor.get_all_level_actors():
        if isinstance(a,(unreal.WorldSettings,unreal.LevelScriptActor)):continue
        r={'name':a.get_name(),'label':a.get_actor_label(),'class':path(a.get_class()),'tags':[str(t) for t in a.tags],'transform':trans(a.get_actor_transform())}
        if isinstance(a,unreal.POIKitBlock):
            s=a.settings
            r['kit']={'kind':str(s.kind),'collision':str(s.collision),'size':vec(s.size),'ledge':str(s.ast_ledge),'hang':str(s.ast_hang),'positive_x':prop(s,'bFacePositiveX'),'both':prop(s,'bBothASTSides')}
        r['child']=a.is_child_actor()
        parent=a.get_parent_actor()
        r['parent']=parent.get_name() if parent else None
        r['children']=[]
        for c in a.get_components_by_class(unreal.ChildActorComponent):
            child=safe(r['name']+'/'+c.get_name()+'/child_actor',lambda:prop(c,'child_actor'))
            record={'name':c.get_name(),'class':path(prop(c,'child_actor_class')),'actor':child.get_name() if child else None,'location':vec(prop(c,'relative_location')),'rotation':str(prop(c,'relative_rotation')),'scale':vec(prop(c,'relative_scale3d'))}
            if child:
                record['splines']=[{'name':sp.get_name(),'local':[vec(sp.get_location_at_spline_point(i,unreal.SplineCoordinateSpace.LOCAL)) for i in range(sp.get_number_of_spline_points())],'world':[vec(sp.get_location_at_spline_point(i,unreal.SplineCoordinateSpace.WORLD)) for i in range(sp.get_number_of_spline_points())]} for sp in child.get_components_by_class(unreal.SplineComponent)]
                if 'ParkourActor' in record['class']:
                    record['ledge_type']=safe(record['actor']+'/ledge',lambda:str(prop(child,'LedgeType')))
                    record['climb_style']=safe(record['actor']+'/style',lambda:str(prop(child,'ClimbStyle')))
            r['children'].append(record)
        r['components']=[]
        for c in a.get_components_by_class(unreal.PrimitiveComponent):
            e={'name':c.get_name(),'class':path(c.get_class()),'collision':str(c.get_collision_enabled()),'simulates':c.is_simulating_physics()}
            if isinstance(c,unreal.BoxComponent):e['boxHalf']=vec(c.get_unscaled_box_extent())
            if isinstance(c,unreal.StaticMeshComponent):e['mesh']=path(prop(c,'static_mesh'))
            r['components'].append(e)
        for c in a.get_components_by_class(unreal.SplineComponent):
            r.setdefault('splines',[]).append({'name':c.get_name(),'points':[vec(c.get_location_at_spline_point(i,unreal.SplineCoordinateSpace.LOCAL)) for i in range(c.get_number_of_spline_points())]})
        if 'ParkourActor' in r['class']:
            r['parkour']={name:safe(r['name']+'/'+name,lambda: str(prop(a,name))) for name in ['LedgeType','ClimbStyle']}
        result.append(r)
    return result
for key,p in picked.items():
    report['levels'][p]=safe(p,lambda:read_map(p))
target=out/'authored-pushable-audit-r02.json'
assert not target.exists()
target.write_text(json.dumps(report,indent=2,ensure_ascii=False),encoding='utf-8')
unreal.log('GP040_PUSHABLE_AUDIT_RESULT tables=%d levels=%d classes=%d errors=%d'%(len(report['tables']),len(report['levels']),len(report['classes']),len(report['errors'])))