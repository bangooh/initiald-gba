"""PC compositor adapter. Write the scroll and photo layers only to temporary files."""
import os
from pathlib import Path
import subprocess
import sys


def render(native, work):
    here = Path(__file__).resolve().parent
    src, lib = native/'src', native/'vendor/lz4'
    # The compositor resolves paths relative to the supplied root.
    link_dir = work/'data'
    try:
        link_dir.symlink_to(native/'data', target_is_directory=True)
    except OSError as exc:
        if os.name == 'nt' and getattr(exc, 'winerror', None) == 1314:
            import _winapi
            _winapi.CreateJunction(str((native/'data').resolve()), str(link_dir))
        else:
            raise
    subprocess.run([os.getenv('CC','cc'),'-c',lib/'lz4.c','-o',work/'lz4.o'],check=True)
    gc = ['-Wl,-dead_strip'] if sys.platform=='darwin' else ['-Wl,--gc-sections']
    link = ['-fuse-ld=lld', '-Wl,-Xlink=/force:unresolved'] if os.name=='nt' else []
    compile_args = [os.getenv('CXX','c++'),'-std=c++20','-O0','-g0','-ffunction-sections',
            '-fdata-sections', '-I'+str(src), '-I'+str(lib)]
    common = [work/'lz4.o']
    for name in ('native_assets','native_asset_storage'):
        obj = work/(name+'.o')
        subprocess.run([*compile_args,'-c',src/(name+'.cpp'),'-o',obj],check=True)
        common.append(obj)
    for name in ('render25','final23'):
        more = [] if name=='render25' else [src/'original_ending.cpp']
        subprocess.run([*compile_args,*gc,*link,here/(name+'.cpp'),*more,*common,'-o',work/name],check=True)
        rgb = subprocess.check_output([work/name, work])
    return rgb
