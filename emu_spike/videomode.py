"""Display-mode selection for the original Chinese build.

Evidence (all from the supplied Emperor[CH].exe):
  * Emperor.inf is loaded verbatim at 0x10de0c8; the dword at +0x10 is the
    user's screen-mode index (the supplied file has 3).
  * 0x52b910 maps index 1/2/3 to 640x480 / 800x600 / 1920x1080 and stores
    width at 0x10de01c and height at 0x10de018.  0x52b590 carries the same
    three-way mapping inline (0x52b655/0x52b66c/0x52b67e).
  * The rest of the front end lays the menu out for the retail 1024x768
    screen: at 1920x1080 the panel is centred but the buttons are drawn at
    unoffset screen coordinates and overlap the logo.

HYPOTHESIS(native-1024x768-table): the retail intent of the mode-3 slot is
1024x768; the Chinese build rewrote only the two mode-table constants to
1920x1080 and left the layout code at 1024x768.  Rewriting those constants
in guest memory restores the retail display without touching the executable
on disk.  Verified by the 1024x768 menu frame; contradicted if the retail
table can be shown to contain a distinct 1920x1080 entry.
"""

import struct


def _u32(v):
    return struct.pack("<I", v & 0xFFFFFFFF)


# (address of the little-endian immediate, original bytes, native bytes)
MODE3_PATCHES = [
    (0x52B66D, _u32(1920), _u32(1024)),  # inline copy: width
    (0x52B672, _u32(1080), _u32(768)),   # inline copy: height
    (0x52B953, _u32(1920), _u32(1024)),  # 0x52b910 table: width
    (0x52B95D, _u32(1080), _u32(768)),   # 0x52b910 table: height
]


def force_native_1024(m):
    """Expose the retail 1024x768 mode through guest memory.

    Returns True when the patch was applied.  A different build (constants
    not found) is left untouched and the game uses its own config.
    """
    applied = 0
    for addr, old, new in MODE3_PATCHES:
        cur = bytes(m.read(addr, 4))
        if cur == new:
            applied += 1
        elif cur == old:
            m.write(addr, new)
            applied += 1
        else:
            m.log("SCREEN: unexpected bytes at 0x%08x (%s), cannot force 1024x768"
                  % (addr, cur.hex()))
            return False
    m.native_1024 = True
    m.log("SCREEN: HYPOTHESIS(native-1024x768-table) mode-3 constants -> 1024x768 "
          "(%d patches)" % applied)
    return True
