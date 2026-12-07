"""Paired foreground Xuntian HUD measurements (Win64). Default runs require uncapped FPS."""
import csv
import ctypes
from ctypes import wintypes
import json
import os
from pathlib import Path
import time
import traceback

import unreal


ACTIVE = None
ROOT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
MAP = '/Game/Maps/LVL_CommanderMassPrototype'
HEAD = ('frame', 'start_s', 'game_ms', 'render_ms', 'gpu_ms', 'fields', 'bursts', 'warnings', 'foreground')
WARM_SECONDS = 10.
SAMPLE_SECONDS = 30.
OLD = {2: 'NS_Explosion_04', 3: 'NS_Explosion_07'}
V = unreal.Vector


def inspect(action='none'):
    return json.loads(unreal.GuLiHybridAuthoringLibrary.inspect_xuntian_battery(action))


def surface_z(world, ship, at):
    hit = unreal.SystemLibrary.line_trace_single(world, at + V(0, 0, 5000), at - V(0, 0, 300000),
        unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, True, [ship, *ship.get_attached_actors()], unreal.DrawDebugTrace.NONE)
    if not hit or not isinstance(hit.to_tuple()[9], unreal.LandscapeProxy):
        raise RuntimeError(f'No landscape under {at}')
    return hit.to_tuple()[5].z


def foreground_window():
    api = ctypes.WinDLL('user32')
    api.GetForegroundWindow.restype = wintypes.HWND
    hwnd = api.GetForegroundWindow()
    pid = wintypes.DWORD()
    api.GetWindowThreadProcessId(hwnd, ctypes.byref(pid))
    title = ctypes.create_unicode_buffer(256)
    api.GetWindowTextW(hwnd, title, len(title))
    if pid.value != os.getpid() or not any(s in title.value.lower() for s in ('preview', '预览', 'netmode')):
        raise RuntimeError('The PIE game window must be in the foreground')
    return api, hwnd


class Capture:
    def __init__(self, label, repeats, tiers, expected_frame_limit=0):
        self.editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
        self.world = self.editor.get_game_world()
        assert self.world and self.world.get_outermost().get_name().endswith('_'+MAP.rsplit('/',1)[1])
        self.ship = unreal.GameplayStatics.get_player_pawn(self.world, 0)
        self.pc = unreal.GameplayStatics.get_player_controller(self.world, 0)
        self.visual, self.runtime, self.warnings = [next(s for s in unreal.ObjectIterator(cls) if s.get_world() == self.world)
            for cls in (unreal.GuLiCombatEffectPresentationSubsystem, unreal.GuLiCombatEffectRuntimeSubsystem,
                        unreal.GuLiGroundWarningSubsystem)]
        self.win, self.hwnd = foreground_window()
        self.clock = ctypes.c_double.in_dll(ctypes.WinDLL('UnrealEditor-Core.dll'), '?CurrentTime@FApp@@0U?$atomic@N@std@@A')
        frequency = ctypes.c_int64()
        assert ctypes.windll.kernel32.QueryPerformanceFrequency(ctypes.byref(frequency))
        self.ms = 1000. / frequency.value
        self.timers = [ctypes.c_uint32.in_dll(ctypes.WinDLL('UnrealEditor-'+module+'.dll'), '?'+counter+'@@3IA')
            for module, counter in [('RenderCore', 'GGameThreadTime'), ('RenderCore', 'GRenderThreadTime'), ('RHI', 'GGPUFrameTime')]]
        self.queue = [(tier, repeat) for tier in tiers for repeat in range(1, repeats+1)]
        self.folder = ROOT / 'TestResults/XuntianBelly/105m' / (time.strftime('%Y%m%d-%H%M%S-') + label)
        self.folder.mkdir(parents=True, exist_ok=False)
        self.label = label
        keys = ['t.MaxFPS','r.VSync','r.ScreenPercentage','r.DynamicRes.OperationMode','fx.Niagara.QualityLevel',
                'sg.EffectsQuality','sg.ShadowQuality','sg.PostProcessQuality','sg.AntiAliasingQuality',
                'sg.GlobalIlluminationQuality','sg.ReflectionQuality','sg.ViewDistanceQuality','sg.TextureQuality']
        cvars = {k: unreal.SystemLibrary.get_console_variable_float_value(k) for k in keys}
        assert cvars['t.MaxFPS'] == expected_frame_limit and cvars['r.VSync'] == cvars['r.DynamicRes.OperationMode'] == 0, cvars
        self.report = dict(label=label, map=MAP, viewport=list(self.pc.get_viewport_size()), cvars=cvars,
            warm_seconds=WARM_SECONDS, measure_seconds=SAMPLE_SECONDS, phases=[], complete=False)
        self.stage = 'prepare'
        self.last = -1
        self.busy = False
        inspect('release')
        p = self.ship.get_actor_location()
        self.ship.set_actor_location(V(p.x, p.y, surface_z(self.world, self.ship, p) + 10500), False, True)
        inspect('ground')
        self.deadline = time.monotonic() + 20
        self.stamp()

    def stamp(self):
        self.report['stage'] = self.stage
        self.report['current'] = self.queue[0] if self.queue else None
        p = self.folder / 'status.tmp'
        p.write_text(json.dumps(self.report, indent=2), encoding='utf8')
        p.replace(self.folder / 'status.json')

    def setup(self, tier):
        s = inspect()
        if time.monotonic() >= self.deadline:
            raise RuntimeError(f'Could not ready tier {tier} for ground fire: {s}')
        if s['tier'] < tier and not s['modal']:
            inspect('open')
            return
        if s['tier'] < tier and s['modal']:
            inspect('confirm')
            return
        assert s['tier'] == tier, s['tier']
        if not s['terrain_aim'] or s['coverage'] < (2 if tier == 2 else 5):
            inspect('ground')
            return
        p = self.ship.get_actor_location()
        self.agl = (p.z - surface_z(self.world, self.ship, p)) / 100.
        assert abs(self.agl-105) < .05 and all(s['tiers_resident']) and s['pending_compiles'] == 0
        self.stage = 'idle_warm'
        self.since = self.clock.value
        self.stamp()

    def witness(self, tier):
        name = OLD[tier] if self.label == 'original' else f'NS_XuntianBellyL{tier}_Near'
        s = inspect()
        observed = []
        camera = self.pc.player_camera_manager.get_camera_location()
        p = self.ship.get_actor_location()
        for comp in unreal.ObjectIterator(unreal.NiagaraComponent):
            if comp.get_world() != self.world or not comp.is_active():
                continue
            sys = comp.get_asset()
            if sys and sys.get_name() == name:
                location = comp.get_world_location()
                radius = comp.get_variable_float('User.Radius')[0]
                d = camera - location
                bounds_m = sum(max(abs(axis)-radius, 0.)**2 for axis in d.to_tuple())**.5/100.
                fixed_step = sys.get_editor_property('fixed_tick_delta_time') if sys.get_editor_property('fixed_tick_delta') else None
                observed.append(dict(path=sys.get_path_name(), height_to_hit_m=(p.z-location.z)/100.,
                    camera_to_bounds_m=bounds_m, radius_cm=radius, simulation_step_s=fixed_step))
        ids = {e['field'] for e in s['effects']}
        assert ids == {f'XuntianBellyL{tier}'} and observed and all(
            abs(x['height_to_hit_m']-105)<.1 and x['radius_cm']==(1200 if tier==2 else 1600) for x in observed), (ids,observed)
        return dict(agl_m=self.agl, ship=p.to_tuple(), camera=camera.to_tuple(), aim=s['aim'],
            sockets=s['sockets'], coverage=s['coverage'], asset=observed[0], matched_components=len(observed))

    def sample(self, frame):
        return (frame, self.clock.value, *(round(v.value*self.ms, 4) for v in self.timers),
            self.runtime.get_counters().fields_created, self.visual.get_counters().bursts_played,
            self.warnings.get_active_warning_count(), int(self.win.GetForegroundWindow()==self.hwnd))

    def begin_window(self, stage, frame):
        self.stage = stage
        self.stamp()
        self.rows = [self.sample(frame)]
        self.since = self.rows[0][1]

    def end_window(self, tier, repeat):
        rows = self.rows
        name = f'L{tier}-{repeat}-{self.stage}.csv'
        with (self.folder / name).open('w', newline='', encoding='utf8') as f:
            wr = csv.writer(f)
            wr.writerow(HEAD)
            wr.writerows(rows)
        fields, bursts = (rows[-1][i]-rows[0][i] for i in (5,6))
        rec = dict(file=name, tier=tier, repeat=repeat, phase=self.stage, frames=len(rows)-1,
            seconds=rows[-1][1]-rows[0][1], skipped_engine_frames=rows[-1][0]-rows[0][0]+1-len(rows),
            background_frames=sum(1-r[-1] for r in rows), fields=fields, bursts=bursts,
            warnings_start=rows[0][7], warnings_end=rows[-1][7])
        self.report['phases'].append(rec)
        assert rec['skipped_engine_frames'] == rec['background_frames'] == 0, rec
        if self.stage == 'idle':
            assert fields == bursts == rec['warnings_start'] == rec['warnings_end'] == 0, rec
            inspect('press')
            self.stage = 'fire_warm'
            self.checked = False
        else:
            rec['witness'] = self.observation
            assert fields > 0 and abs(fields-bursts) <= 2, rec
            inspect('release')
            self.queue.pop(0)
            self.stage = 'prepare'
            self.deadline = time.monotonic() + 20
        self.since = self.clock.value
        self.stamp()

    def tick(self, delta):
        if self.busy:
            return
        self.busy = True
        try:
            frame = unreal.SystemLibrary.get_frame_count()
            if self.last == frame:
                return
            self.last = frame
            if not self.queue:
                self.finish()
                return
            tier, repeat = self.queue[0]
            if self.stage == 'prepare':
                self.setup(tier)
                return
            dt = self.clock.value - self.since
            if self.stage == 'idle_warm' and dt >= WARM_SECONDS:
                self.begin_window('idle', frame)
            elif self.stage == 'fire_warm':
                if not self.checked and dt >= 6:
                    self.observation = self.witness(tier)
                    self.checked = True
                if dt >= WARM_SECONDS:
                    self.begin_window('fire', frame)
            elif self.stage in ('idle','fire'):
                self.rows.append(self.sample(frame))
                if dt >= SAMPLE_SECONDS:
                    self.end_window(tier, repeat)
        except Exception:
            self.finish(traceback.format_exc())
        finally:
            self.busy = False

    def finish(self, error=None):
        global ACTIVE
        unreal.unregister_slate_post_tick_callback(self.handle)
        if unreal.WidgetService.is_pie_running():
            inspect('release')
        self.report['complete'] = error is None
        self.report['error'] = error
        self.stage = 'failed' if error else 'complete'
        self.stamp()
        ACTIVE = None


def start(label, repeats=3, tiers=(2,3), expected_frame_limit=0):
    global ACTIVE
    assert ACTIVE is None and unreal.WidgetService.is_pie_running()
    ACTIVE = Capture(label, repeats, tiers, expected_frame_limit)
    ACTIVE.handle = unreal.register_slate_post_tick_callback(ACTIVE.tick)
    return str(ACTIVE.folder)
