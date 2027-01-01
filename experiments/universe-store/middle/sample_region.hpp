    struct SampleRegion {
        bool enabled;
        SampleRegion(bool theorem, Id name) : enabled(false) {
            if (!theorem) return;
            static const auto selected = [] {
                std::unordered_set<Id> ids;
                if (const char* path = std::getenv("SCOPECHECK_SAMPLE_IDS")) {
                    std::ifstream f(path);
                    for (Id i; f >> i;) ids.insert(i);
                    if (!f.eof() || ids.size()!=24) std::abort();
                }
                return ids;
            }();
            enabled = selected.contains(name);
            if (enabled) {
                std::cerr << "sample " << name << '\n';
                CALLGRIND_TOGGLE_COLLECT;
            }
        }
        ~SampleRegion() {
            if (enabled) { CALLGRIND_TOGGLE_COLLECT; }
        }
    };
