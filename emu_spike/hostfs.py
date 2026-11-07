"""Windows-path -> host-path mapping, read-only data root, writes redirected."""

import os
import struct


def win_bytes(s):
    """Guest path string (latin-1 decoded) -> original bytes."""
    return s.encode("latin1", "replace")


def decode_win(s):
    """Decode a guest ANSI path string.

    HYPOTHESIS(cnt-ansi-cp936): the Chinese retail build uses code page 936
    (the ACP of a zh-CN executable) for file names; verified by the save list
    round-tripping a Chinese file name into a successful open.
    """
    if not s or all(ord(c) < 0x80 for c in s):
        return s
    try:
        return win_bytes(s).decode("cp936")
    except (UnicodeDecodeError, UnicodeEncodeError):
        return s


def encode_win(name):
    """Host file name -> guest ANSI bytes (cp936 for the Chinese build)."""
    try:
        return name.encode("cp936")
    except UnicodeEncodeError:
        return name.encode("latin1", "replace")


def split_win_path(path):
    p = decode_win(path).replace("/", "\\")
    if len(p) >= 2 and p[1] == ":":
        p = p[2:]
    parts = [x for x in p.split("\\") if x not in ("", ".")]
    return parts


def _find_ci(root, name):
    try:
        entries = os.listdir(root)
    except OSError:
        return None
    low = name.lower()
    for e in entries:
        if e.lower() == low:
            return e
    return None


def resolve_ci(root, parts):
    cur = root
    for part in parts:
        if part == "..":
            return None
        real = _find_ci(cur, part)
        if real is None:
            return None
        cur = os.path.join(cur, real)
    return cur


def resolve_read(m, winpath):
    parts = split_win_path(winpath)
    if not parts:
        return None
    # Try suffixes so absolute paths such as C:\Games\Emperor\DATA\x work.
    for i in range(len(parts)):
        cand = resolve_ci(m.data_root, parts[i:])
        if cand and os.path.exists(cand):
            return cand
    return None


def resolve_write(m, winpath):
    parts = split_win_path(winpath)
    if not parts:
        parts = ["unnamed"]
    # Keep the last few components, sanitised.
    parts = [p.replace(":", "_") for p in parts[-8:]]
    base = os.path.join(m.out_dir, "fs")
    path = os.path.join(base, *parts)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    return path


def is_write_access(access):
    return bool(access & (0x40000000 | 0x00000002 | 0x00000004 | 0x10000000))


def filetime_now(epoch=None, ms=0):
    """Windows FILETIME now.  `epoch`+`ms` gives a deterministic clock."""
    import time
    secs = (time.time() if epoch is None else epoch + ms / 1000.0)
    return int((secs + 11644473600) * 10000000)


def systemtime_to_filetime(st):
    import calendar
    import datetime
    try:
        dt = datetime.datetime(st[0], st[1], st[3], st[4], st[5], st[6], st[7] * 1000,
                               tzinfo=datetime.timezone.utc)
        secs = calendar.timegm(dt.utctimetuple())
        return (secs + 11644473600) * 10000000 + dt.microsecond * 10
    except Exception:
        return 0


def filetime_to_systemtime(ft):
    import datetime
    try:
        secs = ft // 10000000 - 11644473600
        dt = datetime.datetime.fromtimestamp(secs, datetime.timezone.utc)
        return (dt.year, dt.month, dt.weekday(), dt.day, dt.hour, dt.minute,
                dt.second, dt.microsecond // 1000)
    except Exception:
        return (1970, 1, 4, 1, 0, 0, 0, 0)


def write_systemtime(m, addr, st):
    m.write(addr, struct.pack("<8H", *[x & 0xFFFF for x in st]))
