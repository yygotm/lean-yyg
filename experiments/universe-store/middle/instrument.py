"""Instrument a private source copy created by build.sh."""
from pathlib import Path

if not Path("sample_region.hpp").is_file() or Path(".git").exists():
    raise SystemExit("Run through middle/build.sh in a fresh build directory")
source = Path("kernel.hpp")
text = source.read_text()
anchor = '    void verify_declaration_body(const Decl& declaration) {'
include = '#include "json.hpp"'
if text.count(anchor) != 1 or text.count(include) != 1 or "SampleRegion" in text:
    raise SystemExit("Unexpected kernel source")
text = text.replace(include, include + '\n#include <cstdlib>\n#include <fstream>\n#include <valgrind/callgrind.h>')
text = text.replace(anchor, '#include "sample_region.hpp"\n' + anchor +
                    '\n        SampleRegion region(declaration.kind == DeclKind::Thm, declaration.name);')
source.write_text(text)
