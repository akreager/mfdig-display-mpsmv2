from pathlib import Path
import subprocess
import tempfile
import unittest

ROOT=Path(__file__).resolve().parents[1]
class MaintenancePaintTests(unittest.TestCase):
    def test_bounded_dirty_rows(self):
        with tempfile.TemporaryDirectory(dir='/tmp/opencode') as directory:
            executable=Path(directory)/'maintenance_paint_tests'
            subprocess.run(['g++','-std=c++17','-Wall','-Wextra','-Werror',
                            '-I'+str(ROOT/'drivers/include'),
                            str(ROOT/'tests/maintenance_paint_tests.cpp'),'-o',str(executable)],check=True)
            subprocess.run([str(executable)],check=True)
if __name__=='__main__':unittest.main()
