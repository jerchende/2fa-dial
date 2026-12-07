"""Minimal S-expression reader/writer for KiCad files (Python 3.9 compatible)."""


class Q(str):
    """A quoted string token."""


def parse(text):
    pos = 0
    n = len(text)
    stack = [[]]
    while pos < n:
        c = text[pos]
        if c in " \t\r\n":
            pos += 1
        elif c == "(":
            stack.append([])
            pos += 1
        elif c == ")":
            done = stack.pop()
            stack[-1].append(done)
            pos += 1
        elif c == '"':
            pos += 1
            out = []
            while text[pos] != '"':
                if text[pos] == "\\":
                    pos += 1
                    esc = text[pos]
                    out.append({"n": "\n", "t": "\t", "r": "\r"}.get(esc, esc))
                else:
                    out.append(text[pos])
                pos += 1
            pos += 1
            stack[-1].append(Q("".join(out)))
        else:
            start = pos
            while pos < n and text[pos] not in " \t\r\n()":
                pos += 1
            stack[-1].append(text[start:pos])
    return stack[0][0]


def _atom(a):
    if isinstance(a, Q):
        return '"' + a.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n") + '"'
    if isinstance(a, float):
        s = ("%.6f" % a).rstrip("0").rstrip(".")
        return "0" if s in ("-0", "") else s
    return str(a)


def dump(node, indent=0):
    if not isinstance(node, list):
        return _atom(node)
    flat = "(" + " ".join(dump(c) for c in node) + ")"
    if len(flat) <= 100 and not any(isinstance(c, list) and any(isinstance(g, list) for g in c) for c in node):
        return flat
    pad = "\t" * (indent + 1)
    head = [c for c in node if not isinstance(c, list)]
    lines = ["(" + " ".join(_atom(h) for h in head)]
    for c in node:
        if isinstance(c, list):
            lines.append(pad + dump(c, indent + 1))
    return "\n".join(lines) + "\n" + "\t" * indent + ")"


def find(node, name):
    return [c for c in node if isinstance(c, list) and c and c[0] == name]


def first(node, name):
    r = find(node, name)
    return r[0] if r else None
