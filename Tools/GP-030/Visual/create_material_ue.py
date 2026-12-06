"""GP-031-V original, masked unlit asset. Run only on Tester's UE slot.
Creates NEW plugin assets in /AST_PWGv3/GP031V. Never edits the accepted A3 material.
Pass a temporary work directory on D: via PWG_V_ART_WORK (required).
"""
import os
import struct
import zlib
from pathlib import Path
import unreal

ROOT = '/AST_PWGv3/GP031V'
MAT = ROOT + '/M_FieldStyleV1'
TEX = ROOT + '/T_FieldStyleDefaultV1'
work = Path(os.environ['PWG_V_ART_WORK']).resolve()
assert work.drive.upper() == 'D:', 'D: staging only'
assert Path(unreal.Paths.project_dir()).resolve() == Path('D:/PWG').resolve(), 'wrong project'
ea = unreal.EditorAssetLibrary
me = unreal.MaterialEditingLibrary
assert not ea.does_asset_exist(MAT) and not ea.does_asset_exist(TEX), 'existing assets: inspect; do not overwrite'
work.mkdir(parents=True, exist_ok=True)

def chunk(tag, data):
    return struct.pack('>I', len(data)) + tag + data + struct.pack('>I', zlib.crc32(tag + data) & 0xffffffff)

# Only a diagnostic default; runtime supplies the exact admitted texture.
rgba = bytes([63,75,77,255,122,86,57,255,0,0,0,0,0,0,0,0])
png = b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB',2,2,8,6,0,0,0))
png += chunk(b'IDAT', zlib.compress(b'\x00'+rgba[:8]+b'\x00'+rgba[8:])) + chunk(b'IEND',b'')
path = work / 'T_FieldStyleDefaultV1.png'
path.write_bytes(png)
task = unreal.AssetImportTask()
for k,v in dict(filename=str(path), destination_path=ROOT, destination_name='T_FieldStyleDefaultV1',
                automated=True, save=False, replace_existing=False).items():
    task.set_editor_property(k,v)
at = unreal.AssetToolsHelpers.get_asset_tools()
at.import_asset_tasks([task])
tex = unreal.load_asset(TEX)
assert tex, 'import failed'
for k,v in dict(srgb=True, compression_settings=unreal.TextureCompressionSettings.TC_DEFAULT,
                filter=unreal.TextureFilter.TF_NEAREST,
                mip_gen_settings=unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS,
                address_x=unreal.TextureAddress.TA_CLAMP,
                address_y=unreal.TextureAddress.TA_CLAMP).items():
    tex.set_editor_property(k,v)
assert ea.save_loaded_asset(tex,only_if_is_dirty=False)
mat = at.create_asset('M_FieldStyleV1', ROOT, unreal.Material, unreal.MaterialFactoryNew())
assert mat
mat.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
mat.set_editor_property('blend_mode', unreal.BlendMode.BLEND_MASKED)
mat.set_editor_property('two_sided', True)
mat.set_editor_property('opacity_mask_clip_value', .5)
data = me.create_material_expression(mat,unreal.MaterialExpressionTextureSampleParameter2D,-350,0)
assert data
data.set_editor_property('parameter_name','TerrainColor')
data.set_editor_property('texture',tex)
data.set_editor_property('sampler_type',unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
assert me.connect_material_property(data,'RGB',unreal.MaterialProperty.MP_EMISSIVE_COLOR)
assert me.connect_material_property(data,'A',unreal.MaterialProperty.MP_OPACITY_MASK)
me.layout_material_expressions(mat)
me.recompile_material(mat)
assert ea.save_loaded_asset(mat,only_if_is_dirty=False)
unreal.log('GP031V_CREATED '+mat.get_path_name()+' '+tex.get_path_name())
