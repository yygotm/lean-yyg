    struct Combined {
        uint64_t children;
        Id epoch, head, result;
    };
    std::vector<Combined> chains=std::vector<Combined>(1u<<16);
    Id apply_chain(Id f, Id x, Id y) {
        ++executed_pairs;
        const uint64_t xy=(uint64_t{x}<<32)|y;
        const uint64_t hash=xy*0x9e3779b97f4a7c15ULL ^ f*0xd6e8feb86659fd93ULL;
        auto& slot=chains[hash>>48];
        if(slot.epoch==epoch && slot.head==f && slot.children==xy) {
            ++pair_hits;
            return slot.result;
        }
        Id out=apply(apply(f,x),y);
        slot={xy,epoch,f,out};
        return out;
    }
