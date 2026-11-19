"""A native code hook avoids a Python callback for every guest instruction."""

import ctypes
from pathlib import Path
import subprocess

from unicorn import UC_HOOK_CODE
from unicorn.unicorn_py3.unicorn import uclib


class InstructionCounter:
    def __init__(self, uc, out_dir):
        source = Path(__file__).with_suffix(".c")
        library = Path(out_dir) / "instruction_counter.dylib"
        subprocess.run(["cc", "-O3", "-dynamiclib", str(source), "-o", str(library)],
                       check=True, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        self.library = ctypes.CDLL(str(library))
        self.value = ctypes.c_uint64()
        self.hook = ctypes.c_size_t()
        status = uclib.uc_hook_add(
            uc._uch, ctypes.byref(self.hook), UC_HOOK_CODE,
            ctypes.cast(self.library.emperor_count_instruction, ctypes.c_void_p),
            ctypes.byref(self.value), 1, 0)
        if status:
            raise RuntimeError("Unicorn instruction counter hook failed: %d" % status)
