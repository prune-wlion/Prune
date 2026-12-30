"""Regenerate the no-label expression and home films after build.ps1."""
import re
from pathlib import Path
import subprocess
import tempfile

from PIL import Image
from imageio_ffmpeg import get_ffmpeg_exe

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT/'verification'/'interior7'


def run(*args):
    subprocess.run(args, cwd=ROOT, check=True)


def compile_studio(name):
    script = (ROOT/'build.ps1').read_text(encoding='utf-8-sig')
    def values(pattern):
        return re.findall(r"'([^']+)'", re.search(pattern, script).group(1))
    objects = ['build/'+unit+'.o' for unit in values(r"foreach \(\$unit in ('model',.+)\) \{")]
    exe = ROOT/'build'/(name+'.exe')
    run('g++.exe', *values(r'\$flags = @\((.*)\)'), 'tools/'+name+'.cpp', 'src/config.cpp',
        *objects, '-o', exe.relative_to(ROOT).as_posix(), *values(r'\$libs = @\((.*)\)'))
    return exe


def film(exe, name, size):
    with tempfile.TemporaryDirectory(dir=ROOT/'build') as tmp:
        raw = Path(tmp)/'frames.bgr'
        run(exe,raw.relative_to(ROOT).as_posix())
        run(get_ffmpeg_exe(),'-loglevel','error','-y','-f','rawvideo','-pixel_format','bgr24',
            '-video_size',size,'-framerate','30','-i',raw.relative_to(ROOT).as_posix(),'-vcodec','libx264','-crf','16',
            '-preset','fast','-pix_fmt','yuv420p','-movflags','+faststart',(OUT/name/(name+'.mp4')).relative_to(ROOT).as_posix())


if __name__ == '__main__':
    cache = ROOT/'build'/'face7'
    for folder in [cache,OUT/'faces',OUT/'home']:
        folder.mkdir(parents=True,exist_ok=True)
    faces = compile_studio('face_studio')
    run(faces)
    run(faces,'--small')
    for name in ('prune','zy','compact'):
        size=(900,1000) if name=='compact' else (1320,620)
        raw=(cache/(name+'.bgr')).read_bytes()
        Image.frombytes('RGB',size,raw,'raw','BGR').save(OUT/'faces'/(name+'.png'))
    film(faces,'faces','960x424')
    film(compile_studio('home_attention_studio'),'home','720x720')
