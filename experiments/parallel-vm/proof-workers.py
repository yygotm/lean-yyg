"""Generate a proof-sharded version of ayu-fixed. Run from a fresh source copy."""
from pathlib import Path
import sys

def replace(src, key, replacement):
    if src.count(key) != 1:
        raise ValueError(key)
    return src.replace(key, replacement)

if sys.platform != "linux":
    raise SystemExit("Linux only")
k = Path("kernel.hpp").read_text()
k = replace(k, "    void check(Decl declaration) {", """    unsigned worker_id=0, workers=1;
    uint64_t thms=0, verified_here=0;
    void check(Decl declaration) {""")
k = replace(k, "        verify_declaration_body(declaration);", """        // All workers check every signature and agree on the same order.
        // The owner additionally checks the body before extending its env.
        // The others see only an opaque theorem with a validated signature.
        if (declaration.kind == DeclKind::Thm) {
            if (thms++ % workers != worker_id) declaration.value = missing;
            else ++verified_here;
        }
        verify_declaration_body(declaration);""")
s = Path("main.cpp").read_text()
s = replace(s, "int main(int argc, char* argv[]) {", r"""
#include "fanout.hpp"
static int check_stream(int argc, char* argv[], unsigned worker, unsigned n,
                        Broadcast* batch, Counts& counts) {""")
s = replace(s, "    arena::Export export_file;", """    arena::Export export_file;
    export_file.kernel.worker_id = worker;
    export_file.kernel.workers = n;""")
s = replace(s, "    std::ifstream input(path, std::ios::binary);", """    std::ifstream direct;
    Cursor cursor(batch,worker);
    if (!batch) direct.open(path,std::ios::binary);
    std::istream shared(&cursor);
    std::istream& input=batch ? shared : static_cast<std::istream&>(direct);""")
s = replace(s, "        return load_only ? 2 : 0;", """        counts={export_file.lines,export_file.declarations,export_file.kernel.thms,
                export_file.kernel.verified_here};
        return load_only ? 2 : 0;""")
Path("kernel.hpp").write_text(k)
Path("main.cpp").write_text(s+'\n#include "worker-main.hpp"\n')
