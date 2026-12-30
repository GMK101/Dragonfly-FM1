"""Rebuild source tables and the standalone browser instrument. Python 3.9+."""
from pathlib import Path
import json

base = Path(__file__).resolve().parents[1]
def read(path):
    return (base / path).read_text(encoding="utf-8")
bank = json.loads(read("banks.json"))
keys = "root scale style seed density evolve swing drift gate length direction rate octave groove".split()
tone = "cutoff resonance decay drive".split()
degrees = ".rstqfxvo"
def encode(cell):
    return degrees.index(cell.lower()) + (8 if cell.isupper() else 0)
grooves = [[0]*16] + [[encode(c) for c in line] for line in bank["grooves"]]
assert all(len(row)==16 for row in grooves)
assert all(0 <= s[5] < 18 and all(0 <= x <= 100 for x in s[1:5]) for s in bank["sounds"])
for row in bank["patterns"]:
    assert 0 <= row[-1] < len(grooves)
    if row[-1]:
        g = grooves[row[-1]]
        assert sum(bool(x) for x in g) == row[5] and not any(g[row[10]:])
for collection in (bank["patterns"], bank["sounds"]):
    assert len(set(row[0].upper() for row in collection)) == len(collection) <= 99
    assert all(r[0].isascii() and all(type(x) is int for x in r[1:]) for r in collection)
grid = ",\n    ".join("{"+", ".join(map(str,line))+"}" for line in grooves)
(base/"src/grooves.h").write_text(
    "/* Generated from banks.json by tools/build.py. */\n#pragma once\n"
    "static const uint8_t flux_grooves[][16] = {\n    "+grid+"\n};\n",encoding="utf-8")
def table(name, fields):
    records = bank[name+"s"]
    names = ", ".join(json.dumps(row[0].upper()) for row in records)
    assert all(len(row)==len(fields)+1 and len(row[0])<=15 for row in records)
    values = ",\n    ".join("{"+", ".join(map(str,row[1:]))+"}" for row in records)
    return f"""#define FLUX_{name.upper()}S {len(records)}
static const char *const flux_{name}_names[] = {{{names}}};
static const int flux_{name}_data[][{len(fields)}] = {{
    {values}
}};
"""

out = """/* Generated from banks.json by tools/build.py. */
#pragma once
#include "pattern.h"
""" + table("sound", tone+["shape"]) + table("pattern", keys)
out += """
static inline void flux_clear_edits(FluxParams *p) {
    const FluxEdit blank = {0};
    int i;
    for (i=0;i<16;++i) p->edit[i] = blank;
}
static inline void flux_generate(FluxParams *p) {
    p->seed = 1 + (p->seed - 1 + 137) % 9999;
    p->groove = 0;
    flux_clear_edits(p);
}
static inline void flux_sound(FluxParams *p, int index) {
    const int *v = flux_sound_data[index];
    p->sound = index;
"""
out += "".join(f"    p->{field} = v[{i}];\n" for i, field in enumerate(tone))
out += """}
static inline void flux_load_pattern(FluxParams *p, int index) {
    const int *v = flux_pattern_data[index];
    flux_clear_edits(p);
"""
out += "".join(f"    p->{field} = v[{i}];\n" for i, field in enumerate(keys)) + "}\n"
(base/"src/banks.h").write_text(out, encoding="utf-8")
print("Wrote src/banks.h")
if __name__ == "__main__":
    import sys
    if "--banks" not in sys.argv:
        synth = "\n".join(read("web/"+name+".js") for name in ("pattern","voice","audio"))
        synth = "const fluxGrooves="+json.dumps(grooves)+";\n"+synth
        data = "const bank="+json.dumps(bank)+", seqKeys="+json.dumps(keys)+", soundKeys="+json.dumps(tone)+";"
        page = read("web/index.in.html").replace("/*BANKS*/",data).replace("/*SYNTH*/",synth)
        page = page.replace("/*MIDI*/",read("web/midi.js")).replace("/*UI*/",read("web/ui.js"))
        page = page.replace("/*LCD*/",read("web/lcd.js"))
        (base/"Dragonfly.html").write_text(page,encoding="utf-8")
        print("Wrote Dragonfly.html")
