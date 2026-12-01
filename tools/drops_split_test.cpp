// drops_split_test.cpp: runs the real drops.ini clean-out (src/wm_drops_text.h: UpdateBuiltinCopies, StripDefaults,
// AddDefaultsPointer) on real player files and checks what it keeps. It only reads the files; nothing is written.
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

struct Run { std::string out, kept, dups, fixed; int removed = 0; };
// What MigrateDrops does to the blocks (the numbered [drops] migrations only touch [drops] and are left out). done < 0:
// read migrated= from the file; a later start passes 26, the kMigrations MigrateDrops has written by then.
static Run Migrate(std::string text, int done = -1) {
  Run r; std::string nl = FirstLineCrlf(text) ? "\r\n" : "\n";
  UpdateBuiltinCopies(text, nl, done < 0 ? DropsMigrated(text, nl) : done, r.fixed);
  r.out = text; r.removed = StripDefaults(r.out, r.kept, r.dups);
  if (r.removed) AddDefaultsPointer(r.out, nl);
  return r;
}
static std::string Prefix(const std::string& text) {   // everything before the first gun/effect block
  for (const DropsSeg& s : DropsSegments(text)) if (s.kind) return text.substr(0, s.begin);
  return text;
}
static std::string Without(std::string s, const std::string& what) { size_t p = s.find(what); if (p != std::string::npos) s.erase(p, what.size()); return s; }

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
  int blocks = 0; for (const DropsSeg& s : DropsSegments(text)) blocks += s.kind != 0;
  printf("%s: %d blocks, %d removed\n", name.c_str(), blocks, r.removed);
  printf("  kept: %s\n", r.kept.empty() ? "(none)" : r.kept.c_str());
  if (!r.dups.empty()) printf("  duplicates: %s\n", r.dups.c_str());
  if (!r.fixed.empty()) printf("  updated first: %s\n", r.fixed.c_str());
  Run again = Migrate(r.out, 26);
  CHECK(again.removed == 0 && again.out == r.out && again.fixed.empty(), name + ": a second run changes nothing");
  Run lf = Migrate(ToLf(text)), crlf = Migrate(ToCrlf(text));
  CHECK(lf.removed == crlf.removed && lf.kept == crlf.kept && lf.out == ToLf(crlf.out), name + ": LF and CRLF give the same result");
  return r;
}

int main(int argc, char** argv) {
  std::string dir = argc > 1 ? argv[1] : "D:\\Steam\\steamapps\\common\\Boat Crew\\BoatCrewMod";
  auto load = [&](const char* f) { std::string t; if (!ReadFile(dir + "\\" + f, t)) { printf("%s: missing\n", f); g_fails.push_back(std::string(f) + " missing"); } return t; };
  std::string pointer = DROPS_DEFAULT_POINTER;

  // A row must come before any row that takes its newLine further, or a file at the oldest text stops halfway (and then
  // reads as the player's own block).
  for (size_t a = 0; a < sizeof kAffixLineUpdates / sizeof *kAffixLineUpdates; a++)
    for (size_t b = 0; b < a; b++) {
      const AffixLineUpdate &x = kAffixLineUpdates[a], &y = kAffixLineUpdates[b];
      if (x.oldLine && y.oldLine && !strcmp(x.name, y.name) && !strcmp(x.newLine, y.oldLine))
        CHECK(false, std::string("kAffixLineUpdates: the ") + x.name + " row to '" + x.newLine + "' must come before the row from it");
    }

  std::string live = load("drops.ini");
  if (!live.empty()) {
    Run r = Report("drops.ini", live);
    CHECK(r.kept.empty(), "drops.ini: nothing kept");
    CHECK(Without(r.out, pointer + "\n") == Prefix(live), "drops.ini: [drops] unchanged except the pointer line");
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

  // Downgrade to 0.9.13 and back: its re-appended defaults and their header go again.
  std::string def = kDefaultDrops, slim = def.substr(0, def.find("\n[template]") + 1);
  std::string own = "[affix]\nname=Rapid\nkind=good\nroll=1.25-1.75\nweight=0\nmul.roundsPerMinute=$r\n";
  for (const std::string& nl : { std::string("\n"), std::string("\r\n") }) {
    const char* tag = nl.size() == 1 ? "LF" : "CRLF";
    for (const std::string& start : { WithNewlines(slim, nl), WithNewlines(slim + own, nl) }) {
      std::string down = Append0913(start);
      Run r = Migrate(down, 26);   // the first start wrote migrated=26 into the slim file, and 0.9.13 leaves it
      bool withOwn = start.size() > WithNewlines(slim, nl).size();
      printf("downgrade model (%s%s): %d blocks appended, %d removed, kept: %s\n", tag, withOwn ? ", one own block" : "",
             (int)DropsSegments(down).size() - (int)DropsSegments(start).size(), r.removed, r.kept.empty() ? "(none)" : r.kept.c_str());
      CHECK(r.out == start, std::string("downgrade model ") + tag + (withOwn ? " with an own block" : "") + ": strips back to exactly the file before");
      CHECK(r.out.find("added by BoatCrewWeaponMod") == std::string::npos, std::string("downgrade model ") + tag + ": no header left");
    }
  }

  if (g_fails.empty()) { printf("ALL CHECKS PASSED\n"); return 0; }
  printf("%d CHECKS FAILED:\n", (int)g_fails.size());
  for (const std::string& f : g_fails) printf("  %s\n", f.c_str());
  return 1;
}
