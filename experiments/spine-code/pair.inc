    // A private opcode, never stored as an expression in the term arena.
    static constexpr Op apply_two=static_cast<Op>(14);
    static_assert(unsigned(Op::BinaryNat)<unsigned(apply_two));
    uint64_t folded=0,executed_pairs=0,pair_hits=0;
    std::array<Id,max_emit> relocated;
    // Mark every register that is needed anywhere other than the immediately
    // following application in function position. Projection metadata is not
    // an expression operand. All registers are local to this compiled body.
    void pack(Plan& p) {
        Emit* code=program.data()+p.offset;
        constexpr Id begin=reg_bit+first_out;
        auto exposed=[&](Id ref) {
            if (ref>=begin && code[ref-begin].kind==Op::App) code[ref-begin].c=1;
        };
        for(Id i=0;i<p.length;++i) {
            auto& e=code[i];
            if(e.kind!=Op::Proj) {
                if(e.kind!=Op::App || !i || e.a!=begin+i-1) exposed(e.a);
                exposed(e.b);
            }
            if(e.kind==Op::Let || e.kind==Op::Proj) exposed(e.c);
        }
        auto move=[&](Id ref) {
            if (ref<begin) return ref;
            const Id mapped=relocated[ref-begin];
            if(mapped==missing) throw Decline("invalid fused operand");
            return mapped;
        };
        Id out=0;
        for(Id i=0;i<p.length;++i) {
            auto e=code[i];
            if(e.kind!=Op::Proj) {
                e.a=move(e.a);
                e.b=move(e.b);
            }
            if(e.kind==Op::Let || e.kind==Op::Proj) e.c=move(e.c);
            if(e.kind==Op::App) {
                if(!e.c && i+1<p.length && code[i+1].kind==Op::App && code[i+1].a==begin+i) {
                    const auto tail=code[i+1];
                    relocated[i++]=missing;
                    e.kind=apply_two;
                    e.c=move(tail.b);
                    e.mask=tail.mask;
                    ++folded;
                } else e.c=0;
            }
            relocated[i]=begin+out;
            code[out++]=e;
        }
        p.length=out;
        program.resize(p.offset+out);
    }
