# SPDX-License-Identifier: GPL-3.0-only
"""Optional host-only CUDA bridge. No CUDA toolkit or Python packages on the CPU path."""
from contextlib import contextmanager
import ctypes as ct
import os
from pathlib import Path
import shutil
import subprocess
import tempfile


class _Engine:
    def __init__(self, path):
        self.lib = ct.CDLL(str(path))
        uint = ct.POINTER(ct.c_uint32)
        doubles = ct.POINTER(ct.c_double)
        self.lib.predict.argtypes = [ct.c_int, uint, doubles, doubles]
        self.lib.frontier.argtypes = [ct.c_int, ct.c_int, doubles, uint]
        self.lib.predict.restype = self.lib.frontier.restype = ct.c_char_p

    def predict(self, masks, model):
        n = len(masks)
        coeff = (ct.c_double * (5 * 32))()
        for i, row in enumerate(model):
            if row:
                coeff[32*i:32*i + len(row)] = row
        result = (ct.c_double * (5*n))()
        error = self.lib.predict(n, (ct.c_uint32 * n)(*masks), coeff, result)
        if error:
            raise RuntimeError(error.decode())
        return [result[i:i+5] for i in range(0, 5*n, 5)]

    def front(self, points):
        n, dims = len(points), len(points[0])
        rows = (ct.c_double * (n*dims))(*(x for p in points for x in p))
        result = (ct.c_uint32 * n)()
        error = self.lib.frontier(n, dims, rows, result)
        if error:
            raise RuntimeError(error.decode())
        return list(map(bool, result))


@contextmanager
def CUDA(out):
    nvcc = os.environ.get("NVCC") or shutil.which("nvcc") or "/opt/cuda/bin/nvcc"
    with tempfile.TemporaryDirectory(dir=out.resolve()) as tmp:
        lib = Path(tmp) / "engine.so"
        source = Path(__file__).with_name("engine.cu").resolve()
        process = subprocess.run([nvcc, "-arch=native", "-O2", "-std=c++17", "--fmad=false",
                                  "-shared", "-Xcompiler=-fPIC", str(source), "-o", str(lib)],
                                 env=dict(os.environ, TMPDIR=tmp), cwd=tmp, stderr=subprocess.PIPE,
                                 text=True)
        if process.returncode:
            raise RuntimeError(process.stderr.strip() or f"nvcc exited {process.returncode}")
        yield _Engine(lib)
