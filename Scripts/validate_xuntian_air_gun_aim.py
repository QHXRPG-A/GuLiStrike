"""Call start() in the active Xuntian / WingmanRange PIE trial, aiming into open sky."""
import json
import math
import traceback
from pathlib import Path

import unreal


def angle_degrees(a, b):
    cosine = a.dot(b) / (a.length() * b.length())
    return math.degrees(math.acos(max(-1.0, min(1.0, cosine))))


def start(hold_seconds=2.4, yaw_degrees=40, release_watch_seconds=8.0):
    if release_watch_seconds <= 0:
        raise ValueError('The post-release observation period must be positive.')
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()
    pawn = unreal.GameplayStatics.get_player_pawn(world, 0)
    trigger = unreal.GuLiHybridAuthoringLibrary.inspect_xuntian_battery
    if not pawn or not json.loads(trigger('status')).get('ready'):
        raise RuntimeError('Start the Xuntian flight trial before sampling.')
    input_system = next(s for s in unreal.ObjectIterator(unreal.EnhancedInputLocalPlayerSubsystem) if s.get_world() == world)
    view = next(s for s in unreal.ObjectIterator(unreal.GuLiCombatEffectPresentationSubsystem) if s.get_world() == world)
    look = pawn.get_editor_property('look_action')
    yaw_scale = math.degrees(.0024) * pawn.get_editor_property('mouse_yaw_scale')
    types = ('Xuntian.AirGuns', 'Xuntian.SingleBarrel')
    sockets = {slot: [] for slot in types}
    for index in range(1, 42):
        if index == 18:
            continue
        mesh = pawn.get_part_at(f'air_{index}').get_skeletal_visual_component()
        slot = types[1] if index <= 13 else types[0]
        sockets[slot].extend((mesh, name) for name in ('Socket_1', 'Socket_2', 'Socket_3') if mesh.does_socket_exist(name))

    def rotate(degrees):
        input_system.inject_input_vector_for_action(look, unreal.Vector(degrees / yaw_scale, 0, 0), [], [])

    def tracked_rounds():
        return {(s.effect_id.to_string(), s.start_time): s for s in view.get_effect_states() if str(s.slot_id) in sockets}

    def direction(socket):
        mesh, name = socket
        return mesh.get_socket_rotation(name).get_forward_vector()

    folder = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())) / 'TestResults/XuntianAirGuns'
    folder.mkdir(parents=True, exist_ok=True)
    output = folder / f'aim-regression-{hold_seconds:g}-{yaw_degrees:g}.json'
    result = dict(running=True, holdSeconds=hold_seconds, yawDegrees=yaw_degrees, releaseWatchSeconds=release_watch_seconds, settledShots={s: 0 for s in types},
                  maxAngularErrorDegrees=0, shotsAfterRelease=0)
    output.write_text(json.dumps(result), encoding='utf8')
    trigger('release')
    seen = set(tracked_rounds())
    before_turn = {}
    started = unreal.GameplayStatics.get_time_seconds(world)
    pressed = turned = released = None
    last_sample = -1.

    def finish():
        unreal.unregister_slate_post_tick_callback(handle)
        trigger('release')
        if turned is not None:
            rotate(-yaw_degrees)
        result['running'] = False
        output.write_text(json.dumps(result, indent=2), encoding='utf8')

    def tick(_delta):
        nonlocal pressed, turned, released, last_sample
        try:
            now = unreal.GameplayStatics.get_time_seconds(world) - started
            # Match each newly visible round against the muzzle pose in the same game frame.
            if now == last_sample:
                return
            last_sample = now
            if pressed is None and now >= .7:
                trigger('press')
                pressed = now
            if pressed is not None and turned is None and now - pressed >= hold_seconds:
                before_turn.update({slot: direction(sockets[slot][0]) for slot in types})
                rotate(yaw_degrees)
                turned = now
            if turned is not None and released is None and now - turned >= 5:
                # Shots already visible in this frame were fired before the input edge.
                seen.update(tracked_rounds())
                trigger('release')
                released = now
            rounds = tracked_rounds()
            new_ids = rounds.keys() - seen
            seen.update(new_ids)
            if turned is not None and now - turned >= 2 and released is None:
                for slot in types:
                    if angle_degrees(before_turn[slot], direction(sockets[slot][0])) < abs(yaw_degrees) * .6:
                        raise AssertionError(f'{slot} did not physically turn in the trial.')
                for key in new_ids:
                    shot = rounds[key]
                    slot = str(shot.slot_id)
                    muzzle = min(sockets[slot], key=lambda s: (s[0].get_socket_location(s[1]) - shot.launch_location).length())
                    error = angle_degrees(shot.launch_direction, direction(muzzle))
                    result['settledShots'][slot] += 1
                    result['maxAngularErrorDegrees'] = max(result['maxAngularErrorDegrees'], round(error, 3))
            if released is not None:
                result['shotsAfterRelease'] += len(new_ids)
                if now - released >= release_watch_seconds:
                    if not result['settledShots'][types[1]] or result['maxAngularErrorDegrees'] > 1 or result['shotsAfterRelease']:
                        raise AssertionError('Check settled trajectories and post-release shot counts in the result.')
                    result['passed'] = True
                    finish()
        except Exception:
            result.update(passed=False, error=traceback.format_exc())
            finish()

    handle = unreal.register_slate_post_tick_callback(tick)
    return str(output)
