"""Freeze immutable CLI options for the selector-zero recipe only."""
from pathlib import Path
import sys

def once(src, old, new):
    if src.count(old) != 1:
        raise ValueError(old)
    return src.replace(old, new)

# Train with the same thresholds and budget as the measured process.
launcher = Path("run-arena.sh")
sh = once(launcher.read_text(), "--batch-open-after=64 ", "--batch-open-after=0 ")
sh = once(sh, "--spine-work=4096 ", "--bounded-spine-search --spine-work=16384 ")
launcher.write_text(sh)
if sys.argv[1:] == ["--train-only"]:
    raise SystemExit
if sys.argv[1:]:
    raise SystemExit("usage: fixed-numbers.py [--train-only]")

k = Path("kernel.hpp").read_text()
m = Path("main.cpp").read_text()
# Leave temporary_cache_ways and any other setting changed on retries mutable.
options = [
    ("wide_cache_bits", "16", "20", "bits"),
    ("batch_open_threshold", "0", "0", "threshold"),
    ("batch_open_cache_bits", "12", "12", "bits"),
    ("spine_work", "2048", "16384", "budget"),
    ("spine_grace", "4096", "4096", "budget"),
    ("proof_retry_budget", "0", "16000000", "budget"),
    ("scoped_retry_budget", "0", "24000000", "budget"),
    ("batch_call_limit", "batch_call_capacity", "batch_call_capacity", None),
    ("substitution_cache_ways", "1", "1", None),
]
k = once(k, "    bool stop_expired_whnf = false;",
         "    SCOPE_OPTION(stop_expired_whnf, false, true);")
k = once(k, "#pragma once", '#pragma once\n#ifndef SCOPECHECK_ARENA\n#error "fixed settings require the Arena build"\n#endif')
for key, old, value, arg in options:
    k = once(k, f"    unsigned {key} = {old};", f"    static constexpr unsigned {key} = {value};")
    if arg:
        m = once(m, f"export_file.kernel.{key} = {arg};",
                 f"{{ if ({arg} != arena::Kernel::{key}) throw arena::FixedOptionConflict{{}}; }}")
# Validate every occurrence inside the CLI exception handler, before opening input.
m = once(m, "            else batch_call_values = n;", """            else {
                if (n != arena::Kernel::batch_call_limit) throw arena::FixedOptionConflict{};
                batch_call_values = n;
            }""")
m = once(m, "    if (batch_call_values) export_file.kernel.batch_call_limit = batch_call_values;\n", "")
m = once(m, "        if (diagnose_substitution_cache_ways) kernel.substitution_cache_ways = diagnose_substitution_cache_ways;\n", "")
m = once(m, "            ways = value.front() - '0';", """            ways = value.front() - '0';
            if (export_file.diagnose_substitution_cache_ways &&
                export_file.diagnose_substitution_cache_ways != arena::Kernel::substitution_cache_ways)
                throw arena::FixedOptionConflict{};""")
Path("kernel.hpp").write_text(k)
Path("main.cpp").write_text(m)
