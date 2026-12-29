"""Check single-worker Hybrid diagnostics against the ordinary verified runner."""

import csv
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import zlib


def run(binary, args, directory, capture=None, success=True):
    """Use an isolated working directory for optional gprof output."""
    env = os.environ.copy()
    env.pop("XRIF_PROFILE_SAMPLE", None)
    env.pop("XRIF_PROFILE_CAPTURE", None)
    if capture:
        env["XRIF_PROFILE_CAPTURE"] = str(capture)
    result = subprocess.run([binary, *args], cwd=directory, env=env, capture_output=True, text=True)
    if not success:
        assert result.returncode and not result.stdout, result
        return
    assert result.returncode == 0, result.stderr
    return list(csv.DictReader(result.stdout.splitlines()))


def check_case(directory, profile, runner, pattern, frames):
    """Verify the accounting, including unprofitable zlib calls and sampled skips."""
    capture = directory / f"{pattern}-{frames}.bin"
    args = ["--codec", "hybrid", "--pattern", pattern, "--width", "120", "--height", "120",
            "--frames", str(frames), "--warmup", "1", "--repeat", "2"]
    expected = run(runner, args, directory)
    rows = run(profile, args, directory, capture)
    packed = capture.read_bytes()
    assert len(expected) == 2 and len(rows) == 72
    for case in expected:
        trial = [r for r in rows if r["iteration"] == case["iteration"]]
        assert len(trial) == 36
        for row in trial:
            assert row["verified"] == "1" and None not in row
            for key in ("input_fnv1a64", "frames", "difference", "payload_bytes", "codec_version"):
                assert row[key] == case[key]
        enc, dec = trial[:18], trial[18:]
        for direction, group in (("encode", enc), ("decode", dec)):
            assert all(r["direction"] == direction for r in group)
            assert [r["stage"] for r in group[-2:]] == ["assembly", "other"]
            assert sum(int(r["stored_bytes"]) for r in group[:16]) + 128 == int(case["payload_bytes"])
            for i, row in enumerate(group[:16]):
                assert int(row["plane"]) == i
                assert row["stored_bytes"] == enc[i]["stored_bytes"]
                stride = int(row["stride_bytes"])
                assert len(packed) == 16 * stride
                assert int(row["saved_bytes"]) == stride - int(row["stored_bytes"])
                times = [int(row[k]) for k in ("sampler_ns", "init_ns", "transfer_ns", "end_ns")]
                assert 0 <= sum(times) <= int(row["cpu_ns"])
                if row["stage"] != "zlib":
                    assert times[1:] == [0, 0, 0]
        if pattern == "noise-v1":
            assert any(r["stage"] == "sampled_literal" for r in enc)
        else:
            assert any(r["stage"] == "zlib" for r in dec)
            for i, row in enumerate(enc[:16]):
                if row["stage"] == "zlib":
                    stream = zlib.compressobj(6, zlib.DEFLATED, 15, 9, zlib.Z_RLE)
                    data = packed[i * stride:(i + 1) * stride]
                    assert min(stride, len(stream.compress(data) + stream.flush())) == int(row["stored_bytes"])
    run(profile, args, directory, capture, success=False)
    assert capture.read_bytes() == packed


if __name__ == "__main__":
    profile, runner = sys.argv[1:]
    with tempfile.TemporaryDirectory() as tmp:
        path = Path(tmp)
        check_case(path, profile, runner, "ramp-v1", 21)
        check_case(path, profile, runner, "noise-v1", 199)
        run(profile, ["--codec", "lz4"], path, success=False)
        run(profile, ["--codec", "hybrid", "--workers", "2"], path, success=False)
        run(profile, ["--codec", "hybrid", "--warmup", "0"], path, path / "bad", success=False)
        tiny = run(profile, ["--codec", "hybrid", "--width", "1", "--height", "1",
                             "--frames", "1", "--repeat", "1"], path)
        assert tiny[0]["stage"] == "zlib" and tiny[0]["saved_bytes"] == "0"
        assert tiny[18]["stage"] == "literal"
