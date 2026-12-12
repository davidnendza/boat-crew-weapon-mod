// drops_split_test.cpp: runs the real drops.ini update (src/wm_drops_text.h: MigrateDropsText) on real old player files,
// when they are there, and on synthetic cases, and checks what it keeps. It only reads the files; nothing is written.
// Build and run: tools\build_drops_test.bat [BoatCrewMod folder]
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>
#include <map>
#include <set>
#include <utility>
#include <algorithm>

// The two helpers wm_drops_text.h borrows from earlier fragments (copies of wm_il2cpp.h WithNewlines, wm_items.h Trim).
static std::string WithNewlines(const std::string& s, const std::string& nl) {
  if (nl != "\r\n") return s;
  std::string c; for (char ch : s) { if (ch == '\n') c += '\r'; c += ch; } return c;
}
static std::string Trim(const std::string& s) {
  size_t a = s.find_first_not_of(" \t\r\n"), b = s.find_last_not_of(" \t\r\n");
  return a == std::string::npos ? std::string() : s.substr(a, b - a + 1);
}
#include "../src/wm_drops_data.h"
#include "../src/wm_drops_text.h"

static std::vector<std::string> g_fails;
#define CHECK(c, msg) do { if (!(c)) { printf("  FAIL: %s\n", std::string(msg).c_str()); g_fails.push_back(msg); } } while (0)

static bool ReadFile(const std::string& path, std::string& out) {
  FILE* f = fopen(path.c_str(), "rb"); if (!f) return false;
  char buf[4096]; size_t n; out.clear(); while ((n = fread(buf, 1, sizeof buf, f)) > 0) out.append(buf, n);
  fclose(f); return true;
}
static std::string ToLf(const std::string& s) { std::string o; for (size_t i = 0; i < s.size(); i++) if (!(s[i] == '\r' && i + 1 < s.size() && s[i + 1] == '\n')) o += s[i]; return o; }
static std::string ToCrlf(const std::string& s) { return WithNewlines(ToLf(s), "\r\n"); }

struct Run { std::string out, kept, dups, fixed, revived; int removed = 0, heads = 0; };
// Everything MigrateDrops does to the text (MigrateDropsText), with the backup assumed to work.
static Run Migrate(std::string text) {
  DropsMigration m; MigrateDropsText(text, true, m);
  Run r; r.out = text; r.kept = m.kept; r.dups = m.dups; r.fixed = m.fixedNames; r.revived = m.revived; r.removed = m.stripped; r.heads = m.heads;
  return r;
}
static std::string Prefix(const std::string& text) {   // everything before the first block or comment between blocks
  for (const DropsSeg& s : DropsSegments(text)) if (s.kind) return text.substr(0, s.begin);
  return text;
}
static std::string Replace(std::string s, const std::string& what, const std::string& with) { size_t p = s.find(what); if (p != std::string::npos) s.replace(p, what.size(), with); return s; }
static std::string Block(const char* id) { return DefaultBlockText(DefaultBlocks().at(id)); }

// The append of 0.9.13's MigrateDrops (src/wm_drops.h at v0.9.13): every default block whose label=+family= pair or
// name= line is missing, under its header line, in the file's line ending.
static std::string Append0913(std::string text) {
  std::string def = kDefaultDrops, add; size_t pos = 0;
  while ((pos = def.find("[template]\n", pos)) != std::string::npos) {
    size_t end = def.find("\n[", pos + 11);
    std::string block = def.substr(pos, end == std::string::npos ? std::string::npos : end + 1 - pos);
    pos = end == std::string::npos ? def.size() : end + 1;
    size_t lp = block.find("label="), fp = block.find("family=");
    if (lp == std::string::npos || fp == std::string::npos) continue;
    std::string label = block.substr(lp + 6, block.find('\n', lp) - lp - 6), fam = block.substr(fp + 7, block.find('\n', fp) - fp - 7);
    if (text.find("label=" + label + "\nfamily=" + fam + "\n") != std::string::npos || text.find("label=" + label + "\r\nfamily=" + fam + "\r\n") != std::string::npos) continue;
    add += "\n" + block;
  }
  for (const char* head : { "[affix]\n", "[unique]\n" })
    for (pos = 0; (pos = def.find(head, pos)) != std::string::npos; ) {
      size_t end = def.find("\n[", pos + 8);
      std::string block = def.substr(pos, end == std::string::npos ? std::string::npos : end + 1 - pos);
      pos = end == std::string::npos ? def.size() : end + 1;
      size_t np = block.find("name="); if (np == std::string::npos) continue;   // the header's "[affix]" at a line end
      std::string name = block.substr(np + 5, block.find('\n', np) - np - 5);
      if (text.find("name=" + name + "\n") != std::string::npos || text.find("name=" + name + "\r\n") != std::string::npos) continue;
      add += "\n" + block;
    }
  if (add.empty()) return text;
  add = "\n# Guns, torpedoes, effects and Uniques added by BoatCrewWeaponMod 0.9.13 (new since this file was made). Set weight=0 to switch one off.\n" + add;
  return text + WithNewlines(add, FirstLineCrlf(text) ? "\r\n" : "\n");
}

static Run Report(const std::string& name, const std::string& text) {
  Run r = Migrate(text);
  int blocks = 0; for (const DropsSeg& s : DropsSegments(text)) blocks += s.kind > 0;
  printf("%s: %d blocks, %d removed\n", name.c_str(), blocks, r.removed);
  printf("  kept: %s\n", r.kept.empty() ? "(none)" : r.kept.c_str());
  if (!r.dups.empty()) printf("  duplicates: %s\n", r.dups.c_str());
  if (!r.revived.empty()) printf("  commented out, kept off: %s\n", r.revived.c_str());
  if (!r.fixed.empty()) printf("  updated first: %s\n", r.fixed.c_str());
  int notes = 0; for (const DropsSeg& s : DropsSegments(r.out)) notes += s.kind == -2;
  if (notes) printf("  comment runs between blocks kept: %d\n", notes);
  std::string nl = FirstLineCrlf(r.out) ? "\r\n" : "\n";
  CHECK(r.out.find(nl + "migrated=" + std::to_string(kMigrations) + nl) != std::string::npos, name + ": migrated=" + std::to_string(kMigrations) + " written");
  Run again = Migrate(r.out);
  CHECK(again.removed == 0 && again.out == r.out, name + ": a second run changes nothing");
  Run lf = Migrate(ToLf(text)), crlf = Migrate(ToCrlf(text));
  CHECK(lf.removed == crlf.removed && lf.kept == crlf.kept && lf.out == ToLf(crlf.out), name + ": LF and CRLF give the same result");
  return r;
}

int main(int argc, char** argv) {
  std::string dir = argc > 1 ? argv[1] : "D:\\Steam\\steamapps\\common\\Boat Crew\\BoatCrewMod";
  // The real files are the maintainer's old drops.ini copies; without them those cases are skipped.
  auto load = [&](const char* f) { std::string t; if (!ReadFile(dir + "\\" + f, t)) printf("%s: SKIPPED (not in %s)\n", f, dir.c_str()); return t; };
  std::string pointer = DROPS_DEFAULT_POINTER, mig = "migrated=" + std::to_string(kMigrations);

  // A row must come before any row that takes its newLine further, or a file at the oldest text stops halfway (and then
  // reads as the player's own block).
  for (size_t a = 0; a < sizeof kAffixLineUpdates / sizeof *kAffixLineUpdates; a++)
    for (size_t b = 0; b < a; b++) {
      const AffixLineUpdate &x = kAffixLineUpdates[a], &y = kAffixLineUpdates[b];
      if (x.oldLine && y.oldLine && !strcmp(x.name, y.name) && !strcmp(x.newLine, y.oldLine))
        CHECK(false, std::string("kAffixLineUpdates: the ") + x.name + " row to '" + x.newLine + "' must come before the row from it");
    }

  printf("-- real files\n");
  std::string live = load("drops.ini");
  if (!live.empty()) {
    Run r = Report("drops.ini", live);
    CHECK(r.kept.empty(), "drops.ini: nothing kept");
    for (const std::string& nl : { std::string("\n"), std::string("\r\n") }) {
      std::string in = WithNewlines(ToLf(live), nl), out = Migrate(in).out, which = std::string("drops.ini (") + (nl.size() == 1 ? "LF" : "CRLF") + "): ";
      if (in.find(nl + mig + nl) != std::string::npos) { CHECK(out == in, which + "already split, so unchanged"); continue; }
      std::string back = Replace(Replace(out, pointer + nl, ""), nl + mig + nl, nl + "migrated=26" + nl);
      CHECK(back == Prefix(in), which + "[drops] unchanged except the pointer line and migrated=");
    }
    CHECK(r.out.find(pointer) != std::string::npos, "drops.ini: pointer line added");
  }
  for (const char* f : { "drops.ini.bak-extraboat", "drops.ini.bak-boatclone" }) {
    std::string t = load(f); if (t.empty()) continue;
    Run r = Report(f, t);
    CHECK(r.kept.empty(), std::string(f) + ": nothing kept");
  }
  std::string broken = load("drops.ini.broken-2026-11-29");
  if (!broken.empty()) {
    Run r = Report("drops.ini.broken-2026-11-29", broken);
    CHECK(r.kept == "Eight Bells (changed)", "broken: only Eight Bells kept");
    size_t g = broken.find("[drops]#"); std::string glued = g == std::string::npos ? "" : broken.substr(g, broken.find('\n', g) + 1 - g);
    CHECK(!glued.empty() && r.out.find(glued) != std::string::npos, "broken: the glued [drops]# line survives verbatim");
  }
  for (const char* f : { "drops.ini.bak-options", "drops.ini.bak-killcam", "drops.ini.bak-uniques", "drops.ini.bak-shellspeed" }) {
    std::string t = load(f); if (t.empty()) continue;
    Run r = Report(f, t);
    // its Ferryman is the text from before the shell-speed fix (MuzzleVelocity), which the rows bring up to date
    if (!strcmp(f, "drops.ini.bak-shellspeed")) CHECK(r.kept.find("The Ferryman") == std::string::npos, "shellspeed: the old built-in Ferryman is removed");
  }

  printf("-- pack file names (SafeAssetName)\n");
  for (const char* bad : { "", "..\\x", "a/../b", "C:x", "x:stream", "\\x", "/x", "\\\\server\\share\\x" })
    CHECK(!SafeAssetName(bad), std::string("refused: '") + bad + "'");
  for (const char* ok : { "x", "sub/x", "sub\\x.obj", "packs\\big-guns\\models\\x" })
    CHECK(SafeAssetName(ok), std::string("allowed: '") + ok + "'");

  printf("-- synthetic cases\n");
  std::string def = kDefaultDrops, fresh = FreshDropsText(), slim26 = Replace(fresh, "\n" + mig + "\n", "\nmigrated=26\n");
  { std::string d = def, k, u; int h; StripDefaults(d, true, k, u, h);
    CHECK(d == def.substr(0, def.find("\n[template]") + 1), "the built-in text strips down to its header and [drops] (no comment at a block's end)"); }
  for (const std::string& nl : { std::string("\n"), std::string("\r\n") }) {
    std::string tag = nl.size() == 1 ? " (LF)" : " (CRLF)", f = WithNewlines(fresh, nl), s26 = WithNewlines(slim26, nl);
    // F: a fresh file is already up to date
    CHECK(f.find(nl + mig + nl) != std::string::npos, "fresh file has " + mig + tag);
    CHECK(Migrate(f).out == f, "fresh file: a start changes nothing" + tag);
    // A: after migration 27 a stock copy the player pasted in stays
    std::string stock = f + WithNewlines(Block("affix:Rapid") + "\n", nl);
    CHECK(Migrate(stock).out == stock, "a pasted stock copy survives later starts" + tag);
    // A: a downgrade to 0.9.13 and back, with and without an own block
    std::string own = WithNewlines("[affix]\nname=Rapid\nkind=good\nroll=1.25-1.75\nweight=0\nmul.roundsPerMinute=$r\n", nl);
    for (const std::string& start : { f, f + own }) {
      std::string down = Append0913(start); Run r = Migrate(down);
      bool withOwn = start.size() > f.size();
      printf("downgrade model%s%s: %d removed, kept: %s\n", tag.c_str(), withOwn ? ", one own block" : "", r.removed, r.kept.empty() ? "(none)" : r.kept.c_str());
      CHECK(r.out == start, "downgrade model" + tag + (withOwn ? " with an own block" : "") + ": strips back to exactly the file before");
      CHECK(r.out.find("added by BoatCrewWeaponMod") == std::string::npos, "downgrade model" + tag + ": no head line left");
    }
    // A: an older version's text under its head line is recognised through every update row
    std::string hn = Replace(Block("unique:Hornet's Nest"), "line=80% chance a hit leaps to another ship, 20% less likely with each further leap (60% damage per leap)",
                             "line=80% of hits leap to another ship, and on (60% damage per leap)");
    std::string old = f + WithNewlines("\n# Guns, torpedoes, effects and Uniques added by BoatCrewWeaponMod 0.9.5 (new since this file was made). Set weight=0 to switch one off.\n\n" + hn + "\n", nl);
    Run ro = Migrate(old);
    CHECK(ro.removed == 1 && ro.out == f, "an old-text block re-appended under a head line is removed" + tag);
    // B: a player's comment between two removed blocks stays
    std::string withNote = s26 + WithNewlines(Block("affix:Rapid") + "\n\n# my note about Jammy\n\n" + Block("affix:Jammy") + "\n", nl);
    Run rb = Migrate(withNote);
    CHECK(rb.removed == 2 && rb.out == f + WithNewlines("# my note about Jammy\n\n", nl), "a comment between two removed blocks stays" + tag);
    // E: a commented-out built-in effect comes back as an active copy with weight=0
    std::string commented = s26 + WithNewlines("#[affix]\n#name=Rapid\n#kind=good\n#roll=1.25-1.75\n\n", nl);
    Run re = Migrate(commented);
    CHECK(re.revived == "Rapid", "commented-out Rapid is noticed" + tag);
    CHECK(re.out.find(WithNewlines("#roll=1.25-1.75\n[affix]\nname=Rapid\n", nl)) != std::string::npos && re.out.find(nl + "weight=0" + nl) != std::string::npos,
          "commented-out Rapid gets an active weight=0 copy under its comment lines" + tag);
    CHECK(Migrate(re.out).out == re.out, "commented-out Rapid: a second start changes nothing" + tag);
  }

  printf("-- [boat] blocks (BoatKey, ParseXtSpecs, BoatIdOk)\n");
  {
    std::vector<XtSpec> v; std::string sk;
    CHECK(ParseXtSpecs("Tub A:Left Turret:-1.5:0.9:-2; Tub B:-:0:0:0", v, sk) && v.size() == 1 && v[0].from == "Left Turret" && v[0].z == -2.0f && !sk.empty(),
          "slots: one good entry, a move ('-') skipped");
    v.clear(); sk.clear();
    CHECK(ParseXtSpecs("A:L:1:2:3;A:R:1:2:3;B:L:1:2:30;C:L:x:2:3;D:R:1:2:3:90", v, sk) && v.size() == 2 && v[1].name == "D",
          "slots: repeated name, out of range and bad number skipped; a 6th field is ignored");
    for (const char* ok : { "PT-109B", "PT-Brig", "abc", "X12345678901234567890123" }) CHECK(BoatIdOk(ok), std::string("id allowed: ") + ok);
    for (const char* bad : { "", "PT", "123", "PT 109", "PT_109", "PT-109`B", "X123456789012345678901234" }) CHECK(!BoatIdOk(bad), std::string("id refused: '") + bad + "'");
    BoatDef d; std::string msg;
    CHECK(BoatKey(d, "id", "PT-Brig", msg) == 1 && d.cls == "PT-Brig", "id set");
    CHECK(BoatKey(d, "id", "bad id", msg) == 2 && d.cls == "PT-Brig" && !msg.empty(), "a bad id is refused and the earlier one kept");
    CHECK(BoatKey(d, "donor", "PT-109", msg) == 1 && BoatBlockProblem(d).empty(), "id + donor is a usable block");
    CHECK(BoatKey(d, "hp", "2.5", msg) == 1 && d.hp == 2.5f, "hp 2.5");
    CHECK(BoatKey(d, "hp", "50", msg) == 2 && d.hp == 1.0f, "hp 50 is out of range: default 1");
    CHECK(BoatKey(d, "scale", "abc", msg) == 2 && d.scale == 1.0f, "scale abc: default 1");
    CHECK(BoatKey(d, "camera", "2.5", msg) == 1 && d.cam == 2.5f, "camera 2.5");
    CHECK(BoatKey(d, "camera", "0.1", msg) == 2 && d.cam == 0.0f, "camera 0.1: default 0 (follow scale)");
    CHECK(BoatKey(d, "overboard", "0.05", msg) == 1 && d.overboard == 0.05f, "overboard 0.05");
    CHECK(BoatKey(d, "overboard", "2", msg) == 2 && d.overboard == 1.0f, "overboard 2: default 1");
    CHECK(BoatKey(d, "model", "..\\evil", msg) == 2 && d.model.empty(), "model outside BoatCrewMod refused");
    CHECK(BoatKey(d, "model", "pirate_hull", msg) == 1 && d.model == "pirate_hull", "model set");
    CHECK(BoatKey(d, "slots", "Turret Port 1:Left Turret:-1.3:0.9:0.5;bad", msg) == 2 && d.slots.size() == 1, "slots: usable entries kept, the bad one named");
    CHECK(BoatKey(d, "grant", "1", msg) == 3 && !msg.empty(), "grant is read and ignored with a note");
    CHECK(BoatKey(d, "colour", "red", msg) == 0, "unknown key");
    BoatDef e; CHECK(!BoatBlockProblem(e).empty(), "a block without id is refused");
    e.cls = "pt-109"; e.donor = "PT-109"; CHECK(!BoatBlockProblem(e).empty(), "id equal to the donor (any case) is refused");
    CHECK(SameText("PT-109B", "pt-109b") && !SameText("PT-109B", "PT-109"), "SameText");
  }

  if (g_fails.empty()) { printf("ALL CHECKS PASSED\n"); return 0; }
  printf("%d CHECKS FAILED:\n", (int)g_fails.size());
  for (const std::string& f : g_fails) printf("  %s\n", f.c_str());
  return 1;
}
