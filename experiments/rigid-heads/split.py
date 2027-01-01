"""Attribute WHNF self Ir to the eligible families with identical noipa clones."""
from pathlib import Path
p=Path('kernel.hpp')
s=p.read_text()
at='    Id whnf_uncached(Id id, unsigned depth, bool delta, bool hold, NormalPath* path = nullptr) {'
assert s.count(at)==1
s=s.replace(at,'''#include "head.hpp"
    Id whnf_uncached(Id id,unsigned depth,bool delta,bool hold,NormalPath* path=nullptr) {
        auto t=terms[id];
        if (t.op==Op::App) {
            auto key=classify(terms[t.c]);
            if (key==HeadKey::Local)
                return head_cost<0>(id,depth,delta,hold,path);
            if (rigid(key)){
                if (!delta) return head_cost<1>(id,depth,delta,hold,path);
                if (!hold) return head_cost<2>(id,depth,delta,hold,path);
                return head_cost<3>(id,depth,delta,hold,path);
            }
            if (!delta && key==HeadKey::Definition)
                return head_cost<4>(id,depth,delta,hold,path);
        }
        return head_cost<5>(id,depth,delta,hold,path);
    }
    template<int Family>
    __attribute__((noipa)) Id head_cost(Id id,unsigned depth,bool delta,bool hold,NormalPath* path) {''')
p.write_text(s)
