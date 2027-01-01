"""Attach counters to a copy of frames. Never select a declaration by name or hash."""
from pathlib import Path
def replace(path,a,b):
    p=Path(path)
    s=p.read_text()
    assert s.count(a)==1,a
    p.write_text(s.replace(a,b))
replace("kernel.hpp","    void delta_event(Expr constant) {",'''    struct Boundary {
        std::unordered_map<Id,uint64_t> delta, major;
        std::array<uint64_t,size_t(Work::Count)> steps{};
        uint64_t initial;
        void emit(Id name, unsigned remaining) {
            if (remaining || initial<1000000) return;
            std::cerr<<"boundary "<<name<<" "<<initial;
            for(auto* group:{&delta,&major}) {
                using Item=std::pair<uint64_t,Id>;
                std::vector<Item> entries;
                for(auto [id,value]:*group) entries.emplace_back(value,id);
                std::sort(entries.rbegin(),entries.rend());
                std::cerr<<" "<<(group==&delta?"delta":"major");
                for(size_t i=0;i<entries.size() && i<16;++i)
                    std::cerr<<" "<<entries[i].second<<":"<<entries[i].first;
            }
            std::cerr<<" work";
            for(size_t i=0;i<steps.size();++i) std::cerr<<" "<<work_names[i]<<":"<<steps[i];
            std::cerr<<"\\n";
        }
    } boundary;
    void delta_event(Expr constant) {
        ++boundary.delta[constant.a];''')
replace("kernel.hpp","        testing_body = true;",'''        testing_body = true;
        boundary.delta.clear();
        boundary.major.clear();
        boundary.steps.fill(0);
        boundary.initial=fuel;''')
replace("kernel.hpp","            collect_closed_input_types = false;\n            pending_closed_input_types.clear();",
'''            boundary.emit(declaration.name, fuel);
            collect_closed_input_types = false;
            pending_closed_input_types.clear();''')
replace("kernel.hpp","        --fuel;\n    }\n    Id level(",
'''        ++boundary.steps[size_t(work)];
        --fuel;
    }
    Id level(''')
replace("inductive.hpp","    if (count != reduction.prefix + reduction.indices) return missing;",
'''    if (count != reduction.prefix + reduction.indices) return missing;
    ++boundary.major[rec.a];''')
