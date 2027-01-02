"""Build-only, step-level attribution of nested application checks. Never accepts an input."""
import sys
from pathlib import Path

if sys.platform!="linux":
    raise SystemExit("Linux only")
src,dst=map(Path,sys.argv[1:])
dst.mkdir()
for f in [*src.glob("*.hpp"),src/"main.cpp",src/"run-arena.sh"]:
    (dst/f.name).write_bytes(f.read_bytes())
path=dst/"kernel.hpp"
text=path.read_text()
def replace(a,b):
    global text
    if text.count(a)!=1:
        raise ValueError(a)
    text=text.replace(a,b)

marker="    void step(unsigned depth, Work work = Work::Other) {"
replace(marker,r'''
    struct LinkStats {
        Id target = missing;
        unsigned active = 0, phase = 0;
        uint64_t steps[4][4]{}, links[4]{}, same_id[4]{}, touched[4]{};
        void dump() const {
            for (unsigned i=0; i<4; ++i)
                std::cerr << "linkstats " << i << " " << links[i] << " " << touched[i] << " "
                          << same_id[i] << " " << steps[i][0] << " " << steps[i][1] << " "
                          << steps[i][2] << " " << steps[i][3] << "\n";
        }
    } join;
    // A phase has at most one owner. Restore the outer owner on every return or throw.
    struct LinkScope {
        LinkStats& s;
        Id target;
        unsigned active,phase;
        LinkScope(LinkStats& stats, Id t, unsigned a, unsigned p)
          : s(stats), target(s.target), active(s.active), phase(s.phase) {
            if (a && !s.phase) { s.target=t; s.active=a; s.phase=p; }
        }
        ~LinkScope(){s.target=target;s.active=active;s.phase=phase;}
    };
    unsigned classify_edge(Id parent, Id argument) {
        if (!testing_body || terms[argument].op!=Op::App) return 0;
        auto head = [&](Id app) {
            const auto h = terms[terms[app].c];
            if (h.op!=Op::Const) return 0;
            const auto* d = env.find(h.a);
            if (!d) return 0;
            return d->kind==DeclKind::Thm ? 2 : 1;
        };
        unsigned a=head(parent), b=head(argument);
        unsigned lane=(a==2 && b==2) ? 1 : (a && b) ? 2 : 3;
        ++join.links[lane];
        return lane;
    }
''' + marker)
replace('        if (measure_steps) ++measured_steps[static_cast<size_t>(work)];\n        --fuel;',
        '        if (measure_steps) ++measured_steps[static_cast<size_t>(work)];\n'
        '        if (testing_body) ++join.steps[join.active][join.phase];\n        --fuel;')
replace('        std::cerr<<"groups="', '        join.dump();\n        std::cerr<<"groups="')
replace('        check_types(infer(term, depth + 1), expected, depth);',
        '''        auto observed = infer(term, depth + 1);
        const unsigned lane = term==join.target && !join.phase ? join.active : 0;
        if (lane) {
            ++join.touched[lane];
            if (expected == observed) ++join.same_id[lane];
        }
        LinkScope compare_phase(join,term,lane,3);
        check_types(observed, expected, depth);''')
replace('return infer_argument(infer(e.a, depth + 1), e.b, depth + 1);',
        'return infer_argument(infer(e.a, depth + 1), e.b, depth + 1, id);')
replace('''    Id infer_argument(Id fn, Id arg, unsigned depth) {
        auto fn_type = application_telescope(fn, depth);
        check_type(arg, fn_type.a, depth);
        return open_at(OpenSite::Apply, fn_type.b, arg, depth);''',
        '''    Id infer_argument(Id fn, Id arg, unsigned depth, Id id) {
        unsigned lane = classify_edge(id,arg);
        auto fn_type = [&] {
            LinkScope domain(join,arg,lane,1);
            return application_telescope(fn, depth);
        }();
        {
            LinkScope nested(join,arg,lane,0);
            check_type(arg, fn_type.a, depth);
        }
        LinkScope result(join,id,join.target==id ? join.active : 0,2);
        return open_at(OpenSite::Apply, fn_type.b, arg, depth);''')
replace('            check_type(argument, materialize(binder.a), depth + 1);',
        '''            unsigned lane = classify_edge(id,argument);
            Id expected;
            {
                LinkScope domain(join,argument,lane,1);
                expected=materialize(binder.a);
            }
            LinkScope nested(join,argument,lane,0);
            check_type(argument, expected, depth + 1);''')
replace('        return materialize(cursor_type);',
        '''        LinkScope result(join,id,join.target==id ? join.active : 0,2);
        return materialize(cursor_type);''')
path.write_text(text)
