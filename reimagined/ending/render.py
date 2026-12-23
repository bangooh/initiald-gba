"""PC compositor adapter. Write the scroll and photo layers only to temporary files."""
import os
from pathlib import Path
import subprocess
import sys


def render(native, work):
    here = Path(__file__).resolve().parent
    src, lib = native/'src', native/'vendor/lz4'
    # The compositor resolves paths relative to the supplied root.
    (work/'data').symlink_to(native/'data', target_is_directory=True)
    subprocess.run([os.getenv('CC','cc'),'-c',lib/'lz4.c','-o',work/'lz4.o'],check=True)
    gc = '-Wl,-dead_strip' if sys.platform=='darwin' else '-Wl,--gc-sections'
    args = [os.getenv('CXX','c++'),'-std=c++20','-O0','-g0','-ffunction-sections',
            '-fdata-sections', gc, '-I'+str(src), '-I'+str(lib)]
    common = [work/'lz4.o']
    for name in ('native_assets','native_asset_storage'):
        obj = work/(name+'.o')
        subprocess.run([*args,'-c',src/(name+'.cpp'),'-o',obj],check=True)
        common.append(obj)
    for name in ('render25','final23'):
        more = [] if name=='render25' else [src/'original_ending.cpp']
        subprocess.run([*args,here/(name+'.cpp'),*more,*common,'-o',work/name],check=True)
        rgb = subprocess.check_output([work/name, work])
    return rgb
