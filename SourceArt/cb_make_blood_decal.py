import unreal
MEL = unreal.MaterialEditingLibrary
path, name = '/Game/CB/Materials', 'M_CB_BloodDecal'
full = path + '/' + name
if unreal.EditorAssetLibrary.does_asset_exist(full):
    unreal.EditorAssetLibrary.delete_asset(full)
mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, path, unreal.Material, unreal.MaterialFactoryNew())
BM = unreal.BlendMode
mat.set_editor_property('blend_mode', BM.BLEND_ALPHA_COMPOSITE)
mat.set_editor_property('material_domain', unreal.MaterialDomain.MD_DEFERRED_DECAL)


uv = MEL.create_material_expression(mat, unreal.MaterialExpressionTextureCoordinate, -900, 0)
seed = MEL.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -900, 120)
seed.set_editor_property('parameter_name', 'Seed'); seed.set_editor_property('default_value', 3.0)
dark = MEL.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -900, 240)
dark.set_editor_property('parameter_name', 'Darkness'); dark.set_editor_property('default_value', 1.0)

code = r'''
float2 p = UV * 2.0 - 1.0;
float r = length(p);
float a = atan2(p.y, p.x);
float lob = 0.50 + 0.16 * sin(a * 5.0 + Seed) + 0.10 * sin(a * 9.0 + Seed * 1.7) + 0.07 * sin(a * 17.0 + Seed * 2.3) + 0.05 * sin(a * 31.0 + Seed * 3.1);
float m = saturate((lob - r) * 9.0);
float d = 0.0;
for (int i = 0; i < 9; i++)
{
    float fi = i + Seed * 0.37;
    float ang = frac(sin(fi * 12.9898) * 43758.5453) * 6.2831;
    float dist = 0.55 + 0.38 * frac(sin(fi * 78.233) * 12345.678);
    float rad = 0.025 + 0.05 * frac(sin(fi * 39.17) * 999.13);
    float2 c = float2(cos(ang), sin(ang)) * dist;
    d = max(d, saturate((rad - length(p - c)) * 45.0));
}
float edge = saturate(1.0 - r);
return float2(max(m, d), edge);
'''
cust = MEL.create_material_expression(mat, unreal.MaterialExpressionCustom, -600, 0)
cust.set_editor_property('code', CODE_OVERRIDE if 'CODE_OVERRIDE' in globals() else code)
cust.set_editor_property('output_type', unreal.CustomMaterialOutputType.CMOT_FLOAT2)
i1 = unreal.CustomInput(); i1.set_editor_property('input_name', 'UV')
i2 = unreal.CustomInput(); i2.set_editor_property('input_name', 'Seed')
cust.set_editor_property('inputs', [i1, i2])
MEL.connect_material_expressions(uv, '', cust, 'UV')
MEL.connect_material_expressions(seed, '', cust, 'Seed')

mask = MEL.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -350, 0)
mask.set_editor_property('r', True); mask.set_editor_property('g', False)
MEL.connect_material_expressions(cust, '', mask, '')
edge = MEL.create_material_expression(mat, unreal.MaterialExpressionComponentMask, -350, 120)
edge.set_editor_property('r', False); edge.set_editor_property('g', True)
MEL.connect_material_expressions(cust, '', edge, '')

# colour: deep red in the thick middle, brighter fresh red at the thin edges, scaled by Darkness
c_mid = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -350, 260)
c_mid.set_editor_property('constant', unreal.LinearColor(0.045, 0.0, 0.0, 1))
c_edge = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant3Vector, -350, 360)
c_edge.set_editor_property('constant', unreal.LinearColor(0.20, 0.004, 0.004, 1))
lerp = MEL.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -150, 260)
MEL.connect_material_expressions(c_edge, '', lerp, 'A')
MEL.connect_material_expressions(c_mid, '', lerp, 'B')
MEL.connect_material_expressions(edge, '', lerp, 'Alpha')
mul = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, 0, 260)
MEL.connect_material_expressions(lerp, '', mul, 'A')
MEL.connect_material_expressions(dark, '', mul, 'B')

op = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, 0, 0)
MEL.connect_material_expressions(mask, '', op, 'A')
op.set_editor_property('const_b', 0.95)
MEL.connect_material_property(op, '', unreal.MaterialProperty.MP_OPACITY)
# alpha composite = premultiplied: colour scaled by coverage
pm = MEL.create_material_expression(mat, unreal.MaterialExpressionMultiply, 150, 260)
MEL.connect_material_expressions(mul, '', pm, 'A')
MEL.connect_material_expressions(op, '', pm, 'B')
MEL.connect_material_property(pm, '', unreal.MaterialProperty.MP_BASE_COLOR)

rough = MEL.create_material_expression(mat, unreal.MaterialExpressionConstant, 0, 420)
rough.set_editor_property('r', 0.16)
MEL.connect_material_property(rough, '', unreal.MaterialProperty.MP_ROUGHNESS)

MEL.recompile_material(mat)
unreal.EditorAssetLibrary.save_asset(full)
import time
open('C:/Users/adorr/Downloads/coombiebodycam/Saved/blooddecal.txt','w').write('ok ' + full + ' ' + str(time.time()))
