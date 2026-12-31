"""No game resources are required for these gate and integrity tests."""
import contextlib
import io
import json
from pathlib import Path
import subprocess
import tempfile
import unittest
from unittest.mock import patch

import build_pc
import rom
from reimagined import verify


class PCBuildTests(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.home = Path(tmp.name).resolve()
        self.pc = self.home/'PC tree'
        self.src = self.pc/'Native/src'
        self.src.mkdir(parents=True)
        self.text = self.src/'example.cpp'
        self.text.write_bytes(b'int x;\r\n')
        self.blob = self.src/'test.bin'
        self.blob.write_bytes(b'\r\n\x00')
        self.dest = self.home/'new build'

    def digest(self):
        return verify.tree_hash(self.pc,['Native/src'])

    def test_count_and_revision(self):
        self.assertEqual(set(verify.EXPECTED),set(verify.SOURCES+verify.DATA))
        self.assertEqual(sum(record[0] for record in verify.EXPECTED.values()),16101)
        self.assertEqual(len(bytes.fromhex(verify.REVISION)),20)

    def test_line_endings_only_normalized_for_text(self):
        before = self.digest()
        self.text.write_bytes(b'int x;\n')
        self.assertEqual(before,self.digest())
        self.blob.write_bytes(b'\n\x00')
        self.assertNotEqual(before,self.digest())

    def test_names_and_missing_sources(self):
        with patch.dict(verify.EXPECTED,{'Native/src':self.digest()},clear=True):
            self.assertEqual(verify.verify(self.pc)['Native/src']['files'],2)
            self.blob.rename(self.src/'different.bin')
            with self.assertRaises(ValueError):
                verify.verify(self.pc)
            self.text.unlink()
            with self.assertRaises(ValueError):
                verify.verify(self.pc)

    def test_symlink_denied(self):
        try:
            (self.src/'link').symlink_to(self.blob)
        except OSError as exc:
            if getattr(exc, 'winerror', None) == 1314:
                self.skipTest('symlink privilege required on Windows')
            raise
        with self.assertRaises(ValueError):
            self.digest()

    def test_output_cannot_modify_either_repository(self):
        for dest in (self.pc/'output',build_pc.HERE/'new-build-test'):
            with self.assertRaises(ValueError):
                build_pc.check_paths(self.pc,dest)
        self.dest.mkdir()
        existing = self.dest/'keep'
        existing.write_bytes(b'untouched')
        with self.assertRaises(FileExistsError):
            build_pc.check_paths(self.pc,self.dest)
        self.assertEqual(existing.read_bytes(),b'untouched')

    def test_untrusted_input_not_executed(self):
        with patch.object(rom,'tools',return_value=({},{})), \
                patch.object(build_pc.shutil,'which',return_value='test'), \
                patch.object(build_pc,'run_stage') as stage, \
                contextlib.redirect_stderr(io.StringIO()):
            with self.assertRaises(ValueError):
                build_pc.build(self.pc,self.dest)
            stage.assert_not_called()
        self.assertFalse(self.dest.exists())

    def test_stage_failure_or_missing_sections_cannot_publish(self):
        for mode in ('error','missing'):
            target = self.dest/mode
            failure = subprocess.CalledProcessError(1,['converter']) if mode=='error' else None
            with patch.object(rom,'tools',return_value=({},{})), \
                    patch.object(build_pc.shutil,'which',return_value='test'), \
                    patch.object(verify,'verify',return_value={}), \
                    patch.object(build_pc,'run_stage',side_effect=failure), \
                    patch.object(rom,'link') as link, \
                    contextlib.redirect_stderr(io.StringIO()):
                with self.assertRaises((subprocess.CalledProcessError,ValueError)):
                    build_pc.build(self.pc,target)
                link.assert_not_called()
            state=json.loads((target/'verification.json').read_text())
            self.assertFalse(state['rom_built'])
            self.assertIn('error',state)
            self.assertFalse((target/'release').exists())

    def test_no_output_path_or_legacy_inputs_in_child_environment(self):
        with patch.dict(build_pc.os.environ,{'VER3_NATIVE':'legacy', 'TOUR_NATIVE':'other'}), \
                patch.object(subprocess,'run') as run:
            build_pc.run_stage('tracks',self.pc/'Native',self.dest)
        kwargs = run.call_args.kwargs
        self.assertEqual(kwargs['cwd'],self.dest)
        self.assertEqual(kwargs['env']['PYTHONPATH'],str(build_pc.HERE))
        for name in ('VER3_NATIVE','TOUR_NATIVE','PYTHONOPTIMIZE'):
            self.assertNotIn(name,kwargs['env'])
        with self.assertRaises(ValueError):
            build_pc.run_stage('unknown',self.pc,self.dest)
