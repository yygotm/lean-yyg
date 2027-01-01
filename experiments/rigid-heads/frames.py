"""Extra bounded depth retry. Scope type checking, fuse nested beta, fold strict RHS."""
from pathlib import Path
p=Path('kernel.hpp')
s=p.read_text()
def patch(a,b):
    global s
    assert s.count(a)==1,a
    s=s.replace(a,b)
patch('    bool check_priority_retries(const Decl& declaration) {','''    bool framed=false;
    bool framed_retry(const Decl& declaration) {
        struct Reset { bool& flag; ~Reset(){flag=false;} } reset{framed};
        framed=true;
        struct Bound { bool& value; bool saved; ~Bound(){value=saved;} } bound{bounded_spine_search,bounded_spine_search};
        bounded_spine_search=false;
        return check_with_scoped_input_retry(declaration);
    }
    bool check_priority_retries(const Decl& declaration) {''')
patch('            check_with_scoped_input_retry(declaration)) return true;',
'''            (check_with_scoped_input_retry(declaration) || framed_retry(declaration))) return true;''')
patch('    void check_scoped_input(Id term, Id expected, unsigned depth) {',
      '    Id check_scoped_input(Id term, Id expected, unsigned depth) {')
patch('''            finish(infer(materialize(frame.term, frame.scope), depth + 1));
        }
    }''','''            finish(infer(materialize(frame.term, frame.scope), depth + 1));
        }
        return inferred;
    }''')
patch('        Id universe = sort_of(declaration.type, 0);','''        Id universe;
        if (framed && terms[declaration.type].op==Op::App) {
            auto inferred=check_scoped_input(declaration.type,missing,1);
            auto sort=terms[whnf(inferred,1,true)];
            if (cancel_whnf) throw SpineSearchLimit{};
            Json::require(sort.op==Op::Sort,"expected a type");
            universe=sort.a;
        } else universe=sort_of(declaration.type,0);''')
patch('    Id whnf_uncached(Id id, unsigned depth, bool delta, bool hold, NormalPath* path = nullptr) {','''    // Use only on the checked expression, never to validate its lambda body.
    // Each argument lives outside its own binder but under all prior ones.
    Id beta_frames(Id id,unsigned depth) {
        std::vector<Id> scope;
        Id cursor=id;
        while (terms[cursor].op==Op::App) {
            auto e=terms[cursor];
            auto fn=terms[e.a];
            if (fn.op!=Op::Lam) break;
            step(depth,Work::Beta);
            Id arg=open_telescope(e.b,scope,depth+1);
            if (terms[arg].loose) return missing;
            scope.push_back(arg);
            cursor=fn.b;
        }
        return scope.empty()?missing:open_telescope(cursor,scope,depth+1);
    }
    Id strict_frames(Id id,unsigned depth) {
        std::vector<Id> partials;
        Id cursor=id;
        while (terms[cursor].op==Op::App) {
            auto e=terms[cursor];
            auto fn=terms[e.a];
            if (fn.op!=Op::App || !certified_numeric_head(terms[fn.a])) break;
            step(depth,Work::Whnf);
            partials.push_back(e.a);
            cursor=e.b;
        }
        if (partials.size()<2) return missing;
        while (!partials.empty()) {
            cursor=reduce_nat(partials.back(),cursor,depth+1);
            if (cursor==missing || cancel_whnf || spine_expired) return missing;
            partials.pop_back();
        }
        return cursor;
    }
    Id whnf_uncached(Id id, unsigned depth, bool delta, bool hold, NormalPath* path = nullptr) {''')
patch('            if (delta && hold_large_nat_iterations && hold_large_nat_iteration(id, depth + 1)) return id;',
'''            if (framed && !e.loose && !spine_expired) {
                auto next=terms[e.a].op==Op::Lam ? beta_frames(id,depth+1) :
                    (delta && native_flags() ? strict_frames(id,depth+1) : missing);
                if (cancel_whnf) return interrupted_whnf(id);
                if (next!=missing) {id=next; continue;}
            }
            if (delta && hold_large_nat_iterations && hold_large_nat_iteration(id, depth + 1)) return id;''')
patch('        if (delta && in_deferred_body && !in_deferred_task && bool_certified) {',
'''        if (framed && delta) {
            Id l=a,r=b;
            while (l!=r && terms[l].op==Op::App && terms[r].op==Op::App &&
                   terms[l].a==terms[r].a) {
                step(depth,Work::Defeq);
                if (spine_expired) return false;
                l=terms[l].b;
                r=terms[r].b;
            }
            // Congruence is sufficient, never necessary. On mismatch try
            // the complete original pair (the function may ignore its input).
            if (l!=a && compare(l,r,depth+1,proofs,delta) && !spine_expired) return true;
            if (spine_expired) return false;
        }
        if (delta && in_deferred_body && !in_deferred_task && bool_certified) {''')
# This attempt goes directly to full defeq. The preliminary no-delta
# structural walk would exhaust the call stack on a deep congruence.
patch("if (compare(first, second, depth + 1, false, false))",
      "if (!framed && compare(first, second, depth + 1, false, false))")
p.write_text(s)
