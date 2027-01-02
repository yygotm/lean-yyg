"""Force all direct application lookups to the same slot in a test build."""
from pathlib import Path
import sys

if sys.platform!="linux":
    raise SystemExit("Linux only")
source,output=map(Path,sys.argv[1:])
output.mkdir()
for f in [*source.glob("*.hpp"),source/"main.cpp",source/"run-arena.sh"]:
    (output/f.name).write_bytes(f.read_bytes())
path=output/"kernel.hpp"
text=path.read_text()

def replace(a,b):
    global text
    if text.count(a)!=1:
        raise ValueError(a)
    text=text.replace(a,b)

replace("std::vector<AppKey>(1u<<20)","std::vector<AppKey>(1)")
replace("auto& slot=app_keys[(pair*0x9e3779b97f4a7c15ULL)>>44];","""auto& slot=app_keys[0];
        if (slot.epoch && slot.epoch!=epoch) ++other_epoch;
        if (slot.epoch==epoch && slot.pair!=pair) ++same_slot;""")
replace("    Id keyed_application(Id a,Id b) {","""    uint64_t same_slot=0,other_epoch=0,same_key=0;
    Id keyed_application(Id a,Id b) {""")
replace("if (slot.epoch==epoch && slot.pair==pair) {","""if (slot.epoch==epoch && slot.pair==pair) {
            ++same_key;
            const auto& stored=terms[slot.term];
            if (stored.op!=Op::App || stored.a!=a || stored.b!=b ||
                stored.c!=(terms[a].op==Op::App ? terms[a].c : a)) std::abort();""")
replace('        std::cerr<<"groups="',r'''        std::cerr<<"same_slot="<<same_slot<<" other_epoch="<<other_epoch<<" same_key="<<same_key<<"\n";
        std::cerr<<"groups="''')
path.write_text(text)
