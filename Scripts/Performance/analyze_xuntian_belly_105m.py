"""Measure both the busiest and the slowest one-second windows of each real firing run."""
import bisect
import csv
import json
from pathlib import Path
import statistics
import sys


class Series:
    def __init__(self, file):
        with file.open(encoding='utf8', newline='') as stream:
            rows = list(csv.DictReader(stream))
        origin = float(rows[0]['start_s'])
        self.times = [float(r['start_s'])-origin for r in rows]
        self.bursts = [int(r['bursts']) for r in rows]
        self.cpu = [float(r['game_ms']) for r in rows]
        self.gpu = [float(r['gpu_ms']) for r in rows]
        self.render = [float(r['render_ms']) for r in rows]
        first = int(rows[0]['frame'])
        assert all(int(r['frame'])==first+i and int(r['foreground']) for i,r in enumerate(rows))
        assert all(a<b for a,b in zip(self.times,self.times[1:])) and self.times[-1] >= 30

    def frame_position(self, time):
        i = bisect.bisect_right(self.times, time)-1
        if i+1 == len(self.times):
            return float(i)
        return i+(time-self.times[i])/(self.times[i+1]-self.times[i])

    def window(self, start):
        end = start+1
        first = bisect.bisect_right(self.times, start)-1
        last = bisect.bisect_right(self.times, end)-1
        fps = self.frame_position(end)-self.frame_position(start)
        return (fps, self.bursts[last]-self.bursts[first], start, first+1, last+1)

    def windows(self):
        # Interpolated frame count is piecewise linear. Its extrema occur at a frame boundary
        # or one second before a boundary. At an impact boundary also evaluate its left limit.
        limit = self.times[-1]-1.
        starts = {0., limit}
        for t in self.times:
            for boundary in (t, t-1.):
                if 0 < boundary < limit:
                    starts.add(boundary)
                    starts.add(max(0., boundary-1e-8))
        return [self.window(t) for t in sorted(starts)]

    def describe(self, window):
        fps, bursts, start, lo, hi = window
        mean = statistics.fmean
        return dict(start_s=round(start,4),fps=round(fps,3),bursts=bursts,
                    game_ms=round(mean(self.cpu[lo:hi]),3),render_ms=round(mean(self.render[lo:hi]),3),
                    gpu_ms=round(mean(self.gpu[lo:hi]),3))


def summarize(directory, partial=False):
    meta = json.loads((directory/'status.json').read_text(encoding='utf8'))
    if not partial and not meta['complete']:
        raise RuntimeError(f'Incomplete recording: {meta["stage"]}, {meta.get("error")}')
    pairs = {}
    for phase in meta['phases']:
        pairs.setdefault((phase['tier'],phase['repeat']),{})[phase['phase']]=phase
    results = []
    for (tier,repeat), pair in sorted(pairs.items()):
        if set(pair)!= {'idle','fire'}:
            if partial: continue
            raise ValueError((tier,repeat,pair.keys()))
        idle = Series(directory/pair['idle']['file'])
        fire = Series(directory/pair['fire']['file'])
        stable = statistics.median(idle.window(s)[0] for s in range(30))
        quiet_worst = min(idle.windows())
        windows = fire.windows()
        busiest = min(windows, key=lambda w:(-w[1],w[0],w[2]))
        worst = min(windows, key=lambda w:(w[0],-w[1],w[2]))
        rec = pair['fire']
        results.append(dict(tier=tier, repeat=repeat, idle_fps=round(stable,3),
            idle_worst=idle.describe(quiet_worst), idle_game_ms=round(statistics.fmean(idle.cpu),3),
            idle_gpu_ms=round(statistics.fmean(idle.gpu),3), busiest=fire.describe(busiest),
            busiest_drop_fps=round(stable-busiest[0],3), worst=fire.describe(worst),
            worst_drop_fps=round(stable-worst[0],3), fire_passed=stable-worst[0]<=5,
            displayed_bursts=rec['bursts'], impact_fields=rec['fields'],
            launches_from_impact_and_inflight=rec['fields']+rec['warnings_end']-rec['warnings_start'],
            witness=rec['witness']))
    settings = dict(meta['cvars'])
    # Early captures queried an unregistered CVar. Its returned zero has no quality-level meaning.
    settings.pop('r.Niagara.QualityLevel', None)
    return dict(label=meta['label'], viewport=meta['viewport'], settings=settings,
        metric='30 s idle median of nonoverlapping 1 s FPS; firing windows slide continuously for 1 s. '
               'Busiest = most presented bursts, with lowest FPS breaking ties. Worst = minimum FPS over all windows.',
        rounds=results)


if __name__ == '__main__':
    directory = Path(sys.argv[1])
    result = summarize(directory,'--partial' in sys.argv)
    if '--partial' not in sys.argv:
        (directory/'summary.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf8')
    for r in result['rounds']:
        print(f"L{r['tier']} R{r['repeat']} idle {r['idle_fps']:.2f}  "
              f"busiest {r['busiest']['bursts']} impacts, {r['busiest']['fps']:.2f} FPS, drop {r['busiest_drop_fps']:.2f}  "
              f"worst {r['worst']['fps']:.2f} FPS, drop {r['worst_drop_fps']:.2f}")
