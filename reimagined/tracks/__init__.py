"""Convert the PC checkout's Native course geometry and artwork into R75 banks."""
from pathlib import Path



def build(native: Path, output: Path):
    """Generate paths first. Terrain and skyline both depend on their metre tables."""
    from . import actors, landscape, road, routes, sky
    from .. import signs
    info = routes.build(native, output)
    landscape.save(output, road.generate(native))
    sky.build(native, output, info)
    landscape.build(native, output, info)
    signs.build(native, output)
    actors.build(native, output)
    return info
