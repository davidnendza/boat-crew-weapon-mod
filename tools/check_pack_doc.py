"""Checks docs/CONTENT-PACKS.md against the code, so the pack reference cannot silently fall behind.

    python tools/check_pack_doc.py        prints what is missing; exit code 1 if anything is

Fails when:
- an fx effect or stat field used by the shipped content (kDefaultDrops in src/wm_drops_data.h) is not in the doc;
- the doc names an effect that only the hidden tier uses (src/wm_unusual.h), or names that tier itself.
- a [boat] key that BoatKey (src/wm_drops_text.h) reads is not in the doc's `[boat]` section;
Warns (no failure) about effects the code reads that neither shipped content nor the doc mention.
"""
import glob
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def read(rel):
    with open(os.path.join(ROOT, rel), encoding="latin-1") as f:
        return f.read()


def fx_names(text):
    return set(re.findall(r"fx\.(?:set|mul)\.(\w+)", text))


shipped = read("src/wm_drops_data.h")
hidden_src = read("src/wm_unusual.h")
doc = read("docs/CONTENT-PACKS.md")
doc_words = set(re.findall(r"\w+", doc))

public_fx = fx_names(shipped)
hidden_fx = fx_names(hidden_src) - public_fx
stat_fields = set(re.findall(r'(?:"|\\n)(?:(?:proj|mount|sphere)\.)?(?:mul|set)\.(\w+)=', shipped))  # line starts inside the C string
code_fx = set()
for path in glob.glob(os.path.join(ROOT, "src", "*.h")) + glob.glob(os.path.join(ROOT, "src", "*.cpp")):
    if os.path.basename(path) != "wm_unusual.h":
        with open(path, encoding="latin-1") as f:
            code_fx |= set(re.findall(r'ItemFx\([^,()]+,\s*"(\w+)"', f.read()))

errors = []
errors += [f"effect fx.set.{n} ships in kDefaultDrops but is not in the doc" for n in sorted(public_fx - doc_words)]
errors += [f"stat field {n} ships in kDefaultDrops but is not in the doc" for n in sorted(stat_fields - doc_words)]
errors += [f"the doc names a hidden-tier effect (line {doc[:doc.find(n)].count(chr(10)) + 1})" for n in sorted(hidden_fx & doc_words)]
if re.search(r"(?i)\bunusual\b", doc):
    errors.append("the doc names the hidden tier")
warnings = sorted(code_fx - public_fx - hidden_fx - doc_words)
boat_src = read("src/wm_drops_text.h")
boat_fn = boat_src[boat_src.find("static int BoatKey("):boat_src.find("static std::string BoatBlockProblem(")]
boat_keys = set(re.findall(r'k == "(\w+)"', boat_fn)) - {"grant"}  # grant is read only to say it is no longer needed
boat_doc = doc[doc.find("### `[boat]`"):doc.find("## Models and sounds")] if "### `[boat]`" in doc else ""
if not boat_keys:
    errors.append("no [boat] keys found in BoatKey (src/wm_drops_text.h); update this script")
errors += [f"[boat] key {k} is read by BoatKey but not in the doc's [boat] section" for k in sorted(boat_keys) if f"`{k}`" not in boat_doc]

for w in warnings:
    print(f"note: the code reads effect '{w}', which neither shipped content nor the doc mentions (internal?)")
for e in errors:
    print(f"ERROR: {e}")
print(f"{len(public_fx)} effects, {len(stat_fields)} stat fields, {len(boat_keys)} boat keys checked: " + ("FAILED" if errors else "OK"))
sys.exit(1 if errors else 0)
