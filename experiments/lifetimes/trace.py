"""Instrument an isolated wide build. No changes to the scored executable."""
from pathlib import Path
import sys
if sys.platform!="linux":
    raise SystemExit("Linux only")
src,dst=map(Path,sys.argv[1:])
dst.mkdir()
for path in [*src.glob("*.hpp"),src/"main.cpp",src/"run-arena.sh"]:
    (dst/path.name).write_bytes(path.read_bytes())
def change(marker,new):
    global code
    if code.count(marker)!=1:
        raise ValueError(marker)
    code=code.replace(marker,new)
def annotate(fragment,field,value):
    start=code.index(fragment)
    end=code.index("{",start)
    prefix=code[start:end+1]
    change(prefix,prefix+f"\n        TracedTerms::Set record_{field}(terms.{field},TracedTerms::{value});")
code=(dst/"kernel.hpp").read_text()
change("class Kernel {",Path(__file__).with_name("trace.inc").read_text()+"\nclass Kernel {")
change("    DualArena<Expr,1u<<28,1u<<26> terms;","    TracedTerms terms;")
change("        source_terms = terms.size();","""        if (!scope_memo.empty()) std::abort();
        terms.begin(epoch);
        source_terms = terms.size();""")
change("        terms.resize(saved.terms);","""        terms.finish(saved.terms);
        terms.resize(saved.terms);""")
change("            end_declaration(saved);\n            throw;","""            ++terms.unwinds;
            end_declaration(saved);
            throw;""")
change("        if (slot.epoch==epoch && slot.pair==pair) {","""        if (slot.epoch==epoch && slot.pair==pair) {
            ++terms.hits;
            if (slot.term>=terms.size() && slot.term<terms.bottom) std::abort();
            const auto& stored=static_cast<const TracedTerms::Base&>(terms)[slot.term];
            if (stored.op!=Op::App || stored.a!=a || stored.b!=b) std::abort();
            terms.touch(slot.term,TracedTerms::Intern);""")
change("                    ++reused_temporary;","""                    terms.touch(slot->term,TracedTerms::Intern);
                    ++reused_temporary;""")
change("    Id rebuild(Id id, Id a, Id b = 0, Id c = 0) {","""    Id rebuild(Id id, Id a, Id b = 0, Id c = 0) {
        TracedTerms::Set is_rebuild(terms.rebuilt,1);""")
change('        std::cerr<<"groups="','        terms.report();\n        std::cerr<<"groups="')
for name,op in (("open","Open"),("execute_plan","Plan"),("instantiate","Universe"),
                ("lift","Lift"),("close","Close")):
    annotate("    Id "+name+"(","op",op)
for name,context in (("bool compare","Conversion"),("Id whnf","Reduction"),
                     ("Id one_turn","Reduction"),("Id infer","Inference"),
                     ("Id infer_checked_term","Inference"),("void check_type","Checking")):
    annotate("    "+name+"(","context",context)
change("record_context(terms.context,TracedTerms::Conversion);","""record_context(terms.context,TracedTerms::Conversion);
        terms.touch(a,TracedTerms::Compare); terms.touch(b,TracedTerms::Compare);""")
(dst/"kernel.hpp").write_text(code)
code=(dst/"inductive.hpp").read_text()
for name,op in (("open_many","Batch"),("specialize_and_open","Fused")):
    annotate("inline Id Kernel::"+name+"(","op",op)
change("        env.rollback(declarations);","        ++terms.restarts;\n        env.rollback(declarations);")
(dst/"inductive.hpp").write_text(code)
