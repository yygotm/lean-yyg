"""Try projection congruence in the existing bounded search before unfolding."""
from pathlib import Path
p=Path('kernel.hpp')
s=p.read_text()
a='    bool compare_spines_unbounded(Id a, Id b, unsigned depth, bool proofs) {'
assert s.count(a)==1
s=s.replace(a,'''    uint64_t raw_projection_trials=0,raw_projection_hits=0;
'''+a+'''
        const auto x=terms[a],y=terms[b];
        if (x.op==Op::Proj && y.op==Op::Proj && x.a==y.a && x.b==y.b &&
            spine_fuel_floor && !spine_expired && !eta_blocks(x.c,y.c)) {
            ++raw_projection_trials;
            if(compare(x.c,y.c,depth+1,proofs,true) && !spine_expired){
                ++raw_projection_hits;
                return true;
            }
            return false;
        }''')
a='    void finish() const {'
s=s.replace(a,a+r'''
        std::cerr<<"proj "<<raw_projection_trials<<" "<<raw_projection_hits<<'\n';''')
p.write_text(s)
