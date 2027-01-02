"""Attach the new code to a fresh generated ayu-fixed source tree."""
from pathlib import Path
import sys
if sys.platform!="linux": raise SystemExit("Linux only")
def replace(file,needle,value):
    p=Path(file)
    src=p.read_text()
    if src.count(needle)!=1:raise ValueError(needle)
    p.write_text(src.replace(needle,value))

replace("kernel.hpp","#pragma once",'''#pragma once
#include <memory>
#include <linux/perf_event.h>
#include <sys/syscall.h>
#include <unistd.h>''')
replace("kernel.hpp","class Kernel {",'''#include "context.hpp"
#include "meter.hpp"
class Kernel {
    friend class ContextCore<Kernel>;
    friend struct Replay<Kernel>;
    std::shared_ptr<Replay<Kernel>> context_replay;''')
replace("kernel.hpp","        verify_declaration_body(declaration);",'''        if (!experiment_mode) verify_declaration_body(declaration);
        else {
            if (!context_replay || &context_replay->in!=this) context_replay=std::make_shared<Replay<Kernel>>(*this);
            context_replay->pair(declaration,[&]{verify_declaration_body(declaration);});
        }''')
replace("kernel.hpp","    void finish() const {",'''    void finish() const {
        if(context_replay) context_replay->report();''')
replace("main.cpp",'        if (arg == "--load-only") load_only = true;', '''        if (arg == "--context=shadow") arena::experiment_mode=1;
        else if (arg == "--context=fast") arena::experiment_mode=2;
        else if (arg == "--context=both") arena::experiment_mode=3;
        else if (arg == "--load-only") load_only = true;''')
replace("run-arena.sh",'exec "$checker" ', 'exec "$checker" --context=both ')
