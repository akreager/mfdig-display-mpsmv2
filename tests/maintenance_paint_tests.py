from pathlib import Path
import subprocess
import tempfile
import unittest
import os

ROOT=Path(__file__).resolve().parents[1]
class MaintenancePaintTests(unittest.TestCase):
    def test_bounded_dirty_rows(self):
        temporary=Path(os.environ.get('TMPDIR',str(ROOT/'.build-tmp')));temporary.mkdir(exist_ok=True)
        with tempfile.TemporaryDirectory(dir=temporary) as directory:
            executable=Path(directory)/'maintenance_paint_tests'
            subprocess.run(['g++','-std=c++17','-Wall','-Wextra','-Werror',
                            '-I'+str(ROOT/'drivers/include'),
                            str(ROOT/'tests/maintenance_paint_tests.cpp'),'-o',str(executable)],check=True)
            subprocess.run([str(executable)],check=True)
if __name__=='__main__':unittest.main()
