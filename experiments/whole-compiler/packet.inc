    // Compile the instantiated Pi chain, never a proof or a past verdict.
    // The program depends only on the durable term and the consumed arity.
    struct Packet {
        enum Code : uint8_t { Literal, Argument, Build, General, Check, Yield };
        struct Instruction { Id operand; Code code; uint8_t descent; };
        Instruction code[96];
        Id key = missing;
        uint8_t arity = 0, size = 0;
        bool busy = false;
        bool put(Code op, Id x = 0, unsigned d = 0) {
            if (size == std::size(code)) return false;
            code[size++] = {x, op, static_cast<uint8_t>(d)};
            return true;
        }
    };
    std::vector<Packet> packets;
    uint64_t programs = 0, executions = 0, direct = 0, general = 0;

    bool emit_expression(Packet& p, Id id, unsigned bound, unsigned descent) {
        const auto term = terms[id];
        if (!term.loose) return p.put(Packet::Literal, id);
        if (term.loose > bound) return false;
        if (term.op == Op::Bound)
            return term.a < bound && p.put(Packet::Argument, bound - 1 - term.a, descent);
        // Never descend under a binder. At most five live values on the stack.
        if (term.op == Op::App && descent < 4)
            return emit_expression(p,term.a,bound,descent+1) &&
                   emit_expression(p,term.b,bound,descent+1) &&
                   p.put(Packet::Build,0,descent);
        return p.put(Packet::General,id);
    }

    bool compile_packet(Packet& p, Id type, unsigned count) {
        Id cursor = type;
        p.key = missing;
        p.size = 0;
        for (unsigned i = 0; i < count; ++i) {
            auto pi = terms[cursor];
            if (pi.op != Op::Pi || !emit_expression(p,pi.a,i,0) || !p.put(Packet::Check,i))
                return false;
            cursor = pi.b;
        }
        if (!emit_expression(p,cursor,count,0) || !p.put(Packet::Yield)) return false;
        p.key = type;
        p.arity = count;
        ++programs;
        return true;
    }

    template<class Domain>
    Id run_packet(Id type, unsigned count, const std::array<Id,24>& spine,
                  std::array<Id,24>& args, size_t& applied, Domain& materialize, unsigned depth) {
        if (packets.empty()) packets.resize(8192);
        Packet& p = packets[((type * 2654435761u) ^ (count * 2246822519u)) >> 19];
        // Nested checks can use the same slot. A live program cannot be evicted.
        if (p.busy) return missing;
        if ((p.key != type || p.arity != count) && !compile_packet(p,type,count))
            return missing;
        struct Lock { Packet& p; ~Lock() { p.busy = false; } } lock{p};
        p.busy = true;
        ++executions;
        Id stack[5];
        unsigned top = 0;
        for (unsigned i = 0; i < p.size; ++i) {
            const auto ins = p.code[i];
            switch (ins.code) {
            case Packet::Literal: stack[top++] = ins.operand; break;
            case Packet::Argument:
                step(depth + 1 + ins.descent, Work::Infer);
                stack[top++] = args[ins.operand];
                break;
            case Packet::Build:
                step(depth + 1 + ins.descent, Work::Infer);
                stack[top-2] = apply(stack[top-2], stack[top-1]);
                --top;
                ++direct;
                break;
            case Packet::General:
                stack[top++] = materialize(ins.operand);
                ++general;
                break;
            case Packet::Check: {
                Id x = spine[count - ins.operand - 1];
                check_type(x,stack[--top],depth+1);
                args[applied++] = x;
                break;
            }
            case Packet::Yield: return stack[0];
            }
        }
        throw Decline("incomplete argument program");
    }
