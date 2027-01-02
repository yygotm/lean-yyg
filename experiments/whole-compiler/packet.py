"""Instrument a fresh ayu-fixed source copy with the argument-program backend."""
from pathlib import Path
import sys
if sys.platform != "linux":
    raise SystemExit("Linux only")

source, output = map(Path,sys.argv[1:])
output.mkdir()
for f in [*source.glob("*.hpp"),source/"main.cpp",source/"run-arena.sh"]:
    (output/f.name).write_bytes(f.read_bytes())
path = output/"kernel.hpp"
text = path.read_text()
def insert(marker, before):
    global text
    if text.count(marker)!=1:
        raise ValueError(marker)
    text = text.replace(marker,before+marker)
insert("    Id infer_application_telescope(Id id, unsigned depth) {",
       Path(__file__).with_name("packet.inc").read_text()+"\n")
insert("        for (size_t i = count; i > 0; --i) {\n            auto binder = terms[cursor_type];",
       """        if (!delayed && fn.op == Op::Const && testing_body && durable(cursor_type)
                && !iterative_substitution && !in_deferred_body && !spine_expired
                && batch_binders && batch_checked_application) {
            Id r = run_packet(cursor_type, count, spine, arguments, applied, materialize, depth);
            if (r != missing) return r;
        }
""")
insert('        std::cerr<<"groups="',r'''        std::cerr<<"packets="<<programs<<" executions="<<executions<<" built="<<direct<<" generic="<<general<<"\n";
''')
path.write_text(text)
