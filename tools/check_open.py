"""Extract the official types for a host-only layout check. No native SDK link."""
import re, sys
from pathlib import Path
if len(sys.argv)!=3:
    raise SystemExit("Usage: python3 tools/check_open.py path/to/app/instrument.h output-dir")
s=Path(sys.argv[1]).read_text(encoding="utf-8")
dest=Path(sys.argv[2])
dest.mkdir(exist_ok=True,parents=True)
out="#include <stdint.h>\n"
for k in ("enum groove_source","struct groove_step"):
    match=re.search(r"(?m)^"+k+r"\s*\{[^{}]+\};",s)
    if not match:
        raise SystemExit("Expected FM1 Open V14 declaration missing: "+k)
    out+=match[0]+"\n"
(dest/"open_types.h").write_text(out,encoding="utf-8")
