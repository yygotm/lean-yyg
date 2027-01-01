"""Instrument an isolated copy of selector-src. Run only on Linux."""
from pathlib import Path

path = Path("kernel.hpp")
text = path.read_text()


def swap(old, new, count=1):
    global text
    assert text.count(old) == count, old
    text = text.replace(old, new)


swap("#define SCOPE_TERM_ROLE(role) ((void)0)",
     '#include "demand.hpp"\n#define SCOPE_TERM_ROLE(role) Demand::Scope use(demand,Demand::role)')
swap("{ return data_[i]; }",
     "{ if constexpr(std::is_same_v<T,Expr>) demand.read(i); return data_[i]; }", 2)
swap("source_terms = terms.size();", "source_terms = terms.size(); demand.begin();")
swap("void end_declaration(Scratch saved) {",
     "void end_declaration(Scratch saved) { demand.finish(terms.data_);")
swap("Id planned_open(Id root,std::span<const Id> values,unsigned depth) {", """
    Id planned_open(Id root,std::span<const Id> values,unsigned depth) {
        Id first=terms.size(), before=fuel;
        try {
            auto runs=plan_runs;
            Id result=planned_body(root,values,depth);
            demand.record(result,first,terms.size(),before-fuel,runs!=plan_runs);
            return result;
        } catch(...) {
            ++demand.interrupted;
            throw;
        }
    }
    Id planned_body(Id root,std::span<const Id> values,unsigned depth) {""")
for name, site in (("whnf", "WeakHead"), ("compare", "Compare"), ("check_type", "Check"),
                   ("infer_checked_term", "Checked"), ("infer", "Infer")):
    marker = "SCOPE_TERM_ROLE(Inspect);"
    decl = next(line for line in text.splitlines() if f" {name}(" in line
                and line.strip().startswith(("Id ", "bool ", "void "))
                and text.count(line + "\n        " + marker) == 1)
    old = decl + "\n        " + marker
    swap(old, old + f" Demand::Caller caller(demand,Demand::{site});")
path.write_text("#include <memory>\n#include <iostream>\n" + text)
