from pathlib import Path
import os, tempfile, subprocess
root = Path(__file__).resolve().parent.parent
fw = root.parent/"cic-plugin-framework"/"include"
bd = root/"third_party"/"bmw-diagnostics"
src = root/"src"
tests = root/"tests"
CASES = [
    ("test.c", [src, fw], [], []),
    ("test_scan.c", [src, bd], [bd/"proto.c"], []),
    ("test_event.c", [src, fw, bd], [bd/"proto.c"], ["-pthread"]),
    ("test_service.c", [src, bd], [bd/"proto.c"], []),
    ("test_worker.c", [src, fw, bd], [bd/"proto.c"], ["-pthread"]),
    ("test_lmv84_dsc.c", [src, fw, bd], [bd/"proto.c"], ["-pthread"]),
    ("test_lmv.c", [src, bd], [bd/"proto.c"], []),
    ("test_filter.c", [src, bd], [bd/"proto.c"], ["-lws2_32"] if os.name=="nt" else []),
]
with tempfile.TemporaryDirectory() as tmp:
    exe = Path(tmp)/"test.exe"
    for name, incs, extra, flags in CASES:
        cmd = ["gcc", "-Wall", "-Wextra", "-Werror", *[f"-I{i}" for i in incs],
               tests/name, *extra, *flags, "-o", exe]
        subprocess.run(cmd, check=True)
        subprocess.run([exe], cwd=tmp, check=True)
    print("all tests passed")
