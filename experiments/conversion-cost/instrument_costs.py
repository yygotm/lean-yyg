"""Instrument a private copy of the manifest kernel, preserving its decisions."""
from pathlib import Path

path = Path("kernel.hpp")
s = path.read_text()
def replace(old, new):
    global s
    if s.count(old) != 1:
        raise ValueError(old)
    s = s.replace(old, new)

def after(signature, code):
    replace(signature, signature + "\n        " + code)

after('#include "json.hpp"', '#include <fstream>\n#include <cstdlib>')
after('void finish() const {', 'costs.print();')
replace('    void check_body(const Decl& declaration) {',
        '#include "costs.hpp"\n    void check_body(const Decl& declaration) {')
replace('testing_body = true;\n        CheckAttemptTimer',
        'testing_body = true;\n        costs.begin(declaration,fuel);\n        CheckAttemptTimer')
for indent, ok in [(12, "false"), (8, "true")]:
    text = 'pending_closed_input_profile.clear();\n' + ' '*indent
    replace(text+'end_declaration(saved);', text+f'costs.end({ok},fuel);\n'+' '*indent+'end_declaration(saved);')
after('void delta_event(Expr constant) {',
      'if (costs.active) ++costs.one.opened;\n        if (costs.root) ++costs.delta;')
replace('if (measure_steps) ++measured_steps[static_cast<size_t>(work)];\n        --fuel;',
        '''if (measure_steps) ++measured_steps[static_cast<size_t>(work)];
        --fuel;
        if (costs.root && (work==Work::Beta || work==Work::Iota)) ++costs.changed;''')
replace('void check_types(Id actual, Id expected, unsigned depth) {',
        'void checked_pair(Id actual, Id expected, unsigned depth) {')
replace('if (compare(first, second, depth + 1, false, false)) return;',
        '''unsigned start_light=fuel;
                if (compare(first, second, depth + 1, false, false)) return;
                if (costs.root && !costs.current.cheap) costs.current.cheap=start_light-fuel;''')
for name, params in [
        ('compare','Id a, Id b, unsigned depth, bool proofs, bool delta'),
        ('compare_spines','Id a, Id b, unsigned depth, bool proofs'),
        ('compare_proof_heads','Id a, Id b, unsigned depth')]:
    signature = f'bool {name}({params}) {{'
    args = ','.join(p.split()[-1] for p in params.split(','))
    after(signature,f'''if (!costs.root) return observed_{name}({args});
        CostBranch branch(*this);
        return branch.ok=observed_{name}({args});
    }}
    bool observed_{name}({params}) {{''')
after('Id whnf(Id id, unsigned depth, bool delta, bool hold = false) {',
      '''Id result=observed_whnf(id,depth,delta,hold);
        if (costs.root && id!=result) ++costs.changed;
        return result;
    }
    Id observed_whnf(Id id, unsigned depth, bool delta, bool hold) {''')
path.write_text(s)
