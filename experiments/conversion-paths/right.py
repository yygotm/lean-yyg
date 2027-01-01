"""Deep congruence only. Do not reuse a provisional or negative result."""
from pathlib import Path
p=Path("kernel.hpp")
s=p.read_text()
a='    bool compare_uncached(Id a, Id b, unsigned depth, bool proofs, bool delta) {'
assert s.count(a)==1
s=s.replace(a,'''    bool in_tail=false;
    uint64_t chains=0,closed_chains=0,cycles=0,links=0,peak=0;
    bool tail_congruence(Id left,Id right,unsigned depth,bool proofs,bool delta){
        ++chains;
        in_tail=true;
        struct Reset {bool& x;~Reset(){x=false;}} reset{in_tail};
        std::unordered_set<uint64_t> path;
        for(unsigned n=0;n<65536 && !spine_expired;++n){
            peak=std::max<uint64_t>(peak,n);
            if(left==right) return true;
            if(!path.insert((uint64_t(left)<<32)|right).second){++cycles;return false;}
            ++links;
            step(depth,Work::Defeq);
            if(spine_expired) return false;
            Id a=whnf(left,depth+1,delta);
            if(spine_expired) return false;
            Id b=whnf(right,depth+1,delta);
            if(spine_expired) return false;
            if(a==b) return true;
            auto x=terms[a], y=terms[b];
#ifdef PATH_INSPECT
            if(n==128 || n==4096) for(Id id:{left,right,a,b}){
                unsigned budget=90;
                std::cerr<<"shape "<<n<<" "<<describe(id,budget)<<std::endl;
            }
            if(n<4 || (n&(n-1))==0)
                std::cerr<<"chain "<<n<<" "<<left<<" "<<right<<" "<<a<<" "<<b<<" "<<int(x.op)<<" "<<int(y.op)<<" "<<x.a<<" "<<y.a<<" "<<x.b<<" "<<y.b<<"\\n";
#endif
            if(x.op!=Op::App || y.op!=Op::App)
                return compare(a,b,depth+1,proofs,delta) && !spine_expired;
            if(!compare_application_prefix(x.a,y.a,depth+1,proofs,delta) || spine_expired) return false;
            left=x.b;
            right=y.b;
        }
        return false;
    }
    void print_chains() const {
        std::cerr<<"chains "<<chains<<" "<<closed_chains<<" "<<cycles<<" "<<links<<" "<<peak<<"\\n";
    }
'''+a)
a='                     compare(x.b, y.b, depth + 1, proofs, delta))) return true;'
assert s.count(a)==1
s=s.replace(a,'''                     ([&](){
                         if(!in_tail && depth>=128 && !spine_expired && !spine_fuel_floor &&
                            !in_deferred_body && delta && x.b!=y.b &&
                            tail_congruence(x.b,y.b,depth+1,proofs,delta)){
                             ++closed_chains;
                             return true;
                         }
                         return compare(x.b,y.b,depth+1,proofs,delta);
                     })())) return true;''')
s=s.replace('    void finish() const {','    void finish() const {\n        print_chains();')
p.write_text(s)
