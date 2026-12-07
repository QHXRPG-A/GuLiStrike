"""Encode the paired UE render targets as four real-time looping review GIFs."""
import json
import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont


ROOT = Path(__file__).resolve().parents[2]
DEST = ROOT / 'ArtSource/FX/XuntianBelly_20261129'
LABELS = {'L2-Near': '二级腹炮 · 近档', 'L2-MidFar': '二级腹炮 · 中远共用档',
          'L3-Near': '三级腹炮 · 近档', 'L3-MidFar': '三级腹炮 · 中远共用档'}


def encode(folder, key, case, review, dest=DEST):
    width, height = review['size']
    count, rate = case['frames'], review['frame_rate']
    assert len(case['views']) == 2 and all(v['rendered_frames'] == count for v in case['views'])
    assert all(v['playback_samples'] for v in case['views'])
    header, gap = 36, 4
    banner = Image.new('RGB', (2 * width + gap, header), '#212831')
    draw = ImageDraw.Draw(banner)
    face = ImageFont.truetype('C:/Windows/Fonts/msyh.ttc', 19)
    labels = ('原版', '优化版')
    if review.get('comparison') == 'simulation_rate':
        labels = ('原更新频率', f"爆炸 {case['simulations'][1]['cache_rate']} Hz")
    for i, label in enumerate(labels):
        draw.text((12 + i * (width + gap), 3), f'{label}   {LABELS[key]}', font=face, fill='#f5f5f5')
    frames = []
    for i in range(count):
        canvas = Image.new('RGB', (banner.width, height + header), '#46515c')
        canvas.paste(banner, (0, 0))
        for side in (0, 1):
            with Image.open(folder / key / f'{side}-{i:03d}.png') as pane:
                assert pane.size == (width, height)
                canvas.paste(pane.convert('RGB'), (side * (width + gap), header))
        frames.append(canvas)
    # Use one palette through the flash and smoke so the encoder keeps the same color mapping.
    swatches = Image.new('RGB', (banner.width // 2, 12 * ((height + header) // 2)))
    for step in range(12):
        thumb = frames[round(step * (count-1)/11)].resize((swatches.width, swatches.height // 12), Image.Resampling.BOX)
        swatches.paste(thumb, (0, step * thumb.height))
    palette = swatches.quantize(colors=256, method=Image.Quantize.MEDIANCUT)
    indexed = [frame.quantize(palette=palette, dither=Image.Dither.FLOYDSTEINBERG) for frame in frames]
    delays = [10 * (round((i+1)*100/rate) - round(i*100/rate)) for i in range(count)]
    name = f'Xuntian-{key}.gif'
    temp = dest / (name + '.part')
    indexed[0].save(temp, format='GIF', save_all=True, append_images=indexed[1:], loop=0,
                    duration=delays, disposal=1, optimize=False)
    with Image.open(temp) as gif:
        assert gif.size == frames[0].size and gif.info.get('loop') == 0 and gif.n_frames > count // 3
        elapsed = 0
        for i in range(gif.n_frames):
            gif.seek(i)
            elapsed += gif.info['duration']
        assert elapsed == sum(delays), (elapsed, sum(delays))
        info = dict(filename=name, encoded_frames=gif.n_frames, duration_ms=elapsed, size=list(gif.size))
    temp.replace(dest / name)
    return info


def main(folder):
    review = json.loads((folder / 'review.json').read_text(encoding='utf8'))
    assert review['stage'] == 'complete' and set(review['cases']) == set(LABELS)
    rate_review = review.get('comparison') == 'simulation_rate'
    dest = DEST
    report_name = 'blast-gif-review.json'
    if rate_review:
        rates = [review['cases']['L2-' + band]['simulations'][1]['cache_rate'] for band in ('Near', 'MidFar')]
        version = f'near{rates[0]}-midfar{rates[1]}'
        dest = ROOT / 'ArtSource/FX/XuntianBelly_20261206' / version
        report_name = f'blast-simulation-rate-{version}-gif.json'
        review['preview_directory'] = dest.relative_to(ROOT).as_posix()
    dest.mkdir(parents=True, exist_ok=True)
    for key, case in review['cases'].items():
        case['gif'] = encode(folder, key, case, review, dest)
    path = ROOT / 'TestResults/XuntianBelly' / report_name
    path.write_text(json.dumps(review, ensure_ascii=False, indent=2) + '\n', encoding='utf8')
    print(json.dumps({k: c['gif'] for k, c in review['cases'].items()}))


if __name__ == '__main__':
    main(Path(sys.argv[1]))
