    // A single speculative pass. Every mode starts a new declaration epoch.
    // Preserve the ordinary strategy's complete budget and first failure.
    static unsigned read_short_limit() {
        const char* raw = std::getenv("SCOPECHECK_SHORT_PASS");
        if (!raw || std::string_view(raw) == "0") return 0;
        if (std::string_view(raw) == "50000") return 50000;
        if (std::string_view(raw) == "250000") return 250000;
        throw Decline("short pass expects 0, 50000 or 250000");
    }
    const unsigned short_limit = read_short_limit();
    bool short_active = false;
    uint64_t sweeps = 0, rescued = 0, trials = 0, short_work = 0;
    uint64_t attempts_total = 0, work_ok = 0, work_failed = 0;
    bool try_short_pass(const Decl& d) {
        ++sweeps;
        struct Restore {
            Kernel& k;
            unsigned body, proof, scoped;
            std::string detail;
            ~Restore() {
                k.work_budget = body;
                k.proof_retry_budget = proof;
                k.scoped_retry_budget = scoped;
                k.scoped_retry_failure = std::move(detail);
                k.short_active = false;
            }
        } restore{*this,work_budget,proof_retry_budget,scoped_retry_budget,
                  std::move(scoped_retry_failure)};
        short_active = true;
        work_budget = std::min(work_budget, short_limit);
        proof_retry_budget = std::min(proof_retry_budget, short_limit);
        scoped_retry_budget = std::min(scoped_retry_budget, short_limit);
        try {
            if (!check_priority_retries(d)) check_default_body(d);
            ++rescued;
            return true;
        } catch (const Decline&) {
            return false;
        } catch (const Invalid&) {
            return false;
        }
    }
    void record_work(bool ok) {
        ++attempts_total;
        (ok ? work_ok : work_failed) += work_budget - fuel;
        if (short_active) {
            ++trials;
            short_work += work_budget - fuel;
        }
    }
