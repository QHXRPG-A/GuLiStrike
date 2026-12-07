"""Render four UE review pairs for cloud geometry or for explosion simulation cadence."""
import json
import math
import tempfile
import traceback
from pathlib import Path

import unreal

import author_xuntian_blast_meshes as blast


FRAME_RATE = 24
CACHE_RATE = 48
MAX_SECONDS = 5
WIDTH, HEIGHT = 512, 352
V = unreal.Vector
ACTIVE = None


def record_cache(world, system, position, scale, radius, seed, frame_count, rate=CACHE_RATE):
    comp = unreal.NiagaraFunctionLibrary.spawn_system_at_location(
        world, system, position, auto_activate=False, auto_destroy=False, pre_cull_check=False)
    try:
        comp.set_force_solo(True)
        comp.set_editor_property('allow_scalability', False)
        comp.set_variable_float('User.Area_Scale', scale)
        comp.set_variable_float('User.Radius', radius)
        comp.set_random_seed_offset(seed)
        comp.activate(True)
        cache = unreal.NiagaraSimCacheFunctionLibrary.create_niagara_sim_cache(world)
        params = unreal.NiagaraSimCacheCreateParameters()
        params.set_editor_property('attribute_capture_mode', unreal.NiagaraSimCacheAttributeCaptureMode.ALL)
        factory = unreal.get_default_object(unreal.AsyncNiagaraCaptureSimCache)
        action, cache = factory.call_method('CaptureNiagaraSimCacheMultiFrame',
            (cache, params, comp, frame_count, 1, True, 1 / rate))
        action.call_method('Activate')
        assert cache.is_cache_valid() and cache.get_num_frames() >= 3, system.get_name()
        return cache
    finally:
        comp.destroy_component(comp.get_owner() or comp)


class Review:
    def __init__(self, compare_rates=False):
        self.folder = Path(tempfile.mkdtemp(prefix='GuLiXuntianBlast-'))
        self.editor = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
        self.world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
        self.selection = list(self.editor.get_selected_level_actors())
        self.queue = [(tier, band) for tier in (2, 3) for band in blast.BANDS]
        self.compare_rates = compare_rates
        self.frame_rate = 50 if compare_rates else FRAME_RATE
        self.sample_frames = (round(self.frame_rate * 3 / FRAME_RATE), round(self.frame_rate * 9 / FRAME_RATE))
        self.data = {'frame_rate': self.frame_rate, 'size': [WIDTH, HEIGHT], 'cases': {}, 'stage': 'starting',
                     'comparison': 'simulation_rate' if compare_rates else 'cloud_geometry'}
        self.actors = []
        self.position = V(0, 0, 80000)
        self.phase = 'case'
        self.busy = False

    def save(self):
        tmp = self.folder / 'review.tmp'
        tmp.write_text(json.dumps(self.data, indent=2), encoding='utf8')
        tmp.replace(self.folder / 'review.json')

    def actor(self, cls, pos):
        obj = self.editor.spawn_actor_from_class(cls, pos, unreal.Rotator(), transient=True)
        assert obj
        self.actors.append(obj)
        return obj

    def dispose_actors(self):
        for obj in reversed(self.actors):
            self.editor.destroy_actor(obj)
        self.actors.clear()

    def begin_case(self):
        tier, band = self.queue.pop(0)
        self.key = f'L{tier}-{band}'
        self.side = 0
        approved = blast.candidate(tier, band)
        self.paths = [approved if self.compare_rates else blast.original(tier, band), approved]
        self.radius = {2: 1200, 3: 1600}[tier]
        field = blast.ASSETS.load_asset(f'/Game/GuLiStrike/FX/Xuntian/Belly/DA_XuntianBellyImpact{tier}')
        assert field.radius == self.radius
        self.scale = self.radius / field.visual_reference_radius
        asset = blast.ASSETS.load_asset(approved)
        names = [e.emitter_name for e in unreal.NiagaraService.list_emitters(approved) if e.is_enabled]
        self.playbacks = []
        records = []
        host_hz = 120 if self.compare_rates else CACHE_RATE
        rates = (host_hz, blast.SIMULATION_HZ[band]) if self.compare_rates else (CACHE_RATE,)
        for side, rate in enumerate(rates):
            system = unreal.SystemLibrary.duplicate_object(asset, unreal.load_object(None, '/Engine/Transient'))
            if self.compare_rates:
                system.set_editor_property('determinism', True)
                system.set_editor_property('random_seed', 4242)
            if side == 1:
                blast.set_simulation_rate(system, band)
            else:
                system.set_editor_property('fixed_tick_delta', False)
            cache = record_cache(self.world, system, self.position, self.scale, self.radius, 4242,
                                 MAX_SECONDS * host_hz, rate=host_hz)
            frames = cache.get_num_frames()
            measured = (frames - 1) / cache.get_editor_property('duration_seconds')
            assert abs(measured - rate) < .1, (self.key, side, measured, rate)
            assert set(map(str, names)) == {str(n) for n in cache.get_emitter_names() if str(n) != 'None'}
            peak = {str(name): 0 for name in names}
            last_live = 0
            for frame in range(frames):
                for name in names:
                    count = len(cache.read_position_attribute('Position', name, False, frame))
                    if count:
                        last_live = frame
                        peak[str(name)] = max(peak[str(name)], count)
            assert last_live > 5 and all(peak.values()), (self.key, side, peak)
            self.playbacks.append((system, cache, rate, last_live))
            records.append(dict(cache_rate=rate, measured_hz=measured, cache_frames=frames,
                                start_seconds=cache.get_start_seconds(), last_live_frame=last_live, emitter_peaks=peak))
        if not self.compare_rates:
            self.playbacks.append(self.playbacks[0])
        last_time = max((row['start_seconds'] if self.compare_rates else 0.) +
                        row['last_live_frame'] / row['cache_rate'] for row in records)
        self.count = math.ceil(last_time * self.frame_rate) + 1 + round(10 / FRAME_RATE * self.frame_rate)
        self.case_folder = self.folder / self.key
        self.case_folder.mkdir()
        self.distance = 10800 if band == 'Near' else 25600
        self.data['cases'][self.key] = dict(paths=self.paths, radius_cm=self.radius, area_scale=self.scale,
            seed_offset=4242, frames=self.count, views=[], pitch_degrees=-65, framed_width_cm=self.radius * 3.7,
            camera_distance_cm=self.distance, host_hz=host_hz, simulations=records, **records[0])
        self.phase = 'side'

    def begin_side(self):
        self.system, self.cache, self.cache_rate, self.last_live = self.playbacks[self.side]
        # Geometry comparisons share particle samples; cadence comparisons must simulate each side.
        if not self.compare_rates:
            reference = blast.mesh_renderers(blast.ASSETS.load_asset(self.paths[self.side]))
            renderers = blast.mesh_renderers(self.system)
            assert set(renderers) == set(reference)
            for key, renderer in renderers.items():
                slots = [s.copy() for s in reference[key].get_editor_property('Meshes')]
                renderer.set_editor_property('Meshes', slots)
                assert [s.get_editor_property('Mesh') for s in renderer.get_editor_property('Meshes')] == [
                    s.get_editor_property('Mesh') for s in slots]
        fx = self.actor(unreal.NiagaraActor, self.position)
        comp = fx.niagara_component
        comp.set_editor_property('auto_activate', False)
        comp.set_editor_property('allow_scalability', False)
        comp.set_force_solo(True)
        comp.set_asset(self.system, True)
        comp.set_variable_float('User.Area_Scale', self.scale)
        comp.set_variable_float('User.Radius', self.radius)
        comp.set_cast_shadow(False)
        comp.set_can_render_while_seeking(True)
        comp.set_preview_lod_distance(True, self.distance, 100000)
        comp.set_age_update_mode(unreal.NiagaraAgeUpdateMode.DESIRED_AGE)
        comp.set_random_seed_offset(4242)
        comp.set_sim_cache(self.cache)
        comp.set_desired_age(self.cache.get_start_seconds())
        comp.activate(True)
        comp.set_component_tick_enabled(True)
        self.comp = comp
        ground = self.actor(unreal.StaticMeshActor, self.position - V(0, 0, 11))
        floor = ground.static_mesh_component
        floor.set_static_mesh(unreal.load_asset('/Engine/BasicShapes/Cube'))
        floor.set_world_scale3d(V(350, 350, .2))
        floor.set_cast_shadow(False)
        floor.set_material(0, unreal.load_asset('/Game/Commander/Units/Tactical/Preview/Sweeper/M_ReviewFloor'))
        target = self.position + V(0, 0, self.radius * .22)
        pitch = math.radians(65)
        camera = target + V(0, -math.cos(pitch), math.sin(pitch)) * self.distance
        actor = self.actor(unreal.SceneCapture2D, camera)
        actor.set_actor_rotation(unreal.MathLibrary.find_look_at_rotation(camera, target), False)
        cap = actor.capture_component2d
        cap.set_editor_property('capture_every_frame', False)
        cap.set_editor_property('capture_on_movement', False)
        cap.set_editor_property('capture_source', unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
        cap.set_editor_property('fov_angle', math.degrees(2 * math.atan(self.radius * 3.7 / (2 * self.distance))))
        pp = cap.get_editor_property('post_process_settings')
        for name, value in [('override_auto_exposure_method', True),
                ('auto_exposure_method', unreal.AutoExposureMethod.AEM_MANUAL),
                ('override_auto_exposure_bias', True), ('auto_exposure_bias', 0.),
                ('override_auto_exposure_apply_physical_camera_exposure', True),
                ('auto_exposure_apply_physical_camera_exposure', False),
                ('override_motion_blur_amount', True), ('motion_blur_amount', 0.)]:
            pp.set_editor_property(name, value)
        cap.set_editor_property('post_process_settings', pp)
        cap.set_editor_property('primitive_render_mode', unreal.SceneCapturePrimitiveRenderMode.PRM_USE_SHOW_ONLY_LIST)
        cap.show_only_component(comp)
        cap.show_only_component(floor)
        self.target = unreal.RenderingLibrary.create_render_target2d(self.world, WIDTH, HEIGHT,
            unreal.TextureRenderTargetFormat.RTF_RGBA8, unreal.LinearColor(.12, .15, .18, 1), False, False)
        cap.set_editor_property('texture_target', self.target)
        self.cap = cap
        self.frame = 0
        self.traced = []
        self.phase = 'seek'
        self.data['stage'] = f'{self.key} side {self.side}'
        self.save()

    def sample_index(self):
        if self.compare_rates:
            seconds = self.frame / self.frame_rate - self.cache.get_start_seconds()
            return math.floor(seconds * self.cache_rate + 1e-5)
        return self.frame * self.cache_rate // self.frame_rate

    def sample_playback(self):
        check = unreal.NiagaraSimCacheFunctionLibrary
        point = check.create_niagara_sim_cache(self.world)
        params = unreal.NiagaraSimCacheCreateParameters()
        params.set_editor_property('attribute_capture_mode', unreal.NiagaraSimCacheAttributeCaptureMode.ALL)
        if not check.capture_niagara_sim_cache_immediate(point, params, self.comp, False):
            return False
        index = self.sample_index()
        for emitter in self.cache.get_emitter_names():
            expected = self.cache.read_position_attribute('Position', emitter, False, index)
            if not expected:
                continue
            actual = point.read_position_attribute('Position', emitter, False)
            if len(actual) != len(expected) or (actual[0] - expected[0]).length() > 2.:
                return False
            self.traced.append(dict(frame=self.frame, emitter=str(emitter), count=len(actual)))
            return True
        return False

    def step(self):
        if self.phase == 'case':
            if not self.queue:
                self.finish('complete')
                return
            self.begin_case()
        if self.phase == 'side':
            self.begin_side()
        if self.phase == 'seek':
            index = self.sample_index()
            visible = 0 <= index <= self.last_live
            self.comp.set_visibility(visible)
            if visible:
                self.comp.set_desired_age(self.cache.get_start_seconds() + index / self.cache_rate)
            self.retries = 0
            self.phase = 'capture'
            return
        if self.phase == 'capture':
            if self.frame in self.sample_frames and not self.sample_playback():
                self.retries += 1
                if self.retries >= 30:
                    raise RuntimeError(f'{self.key} side {self.side}: playback did not reach source frame {self.frame}')
                return
            self.cap.capture_scene()
            self.phase = 'export'
            return
        name = f'{self.side}-{self.frame:03d}.png'
        unreal.RenderingLibrary.export_render_target(self.world, self.target, str(self.case_folder), name)
        assert (self.case_folder / name).is_file(), name
        self.frame += 1
        self.phase = 'seek'
        if self.frame == self.count:
            assert len(self.traced) == 2, self.traced
            self.data['cases'][self.key]['views'].append(dict(path=self.paths[self.side],
                rendered_frames=self.frame, playback_samples=self.traced))
            self.dispose_actors()
            self.side += 1
            self.phase = 'side' if self.side == 1 else 'case'
            self.save()

    def tick(self, delta):
        if self.busy:
            return
        self.busy = True
        try:
            self.step()
        except Exception:
            self.data['error'] = traceback.format_exc()
            self.finish('failed')
        finally:
            self.busy = False

    def finish(self, status):
        global ACTIVE
        unreal.unregister_slate_post_tick_callback(self.handle)
        self.dispose_actors()
        if not list(self.editor.get_selected_level_actors()):
            self.editor.set_selected_level_actors(self.selection)
        self.data['stage'] = status
        self.save()
        ACTIVE = None


def start(compare_rates=False):
    global ACTIVE
    if ACTIVE or unreal.WidgetService.is_pie_running():
        raise RuntimeError('Start the review in an idle editor')
    ACTIVE = Review(compare_rates)
    ACTIVE.save()
    ACTIVE.handle = unreal.register_slate_post_tick_callback(ACTIVE.tick)
    return str(ACTIVE.folder)
