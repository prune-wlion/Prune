"""Make the four sleep contact sheets and the 32 second live-geometry reel."""
from pathlib import Path
import subprocess
import sys

from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'verification/interior8/sleep'
RAW = ROOT / 'build/p8/sleep'
NAMES = [
    "托腮点头 侧枕绿球 仰躺望星 趴进软枕 倒栽葱 背身蜷睡 听摆催眠 缩成一团 伸懒腰 翻个身",
    "摊开小触手 托脸轻揉 偏头轻摆 梦中划水 掩脸打盹 摊成软饼 睡帽裹紧 伏垫点头 单边伸展 弯成月牙",
    "额头相抵 背靠背 一起侧睡 枕着触手 靠在怀里 牵手入梦 藏在肩下 头挨着头 绿球碰触手 顺肩滑下",
    "钻进软垫 同乘摇篮 守着小梦 并肩望星 轮流轻拍 扶住倒立 捧手打盹 月牙两端 挤进软垫 抱肩入睡",
]
NAMES = [row.split() for row in NAMES]
PAPER = '#f8f4f0'
TITLES = ['Prune   /   独自入睡', 'zy   /   独自入睡', 'Prune × zy   /   相伴入睡', 'Prune × zy   /   相伴入睡']
FONTS = {n: ImageFont.truetype('msyhbd.ttc' if n > 21 else 'msyh.ttc', n) for n in (16, 19, 21, 33)}
INK = '#482c43'
MUTED = '#816875'
ACCENT = ['#712965', '#ad495d', '#903f67', '#903f67']
WIDTH, HEIGHT = 1800, 756

def page(group):
    im = Image.new('RGB', (WIDTH, HEIGHT), PAPER)
    draw = ImageDraw.Draw(im)
    color = ACCENT[group]
    draw.text((53, 53), TITLES[group], font=FONTS[33], anchor='lm', fill=color)
    draw.text((WIDTH - 52, 55), '原生模型姿态采样     ·     ' + ('单人睡姿' if group < 2 else f'双人睡姿     {group - 1} / 2'),
              font=FONTS[21], fill=MUTED, anchor='rm')
    draw.line((52, 100, WIDTH - 52, 100), '#d9cbd3', 2)
    for i, name in enumerate(NAMES[group]):
        x, y = 180 + 360 * (i % 5), 379 + 308 * (i // 5)
        number = i + 1 + (10 if group == 3 else 0)
        draw.text((x, y), f'{number:02d}    {name}', font=FONTS[19], anchor='mm', fill=INK)
    return im

def place(im, i, source):
    w = 330 if i >= 20 else 360
    frame = source.crop((0, 20 if i >= 20 else 44, 420, 316))
    frame = frame.resize((w, int(frame.height*w / 420)), Image.Resampling.LANCZOS)
    im.paste(frame, (180 + 360 * (i % 5) - w // 2, 354 + 308 * (i % 10 // 5) - frame.height))

def gallery(program, film):
    RAW.mkdir(exist_ok=True, parents=True)
    OUT.mkdir(exist_ok=True, parents=True)
    subprocess.run([program, RAW], check=True)
    bases = [page(n) for n in range(4)]
    pair = Image.new('RGB', (WIDTH, 2*HEIGHT), PAPER)
    for group, label in enumerate(('prune', 'zy', 'both1', 'both2')):
        im = bases[group].copy()
        for i in range(group * 10, group * 10 + 10):
            with Image.open(RAW/f'{i+1}.ppm') as frame:
                place(im, i, frame)
        if group < 2:
            im.save(OUT/f'{label}.png')
        else:
            pair.paste(im, (0, HEIGHT*(group - 2)))
    pair.save(OUT/'pair.png')
    if not film:
        return
    import imageio_ffmpeg
    video = imageio_ffmpeg.write_frames(str(OUT/'sleep.mp4'), (WIDTH, HEIGHT), fps=24,
        pix_fmt_in='rgb24', pix_fmt_out='yuv420p', macro_block_size=1,
        output_params=['-threads', '3', '-preset', 'veryfast', '-crf', '15', '-movflags', '+faststart'])
    video.send(None)
    try:
        with subprocess.Popen([program, '--film'], stdout=subprocess.PIPE) as proc:
            for group, base in enumerate(bases):
                for _ in range(24*8):
                    im = base.copy()
                    for i in range(group * 10, group * 10 + 10):
                        buf = proc.stdout.read(420 * 316 * 4)
                        frame = Image.frombytes('RGB', (420, 316), buf, 'raw', 'BGRX')
                        place(im, i, frame)
                    video.send(im.tobytes())
                print('Page', group+1, flush=True)
            if proc.wait():
                raise RuntimeError('Native capture failed')
    finally:
        video.close()

if __name__ == '__main__':
    gallery(Path(sys.argv[1]).resolve(), '--film' in sys.argv)
