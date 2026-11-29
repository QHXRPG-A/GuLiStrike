"""Publish the production ship damage rules derived from the imported tables."""
import json
import math
import os
import tempfile
from pathlib import Path

import unreal


VARIANTS = (('200', 200, False), ('600', 600, False), ('NoSurvivors', 600, True))


def export_manifests(root, validate_rules):
    dest = root / 'Config/Hybrid'
    verified = {}
    with tempfile.TemporaryDirectory(dir=dest) as stage:
        for key, population, trial in VARIANTS:
            filename = f'RuntimeManifest-{key}.json'
            candidate = Path(stage) / filename
            api = unreal.GuLiHybridAuthoringLibrary
            result = json.loads(api.export_runtime_manifest(population, str(candidate), trial))
            if not result['success']:
                raise RuntimeError(f'{filename}: {result}')
            result = json.loads(api.validate_runtime_manifest(str(candidate)))
            if not result['success']:
                raise RuntimeError(f'{filename}: {result}')
            rules = {r['id']: r for r in json.loads(candidate.read_bytes())['rules']}
            validate_rules(rules)
            verified[filename] = len(rules)
        for filename in verified:
            os.replace(Path(stage) / filename, dest / filename)
    return verified


def sync_air_guns(root, source_rows, preflight=False):
    slots = {'SC_CIWS': 'Xuntian.AirGuns', 'SC_Single_Barrel_Turret': 'Xuntian.SingleBarrel'}
    parts = {r['PartId']: r for r in source_rows}
    required = {}
    for part, slot in slots.items():
        damage = float(parts[part]['AirShotDamage'])
        rule = f'damage/11:player/ship/{len(slot)}:{slot}/{len(slot)}:{slot}'
        for prefix in ('', 'settle/effect/linear/', 'settle/effect/runtime/'):
            required[prefix + rule] = damage

    def matches(rules):
        return all(key in rules and math.isclose(float(rules[key]['damage']), damage, rel_tol=1e-6)
                   for key, damage in required.items())

    def verify(rules):
        if not matches(rules):
            raise RuntimeError('Exported ship damage rules differ from the imported Parts rows')

    for key, _, _ in VARIANTS:
        path = root / 'Config/Hybrid' / f'RuntimeManifest-{key}.json'
        if path.is_file() and matches({r['id']: r for r in json.loads(path.read_bytes())['rules']}):
            continue
        world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
        if world.get_path_name().split('.')[0] != '/Game/Maps/LVL_CommanderMassPrototype':
            raise RuntimeError('Open LVL_CommanderMassPrototype to export the changed ship damage rules')
        return {'refresh_required': True} if preflight else export_manifests(root, verify)
    return {'refresh_required': False}
