"""Add a diagnostic clock only to a separate source tree. Never benchmark this build."""
from pathlib import Path
import sys

if sys.platform!="linux":
    raise SystemExit("Linux only")
src,dst = map(Path,sys.argv[1:])
dst.mkdir()
for f in [*src.glob("*.hpp"),src/"main.cpp",src/"run-arena.sh"]:
    (dst/f.name).write_bytes(f.read_bytes())
k = dst/"kernel.hpp"
sig = "    void check_body(const Decl& declaration) {\n"
unit = k.read_text()
if unit.count(sig)!=1:
    raise ValueError("unexpected checker version")
k.write_text("#include <cstdio>\n#include <exception>\n#include <time.h>\n"+unit.replace(sig,sig+r'''
        struct AttemptSample {
            const Decl& item;
            static long long ns() {
                struct timespec t{};
                if(clock_gettime(CLOCK_THREAD_CPUTIME_ID,&t)) std::terminate();
                return t.tv_sec*1000000000LL+t.tv_nsec;
            }
            const long long start = ns();
            const int pending = std::uncaught_exceptions();
            ~AttemptSample() {
                const long long elapsed = ns()-start;
                std::fprintf(stdout,"%u %u %u %lld\n",unsigned(item.name), unsigned(item.kind),
                    unsigned(std::uncaught_exceptions()!=pending),elapsed);
            }
        } sample{declaration};
'''))
