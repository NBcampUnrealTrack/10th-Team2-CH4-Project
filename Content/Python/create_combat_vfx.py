"""Run inside UE 5.6 with PythonScriptPlugin and CascadeToNiagaraConverter enabled.
Creates new assets only; refuses to overwrite any existing destination asset.
"""
import unreal as u
import sys
from pathlib import Path

converter = Path(u.Paths.convert_relative_path_to_full(u.Paths.engine_plugins_dir())) / 'FX/CascadeToNiagaraConverter/Content/Python'
sys.path.insert(0, str(converter.resolve()))
import Paths as P
import CascadeToNiagaraHelperMethods as helper

F = u.FXConverterUtilitiesLibrary
E = u.ScriptExecutionCategory
M = u.MaterialEditingLibrary
AT = u.AssetToolsHelpers.get_asset_tools()
ROOT = '/Game/CombatVFX'
created = []

def new_asset(name, cls, factory):
    path = ROOT + '/' + name
    if u.EditorAssetLibrary.does_asset_exist(path):
        raise RuntimeError('Refusing to overwrite: ' + path)
    asset = AT.create_asset(name, ROOT, cls, factory)
    if not asset:
        raise RuntimeError('Asset creation failed: ' + path)
    created.append(asset)
    return asset

def material(name, kind, rgb):
    mat = new_asset(name, u.Material, u.MaterialFactoryNew())
    mat.set_editor_property('blend_mode', u.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property('shading_model', u.MaterialShadingModel.MSM_UNLIT)
    mat.set_editor_property('two_sided', True)
    M.set_material_usage(mat, u.MaterialUsage.MATUSAGE_NIAGARA_SPRITES)
    uv = M.create_material_expression(mat, u.MaterialExpressionTextureCoordinate, -650, 0)
    age = M.create_material_expression(mat, u.MaterialExpressionParticleRelativeTime, -650, 150)
    mask = M.create_material_expression(mat, u.MaterialExpressionCustom, -350, 0)
    mask.set_editor_property('output_type', u.CustomMaterialOutputType.CMOT_FLOAT1)
    inputs = []
    for name_ in ('UV', 'Age'):
        inp = u.CustomInput()
        inp.set_editor_property('input_name', name_)
        inputs.append(inp)
    mask.set_editor_property('inputs', inputs)
    code = 'float2 p = (UV-0.5)*2; float r=length(p); float a=saturate(Age); '
    if kind == 'star':
        code += 'float ang=atan2(p.y,p.x); float edge=(0.45+0.25*cos(ang*4))*(1-0.55*a); return (1-smoothstep(edge-0.04,edge,r))*pow(1-a,1.5);'
    elif kind == 'ring':
        code += 'float radius=lerp(0.18,0.90,a); return (1-smoothstep(0.035,0.08,abs(r-radius)))*(1-a);'
    elif kind == 'slash':
        code += 'float outer=1-smoothstep(0.84,0.9,r); float inner=smoothstep(0.7,0.76,length(p-float2(0.20,0))); return outer*inner*smoothstep(-0.6,0.1,p.x)*(1-a);'
    else:
        code += 'return (1-smoothstep(0.40,0.48,abs(p.x)+abs(p.y)))*(1-a);'
    mask.set_editor_property('code', code)
    M.connect_material_expressions(uv, '', mask, 'UV')
    M.connect_material_expressions(age, '', mask, 'Age')
    tint = M.create_material_expression(mat, u.MaterialExpressionVectorParameter, -350, 250)
    tint.set_editor_property('parameter_name', 'Tint')
    tint.set_editor_property('default_value', u.LinearColor(*rgb, 1))
    M.connect_material_property(tint, '', u.MaterialProperty.MP_EMISSIVE_COLOR)
    M.connect_material_property(mask, '', u.MaterialProperty.MP_OPACITY)
    M.recompile_material(mat)
    return mat

def module(emitter, name, path, category, version=None):
    args = u.CreateScriptContextArgs(F.create_asset_data(path), version) if version else u.CreateScriptContextArgs(F.create_asset_data(path))
    return emitter.find_or_add_module_script(name, args, category)

def parameter(script, name, value, *args):
    if not script.set_parameter(name, value, *args):
        raise RuntimeError('Niagara input not found: ' + name)

def layer(context, name, mat, count, size, lifetime, speed=0):
    emitter = context.add_empty_emitter(name)
    emitter.set_local_space(False)
    state = module(emitter, 'EmitterState', '/Niagara/Modules/Emitter/EmitterState.EmitterState', E.EMITTER_UPDATE, [1,0])
    parameter(state, 'Life Cycle Mode', F.create_script_input_enum(P.enum_niagara_emitter_life_cycle_mode, 'Self'))
    parameter(state, 'Loop Behavior', F.create_script_input_enum(P.enum_niagara_emitter_state_options, 'Once'))
    parameter(state, 'Loop Duration', F.create_script_input_float(lifetime + 0.05))
    parameter(state, 'Inactive Response', F.create_script_input_enum(P.enum_niagara_inactive_mode, 'Complete (Let Particles Finish then Kill Emitter)'))
    burst = module(emitter, 'Burst', P.script_spawnburst, E.EMITTER_UPDATE, [1,1])
    parameter(burst, 'Spawn Count', F.create_script_input_int(count))
    init = module(emitter, 'InitializeParticle', P.script_initialize_particle, E.PARTICLE_SPAWN, [1,0])
    parameter(init, 'Lifetime', F.create_script_input_float(lifetime))
    parameter(init, 'Sprite Size Mode', F.create_script_input_enum(P.enum_niagara_size_scale_mode, 'Non-Uniform'))
    parameter(init, 'Sprite Size', F.create_script_input_vec2(u.Vector2D(size,size)), True, True)
    if speed:
        velocity = helper.create_script_input_random_range(u.Vector(-speed,-speed,-speed*0.25), u.Vector(speed,speed,speed))
        emitter.set_parameter_directly('Particles.Velocity', velocity, E.PARTICLE_SPAWN)
    module(emitter, 'ParticleState', P.script_particle_state, E.PARTICLE_UPDATE, [1,1])
    if speed:
        module(emitter, 'SolveVelocity', P.script_solve_forces_and_velocity, E.PARTICLE_UPDATE)
    renderer = u.NiagaraSpriteRendererProperties()
    renderer.set_editor_property('material', mat)
    emitter.add_renderer('SpriteRenderer', renderer)

def system(name, layers):
    asset = new_asset(name, u.NiagaraSystem, u.NiagaraSystemFactoryNew())
    context = F.create_system_conversion_context(asset)
    try:
        for args in layers:
            layer(context, *args)
        context.finalize()
    finally:
        context.cleanup()
    return asset

def main():
    names = ['M_HitFlash', 'M_HitRing', 'M_HitChip', 'M_GuardFlash', 'M_GuardRing', 'M_GuardChip', 'M_AttackArc', 'NS_Hit_Cartoon', 'NS_Guard_Cartoon', 'NS_Attack_Cartoon']
    existing = [n for n in names if u.EditorAssetLibrary.does_asset_exist(ROOT+'/'+n)]
    if existing:
        raise RuntimeError('Destination assets already exist; no changes made: '+str(existing))
    white = material('M_HitFlash','star',(2.5,2.3,1.5))
    gold = material('M_HitRing','ring',(1.8,0.9,0.08))
    chips = material('M_HitChip','chip',(1.8,0.45,0.08))
    blue = material('M_GuardFlash','star',(1.2,2.0,2.5))
    cyan = material('M_GuardRing','ring',(0.1,1.1,2.0))
    bluechips = material('M_GuardChip','chip',(0.2,1.3,2.0))
    arc = material('M_AttackArc','slash',(2.0,1.5,0.3))
    system('NS_Hit_Cartoon', [('Flash',white,1,46,0.12),('Ring',gold,1,85,0.25),('Chips',chips,8,10,0.32,140)])
    system('NS_Guard_Cartoon', [('Flash',blue,1,35,0.10),('Ring',cyan,1,75,0.23),('Chips',bluechips,6,7,0.28,110)])
    system('NS_Attack_Cartoon', [('Arc',arc,1,120,0.16)])
    for asset in created:
        if not u.EditorAssetLibrary.save_loaded_asset(asset, only_if_is_dirty=False):
            raise RuntimeError('Save failed: '+asset.get_path_name())
    u.log('COMBAT_VFX_GENERATED: ' + ', '.join(a.get_path_name() for a in created))

main()
