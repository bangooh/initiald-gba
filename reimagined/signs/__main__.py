"""Each stage consumes the previous stage's freshly computed measurements."""
from runpy import run_module
from hashlib import sha256
from pathlib import Path

for stage in ('survey', 'art', 'shape', 'rebake', 'mini', 'mapping', 'plates'):
    run_module(__package__+'.'+stage, run_name='__main__')

# The last atlas pass adds facing corrections and companion arrows to these
# two headers. Verify the unmapped originals before that step updates them.
checks = {
    'sign63/data.h': 'bb6ddda75b90e975f76bb5d0b29e58f8d6e0ecb60013f8b55cb8ad16514cd701',
    'sign63/tiny64.h': 'fd21d14f0bc49187f79ca9ad8ebd784e8a2020ad90ffc0dfe2b6c640a3f9b40f',
    'sign63/tiles.bin': 'b237c6f64efe32ef5cad18e656d223eca9a2fcdf15ea06ee8c17886c36b57f4d',
    'sign63/tiny64.bin': 'aad88029313158ad56999003c572808f2a868c68e1fd1cc6e6590944d13fe7a2',
}
for name, expected in checks.items():
    if sha256(Path(name).read_bytes()).hexdigest() != expected:
        raise ValueError(f'R69 sign conversion mismatch for {name}')
