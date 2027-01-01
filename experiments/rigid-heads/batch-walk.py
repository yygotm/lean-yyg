"""Specialize only the non-iterative, immediate-memo batch substitution walk."""
from pathlib import Path
path = Path("kernel.hpp")
s = path.read_text()
at = "    Id planned_open(Id root,std::span<const Id> values,unsigned depth) {"
assert s.count(at) == 1
s = s.replace(at, """    struct BatchWalker {
        Kernel& k;
        std::span<const Id> values;
        Id visit(Id id, Id cutoff, unsigned depth) {
            auto e = k.terms[id];
            if (k.skips(e,cutoff)) return id;
            if (e.op != Op::Bound) return composite(id,cutoff,depth);
            k.step(depth,Work::BatchSubstitute);
            Id index = e.a-cutoff;
            if (index >= values.size())
                return k.make(Op::Bound,e.a-static_cast<Id>(values.size()));
            Id value = values[values.size()-1-index];
            if (cutoff == 0 || k.skips(k.terms[value],0)) return value;
            return k.lift(value,0,cutoff,depth+1);
        }
        [[gnu::noinline]] Id composite(Id id, Id cutoff, unsigned depth) {
            return k.cached_batch_open(id,cutoff,false,[&] {
                k.step(depth,Work::BatchSubstitute);
                auto e = k.terms[id];
                // GCC visits rebuild's arguments right to left. Spell out
                // that order to preserve cache collisions and term numbering.
                switch(e.op) {
                case Op::App: case Op::Pi: case Op::Lam: {
                    Id b = visit(e.b,cutoff+(e.op!=Op::App),depth+1);
                    Id a = visit(e.a,cutoff,depth+1);
                    if (a==e.a && b==e.b) return id;
                    if (e.op==Op::App) return k.make_node<true>(Op::App,a,b,0);
                    return k.make(e.op,a,b);
                }
                case Op::Let: {
                    Id c = visit(e.c,cutoff+1,depth+1);
                    Id b = visit(e.b,cutoff,depth+1);
                    Id a = visit(e.a,cutoff,depth+1);
                    return k.rebuild(id,a,b,c);
                }
                case Op::Proj:
                    return k.rebuild(id,e.a,e.b,visit(e.c,cutoff,depth+1));
                default: return id;
                }
            });
        }
    };
""" + at)
old = "            return open_batch_term(root,values,0,depth);"
assert s.count(old) == 1
s = s.replace(old, """            if (!iterative_substitution && prune_substitution && memoize_batch_open &&
                batch_open_threshold==0)
                return BatchWalker{*this,values}.visit(root,0,depth);
""" + old)
import sys
if sys.argv[1:] == ["--inline"]:
    for anchor in ("Id visit(Id id, Id cutoff, unsigned depth)",
                   "Id cached_batch_open(Id id, Id cutoff, bool fused, Reduce reduce)"):
        assert s.count(anchor)==1
        s = s.replace(anchor, "[[gnu::always_inline]] "+anchor)
    anchor = "k.cached_batch_open(id,cutoff,false,[&] {"
    assert s.count(anchor)==1
    s = s.replace(anchor, "k.cached_batch_open(id,cutoff,false,[&]() __attribute__((always_inline)) {")
elif sys.argv[1:]:
    raise SystemExit("usage: batch-walk.py [--inline]")
path.write_text(s)
