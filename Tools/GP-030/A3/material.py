import unreal
path="/AST_PWGv3/GP030A3"
name="M_TerrainA3"
assert not unreal.EditorAssetLibrary.does_asset_exist(path+"/"+name)
material=unreal.AssetToolsHelpers.get_asset_tools().create_asset(name,path,unreal.Material,unreal.MaterialFactoryNew())
assert material
material.set_editor_property("blend_mode",unreal.BlendMode.BLEND_MASKED)
material.set_editor_property("shading_model",unreal.MaterialShadingModel.MSM_UNLIT)
material.set_editor_property("two_sided",True)
mel=unreal.MaterialEditingLibrary
sample=mel.create_material_expression(material,unreal.MaterialExpressionTextureSampleParameter2D,-400,0)
sample.set_editor_property("parameter_name","TerrainColor")
texture=unreal.load_asset("/Engine/EngineResources/WhiteSquareTexture")
if not texture: texture=unreal.load_asset("/Engine/EngineMaterials/DefaultDiffuse")
assert texture
sample.set_editor_property("texture",texture)
assert mel.connect_material_property(sample,"RGB",unreal.MaterialProperty.MP_EMISSIVE_COLOR)
assert mel.connect_material_property(sample,"A",unreal.MaterialProperty.MP_OPACITY_MASK)
mel.recompile_material(material)
assert unreal.EditorAssetLibrary.save_loaded_asset(material,only_if_is_dirty=False)
unreal.log("GP030A3 MATERIAL_CREATED")
