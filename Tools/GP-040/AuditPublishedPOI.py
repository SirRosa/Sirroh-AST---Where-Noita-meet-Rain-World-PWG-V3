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
for name in ['DT_UserShaftModules','DT_UserUndergroundPOIs','DT_UserSurfacePOIs','DT_UserDungeonPOIs']:
    p='/Game/POIKit/Catalog/'+name
    def read_table():
        t=unreal.load_asset(p)
        assert t
        rows=json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(t))
        return {'path':path(t),'rows':rows}
    report['tables'][name]=safe(p,read_table)
for name in ['BP_AST_BalanceBeam','BP_AST_NarrowPassage','BP_AST_Ledge','Underground/Actors/BP_Pushable_U_Crate','Underground/Actors/BP_Pendulum']:
    base='/Game/POIKit/'+name
    p=base+'.'+name.rsplit('/',1)[-1]+'_C'
    report['classes'][name]=safe(p,lambda:cdo_audit(p))
for name in ['BeamActor','NarrowPassageActor','ParkourActor']:
    p='/AST_ParkourSystem/Blueprints/Actor/'+name+'.'+name+'_C'
    report['classes'][name]=safe(p,lambda:cdo_audit(p))
# Open a published source map read-only through the ordinary editor API.
# Load one representative of each category; never save, instantiate, or modify.
tables=report['tables']
picked={}
for tab in tables.values():
    if not tab:continue
    for row in tab['rows']:
        level=row.get('SectionLevel','')
        if not isinstance(level,str) or not level.startswith('/Game/POIKit/Published/'):continue
        for key in ['Pushable_U','Parkour_U','L_POI_Shaft']:
            if key in level and key not in picked:
                picked[key]=level.split('.')[0]
def read_map(p):
    w=unreal.EditorLoadingAndSavingUtils.load_map(p)
    assert w
    editor=unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    result=[]
    for a in editor.get_all_level_actors():
        if isinstance(a,(unreal.WorldSettings,unreal.LevelScriptActor)) or a.is_child_actor():continue
        r={'name':a.get_name(),'label':a.get_actor_label(),'class':path(a.get_class()),'tags':[str(t) for t in a.tags],'transform':trans(a.get_actor_transform())}
        if isinstance(a,unreal.POIKitBlock):
            s=a.settings
            r['kit']={'kind':str(s.kind),'collision':str(s.collision),'size':vec(s.size),'ledge':str(s.ast_ledge),'hang':str(s.ast_hang),'positive_x':prop(s,'bFacePositiveX'),'both':prop(s,'bBothASTSides')}
        r['components']=[]
        for c in a.get_components_by_class(unreal.PrimitiveComponent):
            e={'name':c.get_name(),'class':path(c.get_class()),'collision':str(c.get_collision_enabled()),'simulates':c.is_simulating_physics()}
            if isinstance(c,unreal.BoxComponent):e['boxHalf']=vec(c.get_unscaled_box_extent())
            if isinstance(c,unreal.StaticMeshComponent):e['mesh']=path(prop(c,'static_mesh'))
            r['components'].append(e)
        for c in a.get_components_by_class(unreal.SplineComponent):
            r.setdefault('splines',[]).append({'name':c.get_name(),'points':[vec(c.get_location_at_spline_point(i,unreal.SplineCoordinateSpace.LOCAL)) for i in range(c.get_number_of_spline_points())]})
        result.append(r)
    return result
for key,p in picked.items():
    report['levels'][p]=safe(p,lambda:read_map(p))
target=out/'authored-poi-audit.json'
assert not target.exists()
target.write_text(json.dumps(report,indent=2,ensure_ascii=False),encoding='utf-8')
unreal.log('GP040_POI_AUDIT_RESULT tables=%d levels=%d classes=%d errors=%d'%(len(report['tables']),len(report['levels']),len(report['classes']),len(report['errors'])))