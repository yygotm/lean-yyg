"""Instrument a fresh 1024-depth copy. Keep the baseline free of the evaluator."""
import sys
from pathlib import Path

p=Path('kernel.hpp')
s=p.read_text()
def change(one,two):
    global s
    assert s.count(one)==1,one
    s=s.replace(one,two)

if sys.argv[1]=='views':
    change('    void check_body(const Decl& declaration) {',
           '#include "views.hpp"\n    void ordinary_body(const Decl& declaration) {')
    change('    void check_lambda_sequence(Id& term, Id& expected, unsigned depth) {',
           '    bool check_lambda_sequence(Id& term, Id& expected, unsigned depth) {')
    change('            check_lambda_sequence(term, expected, depth);',
           '            if(check_lambda_sequence(term,expected,depth)) return;')
    at='        term = open_sequence(term, scope, OpenSite::Binder, depth + 1);'
    change(at,'''        if(use_views && count && terms[term].op==Op::App && terms[term].loose &&
           !spine_expired && !spine_fuel_floor && testing_body) {
            touched_views=true;
            lex_check(term,scope,{expected,scope.subspan(type_start),{}},depth+1,4);
            return true;
        }
'''+at)
    last='        expected = open_sequence(expected, scope.subspan(type_start), OpenSite::Binder, depth + 1);'
    change(last+'\n    }',last+'\n        return false;\n    }')
    at='    void finish() const {'
    change(at,at+r'''
        std::cerr<<"views "<<view_calls<<' '<<view_exact<<' '<<view_force<<' '<<view_retry<<'\n';''')
elif sys.argv[1]!='base':
    raise ValueError('base or views')
if 'counts' in sys.argv:
    if sys.argv[1]=='base':
        at='    void check_body(const Decl& declaration) {'
        change(at,'''    uint64_t view_calls=0,view_exact=0,view_force=0,view_retry=0,view_forced_nodes=0;
'''+at)
    at='        SampleRegion region(declaration.kind == DeclKind::Thm, declaration.name);'
    change(at,at+'''
        auto start_calls=view_calls,start_exact=view_exact,start_force=view_force,start_nodes=view_forced_nodes;
        selected_body=region.enabled;
        created_in_body=0;
        auto report=[&]{
            if(selected_body) std::cerr<<"lex "<<declaration.name<<' '<<created_in_body
                <<' '<<view_calls-start_calls<<' '<<view_exact-start_exact
                <<' '<<view_force-start_force<<' '<<view_forced_nodes-start_nodes<<'\\n';
            selected_body=false;
        };
        struct Done { decltype(report)& f; ~Done(){f();} } done{report};''')
    at='    void verify_declaration_body(const Decl& declaration) {'
    change(at,'    bool selected_body=false;\n    uint64_t created_in_body=0;\n'+at)
    at='        in_declaration = false;'
    change(at,'        if(selected_body) created_in_body+=terms.size()-source_terms;\n'+at)
p.write_text(s)
