"""Verify that the external benchmark refuses stale, corrupt and oversized results."""

import sys
from pathlib import Path
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import external


class ExternalTest(unittest.TestCase):
    def test_limit(self):
        with self.assertRaises(ValueError):
            external.commands("astronomy", None, None, None, (2048, 2048), None, None)

    def test_verify(self):
        with tempfile.TemporaryDirectory() as directory:
            raw = Path(directory) / "input.raw"
            raw.write_bytes(b"ab" * 100)
            decoded = raw.with_name("decoded.raw")
            decoded.write_bytes(raw.read_bytes())

            def run(args, **kwargs):
                if args[1] == "cmp":
                    args[3].write_bytes(b"xyz")
                elif output:
                    args[3].write_bytes(output)

            with patch("external.subprocess.run", run):
                for output, error in [(None, FileNotFoundError), (b"wrong", ValueError)]:
                    with self.assertRaises(error):
                        external.trial("astronomy", raw, raw.read_bytes(), (10, 10), None, None)
                output = raw.read_bytes()
                self.assertEqual(external.trial("astronomy", raw, output, (10, 10), None, None)[0], 3)


if __name__ == "__main__":
    unittest.main()
