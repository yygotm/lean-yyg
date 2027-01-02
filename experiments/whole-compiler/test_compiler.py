"""Compile and execute direct, forwarded, indirect and dynamic calls on Linux."""
from pathlib import Path
from tempfile import TemporaryDirectory
import subprocess
import sys
from whole import lower, Policy

if sys.platform != "linux":
    raise SystemExit("Linux only")
source = """target triple = "x86_64-unknown-linux-gnu"

define linkonce_odr dso_local i32 @_ZN5arena_leaf(i1 %delta, i32 %depth, i32 %depth2) {
entry:
  %off = add i32 %depth, %depth2
  %out = select i1 %delta, i32 %off, i32 %depth2
  ret i32 %out
}

define linkonce_odr dso_local i32 @_ZN5arena_step(i1 %proofs, i32 %depth, i32 %x) {
entry:
  %r = call i32 @_ZN5arena_leaf(i1 %proofs, i32 %depth, i32 %x)
  ret i32 %r
}

define i32 @run(i1 %value, i32 %x, ptr %fn) {
entry:
  %a = call i32 @_ZN5arena_step(i1 true, i32 1, i32 %x)
  %b = call i32 @_ZN5arena_step(i1 false, i32 0, i32 %a)
  %c = call i32 @_ZN5arena_step(i1 %value, i32 %x, i32 %b)
  %d = call i32 %fn(i1 false, i32 1, i32 %c)
  ret i32 %d
}

define i32 @main() {
entry:
  %y = call i32 @run(i1 true, i32 5, ptr @_ZN5arena_leaf)
  %z = call i32 @run(i1 false, i32 7, ptr @_ZN5arena_leaf)
  %p = icmp eq i32 %y, 11
  %q = icmp eq i32 %z, 8
  %both = and i1 %p, %q
  %code = select i1 %both, i32 0, i32 1
  ret i32 %code
}
"""
spec = "limit 3 1000\nspecialize i1 * true false\nspecialize i32 depth 0 1"
for bad in ["", spec + "\nunknown", spec + "\nspecialize i1 * true",
            spec.replace("limit 3", "limit 0"), spec.replace("true", "2"),
            spec.replace("depth", "%depth"), spec.replace("i32", "ptr")]:
    try:
        Policy(bad)
    except ValueError:
        continue
    raise AssertionError(bad)

ir,report = lower(source,Policy(spec))
assert len(report["versions"]) == 4 and report["calls"] == 4
assert "call i32 %fn(i1 false" in ir
assert "call i32 @_ZN5arena_step(i1 %value, i32 %x" in ir
limited,r = lower(source,Policy(spec.replace("limit 3","limit 1")))
assert len(r["versions"]) == 2
tiny,r = lower(source,Policy(spec.replace("1000","1")))
assert r["calls"] == 0
with TemporaryDirectory() as d:
    for src in [source, ir, limited, tiny]:
        prog = Path(d)/"check"
        subprocess.run(["clang","-O0","-x","ir","-","-o",prog],input=src,text=True,check=True)
        subprocess.run([prog],check=True)
print("7 invalid policies rejected; four modules assembled, linked and executed")
