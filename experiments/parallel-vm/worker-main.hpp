// The benchmark interface requires a regular NDJSON path last.
// Workers cannot return a verdict separately. Replay any failure serially.
int main(int argc,char** argv) {
    Counts serial;
    auto original=[&]{return check_stream(argc,argv,0,1,nullptr,serial);};
    if (argc<2 || !std::string_view(argv[1]).starts_with("--proof-workers="))
        return original();
    std::string_view opt(argv[1]);
    opt.remove_prefix(std::string_view("--proof-workers=").size());
    if (opt.size()!=1 || opt.front()<'1' || opt.front()>'4' || argc<3) return 3;
    unsigned n=opt.front()-'0';
    ++argv; --argc;
    if (n==1) return original();
    for (int i=1;i<argc-1;++i)
        if (!std::string_view(argv[i]).starts_with("--") ||
            std::string_view(argv[i]).starts_with("--diagnose-") ||
            std::string_view(argv[i])=="--load-only") return 3;
    if (std::string_view(argv[argc-1]).starts_with("--")) return 3;
    {
        Broadcast broadcast(argv[argc-1],n);
        if (!broadcast.file) return 3;
        std::array<Counts,4> data{};
        std::array<int,4> rc{3,3,3,3};
        std::vector<std::jthread> pool;
        auto worker=[&](unsigned i){
            try { rc[i]=check_stream(argc,argv,i,n,&broadcast,data[i]); }
            catch (...) { rc[i]=3; }
            if (rc[i]) broadcast.stop();
        };
        try {
            for (unsigned i=1;i<n;++i) pool.emplace_back(worker,i);
            worker(0);
        } catch (...) { broadcast.stop(); }
        pool.clear();
        bool ok=!broadcast.cancelled && broadcast.eof;
        uint64_t checked=0;
        for (unsigned i=0;i<n;++i) {
            ok=ok && rc[i]==0 && data[i].lines==data[0].lines &&
                data[i].declarations==data[0].declarations && data[i].total==data[0].total;
            checked+=data[i].checked;
        }
        if (ok && checked==data[0].total) {
            std::cerr<<"workers="<<n<<" verified="<<checked<<" lines="<<data[0].lines
                     <<" declarations="<<data[0].declarations<<"\n";
            return 0;
        }
    }
    std::cerr<<"worker fallback to serial\n";
    return original();
}
