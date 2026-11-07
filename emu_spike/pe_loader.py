"""Minimal PE32 loader for the Emperor exe."""

import struct

import pefile


class PEImage:
    def __init__(self, path):
        self.path = path
        self.pe = pefile.PE(path, fast_load=False)
        oh = self.pe.OPTIONAL_HEADER
        self.base = oh.ImageBase
        self.entry = self.base + oh.AddressOfEntryPoint
        self.size_of_image = oh.SizeOfImage
        self.sections = []
        for s in self.pe.sections:
            self.sections.append(
                (
                    s.Name.rstrip(b"\x00").decode("latin1"),
                    self.base + s.VirtualAddress,
                    s.Misc_VirtualSize,
                    s.SizeOfRawData,
                    s.PointerToRawData,
                )
            )
        self.imports = []  # (dll_lower, name_or_ordinal_str, iat_va)
        for entry in self.pe.DIRECTORY_ENTRY_IMPORT:
            dll = entry.dll.decode("latin1").lower()
            for imp in entry.imports:
                name = imp.name.decode("latin1") if imp.name else "ORD%d" % imp.ordinal
                self.imports.append((dll, name, imp.address))

    def load_into(self, uc):
        """Map image at preferred base and copy headers+sections."""
        image = bytearray(self.size_of_image)
        hdr_size = min(self.pe.OPTIONAL_HEADER.SizeOfHeaders, len(image))
        image[:hdr_size] = self.pe.__data__[:hdr_size]
        for name, va, vsize, rawsize, rawptr in self.sections:
            off = va - self.base
            n = min(rawsize, vsize)
            if n:
                image[off:off + n] = self.pe.__data__[rawptr:rawptr + n]
        uc.mem_map(self.base, (self.size_of_image + 0xFFF) & ~0xFFF)
        uc.mem_write(self.base, bytes(image))
        return image


def read_u32(data, off):
    return struct.unpack_from("<I", data, off)[0]
