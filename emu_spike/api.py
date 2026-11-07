"""API registry.  Handlers are decorated with @api(dll, name, nargs)."""


class ApiInfo:
    __slots__ = ("fn", "nargs", "cdecl")

    def __init__(self, fn, nargs, cdecl):
        self.fn = fn
        self.nargs = nargs
        self.cdecl = cdecl


REGISTRY = {}


def norm(dll):
    d = dll.lower()
    if d.endswith(".dll"):
        d = d[:-4]
    return d


def api(dll, name, nargs, cdecl=False):
    def deco(fn):
        REGISTRY[(norm(dll), name)] = ApiInfo(fn, nargs, cdecl)
        return fn
    return deco


def lookup(dll, name):
    return REGISTRY.get((norm(dll), name))


def implemented():
    out = {}
    for (dll, name) in REGISTRY:
        out.setdefault(dll, []).append(name)
    return out
