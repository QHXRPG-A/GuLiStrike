"""Rebuild the approved Xuntian L2/L3 impact systems from their art sources."""
from pathlib import Path

import unreal


ROOT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
DEST = '/Game/GuLiStrike/FX/Xuntian/Belly/Blast'
PACK = '/Game/_VFXResources'
OLD_LOD = '/Game/GuLiStrike/FX/CombatExplosions/LOD'
BANDS = ('Near', 'MidFar')
SIMULATION_HZ = {'Near': 24, 'MidFar': 24}
MESHES = ('SM_CloudSphere_03', 'SM_CloudSphere_04', 'SM_CloudSphere_02')
TRIANGLES = {'Near': (1920, 960, 960), 'MidFar': (768, 384, 384)}
ASSETS = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
STATIC = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)


def original(tier, band):
    if band == 'Near':
        name = {2: 'NS_Explosion_04', 3: 'NS_Explosion_07'}[tier]
        return f'{PACK}/Niagara_System/{name}'
    return f'{OLD_LOD}/NS_XuntianBellyExplosion{tier}_Reduced'


def candidate(tier, band):
    return f'{DEST}/NS_XuntianBellyL{tier}_{band}'


def mesh_path(name, band):
    return f'{DEST}/Meshes/{name}_{band}'


def set_simulation_rate(system, band):
    step = 1.0 / SIMULATION_HZ[band]
    if abs(system.get_editor_property('fixed_tick_delta_time') - step) > 1e-8:
        system.set_editor_property('fixed_tick_delta_time', step)
    if not system.get_editor_property('fixed_tick_delta'):
        system.set_editor_property('fixed_tick_delta', True)


def owned_copy(source, destination):
    if ASSETS.does_asset_exist(destination):
        obj = ASSETS.load_asset(destination)
        if ASSETS.get_metadata_tag(obj, 'GuLi.BellyBlast.Source') != source:
            raise ValueError(f'Existing asset has a different source: {destination}')
        return obj
    obj = ASSETS.duplicate_asset(source, destination)
    if not obj:
        raise RuntimeError(f'Could not duplicate {source} into {destination}')
    ASSETS.set_metadata_tag(obj, 'GuLi.BellyBlast.Source', source)
    return obj


def cloud_meshes(band):
    result = {}
    for name, target in zip(MESHES, TRIANGLES[band]):
        src = f'{PACK}/Static_Mesh/{name}'
        base = ASSETS.load_asset(src)
        mesh = owned_copy(src, mesh_path(name, band))
        source_triangles = base.get_num_triangles(0)
        settings = STATIC.get_lod_reduction_settings(base, 0)
        settings.percent_triangles = target / source_triangles
        settings.silhouette_importance = unreal.MeshFeatureImportance.HIGH
        settings.texture_importance = unreal.MeshFeatureImportance.HIGH
        settings.vertex_color_importance = unreal.MeshFeatureImportance.HIGH
        settings.recalculate_normals = False
        STATIC.set_lod_reduction_settings(mesh, 0, settings)
        assert ASSETS.save_loaded_asset(mesh, False), name
        count = mesh.get_num_triangles(0)
        if not 0 < count <= target * 1.10:
            raise RuntimeError(f'{mesh.get_name()}: {count} triangles after reduction, target {target}')
        if mesh.get_num_sections(0) != base.get_num_sections(0):
            raise RuntimeError(f'Material section count mismatch on {name}')
        result[name] = dict(source_triangles=source_triangles, triangles=count,
                            vertices=STATIC.get_number_verts(mesh, 0), path=mesh.get_path_name())
    return result


def mesh_renderers(system):
    # Mesh renderer UClasses are exposed through the shared NiagaraRendererProperties wrapper.
    prefix = system.get_path_name() + ':'
    return {r.get_path_name()[len(prefix):]: r for r in unreal.ObjectIterator(unreal.NiagaraRendererProperties)
            if r.get_path_name().startswith(prefix) and r.get_class().get_name() == 'NiagaraMeshRendererProperties'}


def build_system(tier, band):
    src = original(tier, band)
    dest = candidate(tier, band)
    source = ASSETS.load_asset(src)
    system = owned_copy(src, dest)
    original_renderers = mesh_renderers(source)
    new_renderers = mesh_renderers(system)
    if set(original_renderers) != set(new_renderers):
        raise RuntimeError(f'Renderer mismatch on {dest}')
    bindings = {}
    for key, renderer in new_renderers.items():
        original_slots = original_renderers[key].get_editor_property('Meshes')
        slots = [slot.copy() for slot in original_slots]
        for slot in slots:
            mesh = slot.get_editor_property('Mesh')
            if mesh.get_name() in MESHES:
                slot.set_editor_property('Mesh', ASSETS.load_asset(mesh_path(mesh.get_name(), band)))
        renderer.set_editor_property('Meshes', slots)
        actual = [item.get_editor_property('Mesh').get_path_name() for item in renderer.get_editor_property('Meshes')]
        assert actual == [item.get_editor_property('Mesh').get_path_name() for item in slots], (dest, key)
        bindings[key] = actual
    assert sum(DEST in path for paths in bindings.values() for path in paths) >= 4, dest
    set_simulation_rate(system, band)
    check = unreal.NiagaraService.compile_with_results(dest)
    if not check.success or check.errors:
        raise RuntimeError(f'{dest}: {check.errors}')
    assert ASSETS.save_loaded_asset(system, False), dest
    return dict(source=src, system=dest, mesh_bindings=bindings, simulation_hz=SIMULATION_HZ[band],
                emitters=[str(e.emitter_name) for e in unreal.NiagaraService.list_emitters(dest)],
                compile_errors=list(map(str, check.errors)), compile_warnings=list(map(str, check.warnings)))


def build():
    if unreal.WidgetService.is_pie_running():
        raise RuntimeError('Build candidates in an idle editor')
    meshes = {band: cloud_meshes(band) for band in BANDS}
    systems = [build_system(tier, band) for tier in (2, 3) for band in BANDS]
    return dict(meshes=meshes, systems=systems)
