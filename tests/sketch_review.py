"""Build one cast, review a round at actual size, or record a title-free movie."""
from pathlib import Path
import subprocess as sp, sys, re, imageio_ffmpeg as codec
name, index=sys.argv[1:3]
cast=["plum","bean","duo"].index(name)
group=int(index)
side=sys.argv[3] if len(sys.argv)>3 else '1'
base=Path('build/sketch')
base.mkdir(parents=True,exist_ok=True)
out=Path('verification/interior5')
out.mkdir(parents=True,exist_ok=True)
exe=base/(name+('.exe' if group else '_movie.exe'))
p=Path('build.ps1').read_text(encoding='utf-8-sig')
args=lambda s:re.findall("'([^']+)'",s)
f=args(next(s for s in p.splitlines() if '$flags = @' in s))
libs=args(next(s for s in p.splitlines() if '$libs = @' in s))
sp.run(['g++.exe',*f,'-DCAST='+str(cast),'tests/sketch_render.cpp',*['build/'+s+'.o' for s in ['renderer','model','motion','octopus']],'-o',exe,*libs],check=True)
width=(280 if cast==2 else 184) if group else (572 if cast==2 else 384)
height=148 if group else 288
result=out/(name+('-'+index+'.png' if group else '.mp4'))
opts=['-vf','tile=5x10','-frames:v','1'] if group else ['-c:v','libx264','-preset','fast','-crf','16','-movflags','+faststart','-pix_fmt','yuv420p']
with sp.Popen([exe,index,side],stdout=sp.PIPE) as run:
    sp.run([codec.get_ffmpeg_exe(),'-loglevel','error','-y','-f','rawvideo','-pixel_format','bgra','-video_size',f'{width}x{height}','-framerate','30','-i','pipe:0','-an',*opts,str(result)],stdin=run.stdout,check=True)
    assert not run.wait()
print(result)
