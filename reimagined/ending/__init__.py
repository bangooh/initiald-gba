"""Build coaching, rival dialogue and both credit sequences without a transcript."""
from pathlib import Path
import tempfile

from story.convert import badges
from . import advice, dialog, replies, roll, render


def build(native, output):
    for name in ('advice24','select28','scene22','scene23','credits25','rival'):
        (output/name).mkdir(parents=True,exist_ok=True)
    (output/'rival/badges.h').write_bytes(badges(output))
    advice.build(native,output)
    dialog.build(native,output)
    with tempfile.TemporaryDirectory() as tmp:
        work = Path(tmp)
        rgb = render.render(native,work)
        replies.build(native,output,rgb)
        roll.pack(work,output/'credits25/data25.h')
