"""Optional original rim overlay for an actual opaque skeletal mesh.
Tester-only new asset; no character asset edits, no replacement of existing overlays.
"""
from pathlib import Path
import unreal
assert Path(unreal.Paths.project_dir()).resolve() == Path('D:/PWG').resolve(), 'wrong project'
root = '/AST_PWGv3/GP031V'
name = 'M_CharacterRimV1'
ea = unreal.EditorAssetLibrary
me = unreal.MaterialEditingLibrary
assert not ea.does_asset_exist(root+'/'+name), 'existing asset; inspect, do not overwrite'
mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name,root,unreal.Material,unreal.MaterialFactoryNew())
assert mat
mat.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_UNLIT)
mat.set_editor_property('blend_mode',unreal.BlendMode.BLEND_TRANSLUCENT)
mat.set_editor_property('used_with_skeletal_mesh',True)
def node(cls,**props):
    n=me.create_material_expression(mat,cls,0,0)
    assert n
    for k,v in props.items():n.set_editor_property(k,v)
    return n
rim=node(unreal.MaterialExpressionFresnel)
strength=node(unreal.MaterialExpressionScalarParameter,parameter_name='RimStrength',default_value=.28)
mul=node(unreal.MaterialExpressionMultiply)
color=node(unreal.MaterialExpressionVectorParameter,parameter_name='RimColor',
           default_value=unreal.LinearColor(.42,.52,.57,1.))
assert me.connect_material_expressions(rim,'',mul,'A')
assert me.connect_material_expressions(strength,'',mul,'B')
assert me.connect_material_property(mul,'',unreal.MaterialProperty.MP_OPACITY)
assert me.connect_material_property(color,'RGB',unreal.MaterialProperty.MP_EMISSIVE_COLOR)
me.layout_material_expressions(mat);me.recompile_material(mat)
assert ea.save_loaded_asset(mat,only_if_is_dirty=False)
unreal.log('GP031V_RIM_CREATED '+mat.get_path_name())
