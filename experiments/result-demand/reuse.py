"""Run after expect.py on the depth-1024 source tree.
Use existing successful recovery modes before redoing a whole declaration.
"""
from pathlib import Path
p=Path('kernel.hpp')
s=p.read_text()
def replace(a,b):
    global s
    if s.count(a)!=1: raise ValueError(a)
    s=s.replace(a,b)

a=s.index('        if(!batch_binders || !batch_checked_application')
b=s.index('        auto saved = begin_declaration(declaration.params);',a)
assert 'void original_check_body(' in s[a:b]
s=s[:a]+s[b:]
replace('                    if (probe()) return;', '''                    probed=false;
                    struct RestoreFast {
                        bool& fast;
                        ~RestoreFast(){fast=false;}
                    } restoreFast{fast_domain};
                    fast_domain=batch_binders && batch_checked_application &&
                         !defer_closed_whnf && !defer_scoped_whnf &&
                         !iterative_application && !scoped_input_typing;
                    if (probe()) return;
                    if (probed) {
                        ++repeated;
                        fast_domain=false;
                        first_failure=AttemptFailure::Count;
                        if (probe()) return;
                    }''')
replace('            return check_preferred_proofs(declaration) ||','''            bool ok=check_preferred_proofs(declaration);
            fast_domain=false;
            return ok ||''')
p.write_text(s)
