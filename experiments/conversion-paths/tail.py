"""Instrument work sites, including the final unspent / charged slice."""
from pathlib import Path
p=Path('kernel.hpp')
s=p.read_text()
a='    void step(unsigned depth, Work work = Work::Other) {'
assert s.count(a)==1
s=s.replace('#pragma once','#pragma once\n#include <source_location>',1)
s=s.replace(a,r'''    struct SourceBill {
        uint64_t all=0,last=0;
        const char* label=nullptr;
    };
    std::array<SourceBill,32768> bills{};
    void charge(uint64_t amount,std::source_location where=std::source_location::current()){
        std::string_view file(where.file_name());
        unsigned group=file.ends_with("kernel.hpp")?0:file.ends_with("inductive.hpp")?1:
                       file.ends_with("naturals.hpp")?2:3;
        if(where.line()>=8192) std::abort();
        auto& b=bills[group*8192+where.line()];
        b.label=where.function_name();
        b.all+=amount;
        if(fuel<=1000000) b.last+=amount;
        else if(amount>fuel-1000000) b.last+=amount-(fuel-1000000);
    }
    void spill() {
        std::cerr<<"limit "<<epoch<<" "<<work_budget<<" "<<terms.size()<<" "<<locals.size()<<"\n";
        for(size_t i=0;i<bills.size();++i){
            auto& b=bills[i];
            if(b.all) std::cerr<<"bill "<<i/8192<<" "<<i%8192<<" "<<b.all<<" "<<b.last<<" "<<b.label<<"\n";
        }
    }
    void step(unsigned depth, Work work = Work::Other,
              std::source_location where=std::source_location::current()) {''')
s=s.replace('        fuel = work_budget;', '        for(auto& b:bills) if(b.all) b={};\n        fuel = work_budget;')
# Reset just touched rows lazily to avoid a scan on every declaration.
s=s.replace('    struct SourceBill {','    uint64_t attempt_id=0;\n    struct SourceBill {\n        uint64_t attempt=0;')
s=s.replace('        for(auto& b:bills) if(b.all) b={};','        ++attempt_id;')
s=s.replace('        b.label=where.function_name();','        if(b.attempt!=attempt_id) {b={};b.attempt=attempt_id;}\n        b.label=where.function_name();')
s=s.replace('if(b.all) std::cerr','if(b.all && b.attempt==attempt_id) std::cerr')
s=s.replace('if (!fuel) throw Decline("kernel work limit");','if (!fuel) {spill(); throw Decline("kernel work limit");}')
assert s.count('        --fuel;')==1
s=s.replace('        --fuel;', '        charge(1,where);\n        --fuel;')
s=s.replace('fuel -= visits;','charge(visits);fuel -= visits;')
s=s.replace('fuel-=slot.cost;', 'charge(slot.cost);fuel-=slot.cost;')
s=s.replace('fuel-=p.work;', 'charge(p.work);fuel-=p.work;')
p.write_text(s)
p=Path('inductive.hpp')
s=p.read_text().replace('fuel -= slot.work;', 'charge(slot.work);fuel -= slot.work;')
p.write_text(s)
