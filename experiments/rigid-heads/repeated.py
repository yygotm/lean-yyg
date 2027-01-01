"""Count signatures at saturated recursors. Diagnostic only, after limits.py."""
from pathlib import Path
def edit(file,a,b):
    path=Path(file)
    s=path.read_text()
    assert s.count(a)==1,a
    path.write_text(s.replace(a,b))
edit('kernel.hpp','        uint64_t initial;', '''        struct Keys {
            std::unordered_map<Id,uint64_t> major;
            std::unordered_map<uint64_t,uint64_t> before,after;
            uint64_t calls=0;
        };
        std::unordered_map<Id,Keys> keys;
        uint64_t initial=0;''')
edit('kernel.hpp','        boundary.delta.clear();','''        boundary.keys.clear();
        boundary.delta.clear();''')
edit('kernel.hpp','            std::cerr<<"boundary "',r'''            for(auto& [rec,k]: keys) {
                std::cerr<<"rec "<<name<<" "<<initial<<" "<<rec<<" "<<k.calls<<" "
                         <<k.major.size()<<" "<<k.before.size()<<" "<<k.after.size()<<"\n";
            }
            std::cerr<<"boundary "''')
edit('inductive.hpp','    major = nat_constructor(major);','''    if (testing_body && boundary.initial>=1000000 && !cancel_whnf && !spine_expired) {
        auto& k=boundary.keys[rec.a];
        ++k.calls;
        ++k.major[major];
        ++k.before[uint64_t(fn)<<32|arg];
        ++k.after[uint64_t(fn)<<32|major];
    }
    major = nat_constructor(major);''')
