"""Compile a total binder traversal to threaded bytecode or native specializations."""
import sys
from pathlib import Path

# Trusted Lean shape table. Metadata such as a projection's field index
# cannot be read as a subterm. A binder shift must match its constructor.
shapes = {"Bound":(0,{}), "App":(3,dict(a=0,b=0)), "Lam":(4,dict(a=0,b=1)),
          "Pi":(5,dict(a=0,b=1)), "Let":(6,dict(a=0,b=0,c=1)), "Proj":(7,dict(c=0))}

def parse(source):
    rules = {}
    name = None
    for i, raw in enumerate(source.splitlines(),1):
        words = raw.split("#")[0].split()
        if not words:
            continue
        match words:
            case ["rule", key] if name is None and key in shapes and key not in rules:
                name = key
                pending = shapes[name][1].copy()
                rules[key] = []
            case ["visit", field, shift] if name and field in pending and shift == str(pending[field]):
                rules[name].append((field,pending.pop(field)))
            case ["variable"] if name == "Bound":
                name = None
            case ["emit"] if name and name != "Bound" and not pending:
                name = None
            case _:
                raise ValueError(f"bad rule at line {i}: {raw}")
    if name or set(shapes) != set(rules):
        raise ValueError("unterminated or missing rule")
    return rules

def bytecode(rules):
    code = [0]  # trap for unrecognized live node
    start = [0]*16
    for tag, visits in rules.items():
        start[shapes[tag][0]] = len(code)
        for field,shift in visits:
            code.append(" abc".index(field) | shift<<2)
        code.append(8 if tag=="Bound" else 9)
    return (f'static const unsigned char entry[16]={str(start).replace("[","{").replace("]","}")};\n'
            'static const unsigned char tape[]={' + ','.join(map(str,code)) + '};\n')

def native(rules):
    lines = []
    for tag,visits in rules.items():
        if tag=="Bound":
            continue
        lines.append(f"case Op::{tag}: {{")
        for field,shift in visits:
            lines.append(f"    Id {field}=visit(e.{field},cut+{shift},depth+1);")
        args = [f if f in shapes[tag][1] else "e."+f for f in "abc"]
        if tag not in ("Proj","Let"):
            args.pop()
        lines.append("    return k.rebuild(id,"+",".join(args)+"); }")
    return "\n".join(lines)

if __name__ == "__main__":
    if sys.platform != "linux":
        raise SystemExit("Linux only")
    rules = parse(Path("open.ayu").read_text())
    Path("tape.inc").write_text(bytecode(rules))
    Path("direct.inc").write_text(native(rules))
