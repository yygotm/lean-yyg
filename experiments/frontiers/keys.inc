    // Separate the high-volume application constructor from all other
    // nodes. A pair of immutable children determines the application
    // completely, including its head. Hash collisions only cause misses.
    struct AppKey { uint64_t pair; Id epoch, term; };
    std::vector<AppKey> app_keys=std::vector<AppKey>(1u<<16);
    Id keyed_application(Id a,Id b) {
        const uint64_t pair=(uint64_t(a)<<32)|b;
        auto& slot=app_keys[(pair*0x9e3779b97f4a7c15ULL)>>48];
        if (slot.epoch==epoch && slot.pair==pair) {
            ++reused_temporary;
            return slot.term;
        }
        const auto left=terms[a];
        Id c=left.op==Op::App ? left.c : a;
        if (durable(a) && durable(b)) {
            Id saved=match_node(Op::App,a,b,c);
            if (saved!=missing) {
                slot={pair,epoch,saved};
                return saved;
            }
        }
        const auto right=terms[b];
        Id id=static_cast<Id>(terms.size());
        terms.emplace_back(Op::App,std::max<Id>(left.loose,right.loose),
                           left.polymorphic||right.polymorphic,a,b,c);
        local_frontiers.push_back(std::max(frontier_of(a),frontier_of(b)));
        slot={pair,epoch,id};
        return id;
    }
