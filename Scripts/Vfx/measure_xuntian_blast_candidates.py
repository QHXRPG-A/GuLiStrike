"""Compare the original and reduced cloud geometry on identical particle samples."""
from array import array
import json
from pathlib import Path
import statistics
import tempfile


def collect():
    import unreal
    import author_xuntian_blast_meshes as blast
    from capture_xuntian_blast_review import record_cache
    from measure_xuntian_blast import PRIMARY

    folder = Path(tempfile.mkdtemp(prefix='GuLiXuntianCloudGeometry-'))
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    manifest = {'runs': 12, 'mesh_order': blast.MESHES, 'cases': {}}
    for band in ('Original', *blast.BANDS):
        for name in blast.MESHES:
            path = f'{blast.PACK}/Static_Mesh/{name}' if band == 'Original' else blast.mesh_path(name, band)
            mesh = blast.ASSETS.load_asset(path)
            vertices = set()
            for section in range(mesh.get_num_sections(0)):
                points = unreal.ProceduralMeshLibrary.get_section_from_static_mesh(mesh, 0, section)[0]
                vertices.update(p.to_tuple() for p in points)
            with (folder / f'{band}-{name}.f32').open('wb') as out:
                array('f', (v for p in sorted(vertices) for v in p)).tofile(out)
    for tier in (2, 3):
        field = blast.ASSETS.load_asset(f'/Game/GuLiStrike/FX/Xuntian/Belly/DA_XuntianBellyImpact{tier}')
        for band in blast.BANDS:
            key = f'L{tier}-{band}'
            source = blast.candidate(tier, band)
            asset = blast.ASSETS.load_asset(source)
            fixed = asset.get_editor_property('fixed_tick_delta')
            sample_hz = 1. / asset.get_editor_property('fixed_tick_delta_time') if fixed else 30.
            sample_count = round(.5 * sample_hz) + 1
            names = set(PRIMARY[tier-1]).intersection(str(e.emitter_name)
                for e in unreal.NiagaraService.list_emitters(source) if e.is_enabled)
            offsets = []
            with (folder / f'{key}.f32').open('wb') as out:
                for run in range(manifest['runs']):
                    cache = record_cache(world, asset, unreal.Vector(0, 0, 18000),
                        field.radius / field.visual_reference_radius, field.radius, 3707 + 43 * run,
                        sample_count, 120 if fixed else sample_hz)
                    assert cache.get_num_frames() == sample_count, (key, run)
                    for frame in range(sample_count):
                        if cache.get_start_seconds() + frame / sample_hz > .5 + 1e-5:
                            break
                        start = out.tell() // 60
                        data = array('f')
                        for emitter in sorted(names):
                            positions = cache.read_position_attribute('Position', emitter, False, frame)
                            sizes = cache.read_vector_attribute('Scale', emitter, frame)
                            velocities = cache.read_vector_attribute('Velocity', emitter, frame)
                            rotations = cache.read_quat_attribute('MeshOrientation', emitter, False, frame)
                            indices = cache.read_int_attribute('MeshIndex', emitter, frame)
                            colors = cache.read_color_attribute('Color', emitter, frame)
                            assert len(sizes) == len(positions) == len(velocities)
                            for i, (p, s, v) in enumerate(zip(positions, sizes, velocities)):
                                quaternion = rotations[i].to_tuple() if rotations else (0, 0, 0, 1)
                                mesh_index = indices[i] if indices else 0
                                assert 0 <= mesh_index < len(blast.MESHES)
                                data.extend((*p.to_tuple(), *s.to_tuple(), *v.to_tuple(), *quaternion,
                                             mesh_index, colors[i].a if colors else 1))
                        data.tofile(out)
                        offsets.append([run, frame, start, len(data) // 15])
            manifest['cases'][key] = dict(radius_cm=field.radius, band=band, system=source,
                                          frames_per_second=sample_hz, offsets=offsets)
    (folder / 'samples.json').write_text(json.dumps(manifest), encoding='utf8')
    return str(folder)


def analyze(folder):
    import numpy as np
    from measure_xuntian_blast import _cloud_edge

    manifest = json.loads((folder / 'samples.json').read_text(encoding='utf8'))
    angles = 2 * np.pi * np.arange(16) / 16
    headings = np.array([np.cos(angles), np.sin(angles), np.zeros(16)]).T
    geometry = {}
    for band in ('Original', 'Near', 'MidFar'):
        geometry[band] = []
        for name in manifest['mesh_order']:
            vertices = np.fromfile(folder / f'{band}-{name}.f32', dtype='float32').reshape(-1, 3).astype('float64')
            geometry[band].append((vertices, float(np.linalg.norm(vertices, axis=1).max())))
    result = {}
    for key, case in manifest['cases'].items():
        rows = np.memmap(folder / f'{key}.f32', dtype='float32', mode='r').reshape(-1, 15)
        medians = {}
        for band in ('Original', case['band']):
            peaks = [0.] * manifest['runs']
            for run, frame, start, count in case['offsets']:
                if count:
                    edges = _cloud_edge(rows[start:start+count], geometry[band], headings)
                    peaks[run] = max(peaks[run], float(np.median(edges)))
            medians[band] = statistics.median(peaks)
        old, new = medians['Original'], medians[case['band']]
        result[key] = dict(target_cm=case['radius_cm'], source_cm=round(old, 2), candidate_cm=round(new, 2),
            candidate_vs_source_percent=round(100 * (new/old - 1), 2),
            within_target=abs(new/case['radius_cm']-1) <= .05)
    return dict(runs=manifest['runs'], expansion_seconds=.5, directions=16, results=result)


if __name__ == '__main__':
    import sys
    report = analyze(Path(sys.argv[1]))
    Path(sys.argv[2]).write_text(json.dumps(report, indent=2) + '\n', encoding='utf8')
    print(json.dumps(report))
