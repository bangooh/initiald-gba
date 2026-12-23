"""Release each phase's mesh buffers before opening the next set of scene banks."""
import subprocess
import sys

for stage in ('base', 'scan', 'map', 'classify', 'crown', 'family',
              'survey', 'extract', 'context', 'road', 'owners', 'people',
              'supp', 'facing', 'decide', 'stacks', 'panels', 'install'):
    print('Course sprites:', stage, flush=True)
    subprocess.run([sys.executable, '-B', '-m', __package__+'.'+stage], check=True)
