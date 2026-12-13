// drops.ini text rules with no game calls (a fragment of weaponmod.cpp, included in order, not standalone; the offline
// test tools/drops_split_test.cpp includes it too, so keep it free of IL2CPP, logging and file access)
// migrated=N in [drops] records the numbered updates a file has had, so each applies once: a player who sets a value
// back to an old default, or deletes an added line, keeps it. 27 = the one-time removal of unchanged built-in copies.
static const int kMigrations = 27;
// model= and sound= values come from shared files (packs): only a name inside BoatCrewMod is allowed. No "..", no drive
// or stream ':', no leading slash (an absolute or network path). Sub-folders are fine. Used by AssetFile (wm_items.h).
static bool SafeAssetName(const std::string& v) {
  return !v.empty() && v.find("..") == std::string::npos && v.find(':') == std::string::npos && v[0] != '\\' && v[0] != '/';
}
// The file's own line ending, read from its first line. One CRLF line added to an LF file must not switch every search
// to CRLF: that once hid migrated=, re-ran every migration and glued the [drops] header to the next line.
static bool FirstLineCrlf(const std::string& t) { size_t f = t.find('\n'); return f != std::string::npos && f > 0 && t[f - 1] == '\r'; }
// migrated=N in [drops] (0 = none).
static int DropsMigrated(const std::string& text, const std::string& nl) {
  size_t mp = text.find(nl + "migrated="); return mp == std::string::npos ? 0 : atoi(text.c_str() + mp + nl.size() + 9);
}
// Writes migrated=n into [drops]: replaces the line, or adds it with its comment right under the header.
static void SetMigrated(std::string& text, const std::string& nl, int n) {
  size_t ds = text.find("[drops]"); if (ds == std::string::npos) return;
  size_t de = text.find(nl + "[", ds + 7); if (de == std::string::npos) de = text.size();
  std::string line = "migrated=" + std::to_string(n);
  size_t mp = text.find(nl + "migrated=", ds);
  if (mp != std::string::npos && mp < de) { size_t le = text.find(nl, mp + nl.size()); text.replace(mp + nl.size(), (le == std::string::npos ? text.size() : le) - mp - nl.size(), line); }
  else text.insert(ds + 7 + (text.compare(ds + 7, nl.size(), nl) == 0 ? nl.size() : 0),
                   "# migrated: which of the mod's built-in updates this file has had (set by the mod; leave it)" + nl + line + nl);
}
// A new drops.ini: the header and [drops] of kDefaultDrops (the built-in blocks are read from the DLL), already marked
// as having every update, so the next start runs none of them.
static std::string FreshDropsText() {
  std::string def = kDefaultDrops, t = def.substr(0, def.find("\n[template]") + 1);
  SetMigrated(t, "\n", kMigrations);
  return t;
}
// Brings old copies of built-in [affix] / [unique] text up to date, so StripDefaults can tell an untouched copy from an
// edit. A row with since=N skips files already at migrated=N (since=0: every launch, it only matches exact old text).
// done < 0 runs every row whatever its since, and the uses=6 rule. Adds each changed name to fixedNames.
static void UpdateBuiltinCopies(std::string& text, const std::string& nl, int done, std::string& fixedNames) {
  std::string def = kDefaultDrops;
  for (const AffixLineUpdate& u : kAffixLineUpdates) {
    if (u.since && u.since <= done) continue;
    size_t np = text.find(std::string("name=") + u.name + nl);
    if (np == std::string::npos || (np > 0 && text[np - 1] != '\n')) continue;
    size_t bs = text.rfind('[', np), be = text.find(nl + "[", np);
    if (bs == std::string::npos) bs = 0; if (be == std::string::npos) be = text.size();
    if (u.oldLine) {
      std::string ol = u.oldLine + nl;
      size_t lp = text.find(ol, np);
      if (lp == std::string::npos || lp >= be || text[lp - 1] != '\n') continue;   // edited by the player, or already new
      text.replace(lp, ol.size(), *u.newLine ? u.newLine + nl : std::string());   // an empty newLine deletes the line
    } else {
      std::string key = std::string(u.newLine).substr(0, strchr(u.newLine, '=') - u.newLine + 1);
      size_t kp = text.find(nl + key, bs);
      if (kp != std::string::npos && kp < be) continue;               // the affix already has that key
      text.insert(np + 5 + strlen(u.name) + nl.size(), u.newLine + nl);
    }
    fixedNames += std::string(u.name) + " ";
  }
  for (const UniqueBlockUpdate& u : kUniqueBlockUpdates) {
    if (u.since && u.since <= done) continue;
    std::string ob = WithNewlines(u.oldBlock, nl);
    size_t op = text.find(ob);
    if (op == std::string::npos || (op > 0 && text[op - 1] != '\n')) continue;   // edited by the player, or already new
    std::string head = std::string("[unique]\nname=") + u.name + "\n";
    size_t dp = def.find(head); if (dp == std::string::npos) continue;
    size_t de = def.find("\n[", dp + head.size());
    std::string nb = def.substr(dp, de == std::string::npos ? std::string::npos : de + 1 - dp);
    while (nb.size() > 1 && nb[nb.size() - 1] == '\n' && nb[nb.size() - 2] == '\n') nb.pop_back();   // the old block had no blank line
    text.replace(op, ob.size(), WithNewlines(nb, nl));
    fixedNames += std::string(u.name) + " ";
  }
  if (done < 24 && (done < 0 || text.find("[drops]") != std::string::npos)) {   // the migration-24 balance pass: Uniques last 8 missions, not 6
    int nu = 0;
    for (size_t up = text.find("[unique]" + nl); up != std::string::npos; up = text.find("[unique]" + nl, up + 8)) {
      size_t ue = text.find(nl + "[", up + 8); if (ue == std::string::npos) ue = text.size();
      size_t lp = text.find(nl + "uses=6" + nl, up);
      if (lp != std::string::npos && lp < ue) { text.replace(lp + nl.size(), 6, "uses=8"); nu++; }
    }
    if (nu) fixedNames += "uses(" + std::to_string(nu) + " uniques) ";
  }
}

// One piece of a drops.ini. kind 1 [template], 2 [affix], 3 [unique]; 0 text that is not a block (the header comment,
// [drops], an unknown section); -1 a head line an older version wrote above blocks it appended, with the comment lines
// right under it; -2 other comment lines between blocks (the player's: never removed). Blank lines stay with the piece
// above them. Blocks are compared by their key lines, read as ReadDropsText reads them: blank, '#' and ';' lines left
// out, key and value trimmed, the last name= / label= / family= counting. appended: the block comes after a head line.
struct DropsSeg { size_t begin = 0, end = 0; int kind = 0; bool appended = false; std::string name, label, family, text; std::vector<std::string> keys; };
static const char* kDropsAppendHeads[] = { "# Guns, torpedoes, effects and Uniques added by BoatCrewWeaponMod",
                                           "# Guns and effects added by BoatCrewWeaponMod", "# Uniques: rare hand-made" };
static bool IsAppendHead(const std::string& t) {
  for (const char* h : kDropsAppendHeads) if (t.compare(0, strlen(h), h) == 0) return true;
  return false;
}
static bool IsCommentLine(const std::string& t) { return !t.empty() && (t[0] == '#' || t[0] == ';'); }
static std::vector<DropsSeg> DropsSegments(const std::string& text) {
  struct Line { size_t b, e; std::string t; };
  std::vector<Line> lines;
  for (size_t ls = 0; ls < text.size(); ) {
    size_t le = text.find('\n', ls); le = le == std::string::npos ? text.size() : le + 1;
    lines.push_back({ ls, le, Trim(text.substr(ls, le - ls)) }); ls = le;
  }
  std::vector<DropsSeg> segs(1); bool underHead = false;
  auto start = [&](size_t at, int kind) {
    segs.back().end = at; segs.emplace_back(); segs.back().begin = at; segs.back().kind = kind;
    if (kind == -1) underHead = true; else if (kind == 0) underHead = false;
    segs.back().appended = kind > 0 && underHead;
  };
  for (size_t i = 0; i < lines.size(); i++) {
    const std::string& t = lines[i].t;
    if (t.empty()) continue;
    if (t[0] == '[') { start(lines[i].b, t == "[template]" ? 1 : t == "[affix]" ? 2 : t == "[unique]" ? 3 : 0); continue; }
    if (IsCommentLine(t)) {
      size_t j = i; while (j < lines.size() && (lines[j].t.empty() || IsCommentLine(lines[j].t))) j++;
      if (segs.back().kind > 0 && j < lines.size() && lines[j].t[0] != '[') { i = j - 1; continue; }   // a comment inside a block
      for (size_t k = i; k < j; k++) {                                // comments between blocks, or in [drops] and the header
        const std::string& c = lines[k].t; bool afterBlank = k > 0 && lines[k - 1].t.empty();
        if (c.empty()) continue;
        if (IsAppendHead(c)) start(afterBlank ? lines[k - 1].b : lines[k].b, -1);   // with the blank line its writer put above it
        else if (segs.back().kind > 0 || (segs.back().kind == -1 && afterBlank)) start(lines[k].b, -2);
      }
      i = j - 1; continue;
    }
    DropsSeg& s = segs.back(); size_t eq = t.find('=');
    if (s.kind > 0 && eq != std::string::npos) {
      std::string k = Trim(t.substr(0, eq)), v = Trim(t.substr(eq + 1));
      s.keys.push_back(k + "=" + v);
      if (k == "name") s.name = v; else if (k == "label") s.label = v; else if (k == "family") s.family = v; else if (k == "text") s.text = v;
    }
  }
  segs.back().end = text.size();
  for (DropsSeg& s : segs)   // by key name only: the updates insert keys under name=, but repeated keys (line=) keep their order
    std::stable_sort(s.keys.begin(), s.keys.end(), [](const std::string& a, const std::string& b) { return a.substr(0, a.find('=')) < b.substr(0, b.find('=')); });
  return segs;
}
// "affix:Rapid", "template:Lewis (Tub Turret)": what a block replaces when it is read.
static std::string DropsSegId(const DropsSeg& s) {
  static const char* kinds[] = { "", "template:", "affix:", "unique:" };
  return kinds[s.kind] + (s.kind == 1 ? s.label + " (" + s.family + ")" : s.name);
}
static const std::map<std::string, DropsSeg>& DefaultBlocks() {
  static std::map<std::string, DropsSeg> m;
  if (m.empty()) for (const DropsSeg& s : DropsSegments(kDefaultDrops)) if (s.kind > 0) m[DropsSegId(s)] = s;
  return m;
}
// A built-in block as kDefaultDrops has it, without the blank lines after it.
static std::string DefaultBlockText(const DropsSeg& s) {
  static const std::string def = kDefaultDrops;
  std::string b = def.substr(s.begin, s.end - s.begin);
  while (b.size() > 1 && b[b.size() - 1] == '\n' && b[b.size() - 2] == '\n') b.pop_back();
  return b;
}
// Removes [template] / [affix] / [unique] blocks that equal the built-in block of the same kind and identity, or an
// untouched copy of a kRetiredAffixes effect. all = false looks only at blocks under a head line, which an older version
// appended after a downgrade; those are compared after every update row, so text from any older version is recognised.
// Head lines go when all is set or when the block below them goes. Player comments always stay.
// Returns the blocks removed (heads counts head lines); kept lists the player's own blocks ("Rapid (changed), Foo (new)"),
// dups the identities that appear more than once among them (the last one counts when read).
// shortcut: no old-text table for templates; add one when a shipped template line first changes.
static int StripDefaults(std::string& text, bool all, std::string& kept, std::string& dups, int& heads) {
  const auto& defs = DefaultBlocks();
  std::vector<DropsSeg> segs = DropsSegments(text);
  std::vector<bool> drop(segs.size(), false);
  std::set<std::string> seen; int removed = 0;
  for (size_t i = 0; i < segs.size(); i++) {
    const DropsSeg& s = segs[i];
    if (s.kind <= 0) continue;
    std::string id = DropsSegId(s); auto d = defs.find(id);
    if (all || s.appended) {
      DropsSeg c = s;
      if (s.appended) {                                               // bring an old version's text up to date first
        std::string one = text.substr(s.begin, s.end - s.begin), unused;
        UpdateBuiltinCopies(one, FirstLineCrlf(one) ? "\r\n" : "\n", -1, unused);
        for (const DropsSeg& u : DropsSegments(one)) if (u.kind > 0) c = u;
      }
      bool same = d != defs.end() && d->second.keys == c.keys;
      if (s.kind == 2 && d == defs.end())
        for (auto& r : kRetiredAffixes) if (c.name == r[0] && c.text == r[1]) same = true;
      if (same) { drop[i] = true; removed++; continue; }
    }
    std::string shown = id.substr(id.find(':') + 1); if (shown.empty() || shown == " ()") shown = "a block with no name";
    kept += (kept.empty() ? "" : ", ") + shown + (d == defs.end() ? " (new)" : " (changed)");
    if (!seen.insert(id).second) dups += (dups.empty() ? "" : ", ") + shown;
  }
  heads = 0;
  for (size_t i = 0; i < segs.size(); i++) {
    if (segs[i].kind != -1) continue;
    size_t n = i + 1; while (n < segs.size() && segs[n].kind < 0) n++;
    if (all || n == segs.size() || segs[n].kind == 0 || drop[n]) { drop[i] = true; heads++; }
  }
  if (!removed && !heads) return 0;
  std::string out;
  for (size_t i = 0; i < segs.size(); i++) if (!drop[i]) out.append(text, segs[i].begin, segs[i].end - segs[i].begin);
  text = out;
  return removed;
}
// Before this split, a built-in [affix] / [unique] whose block was commented out stayed off (the mod found its '#name='
// line and added nothing). Such a name, inside a run of comment lines that also has the commented header, gets an active
// copy of the built-in block with weight=0 right under the run. Names are added to revived.
static void RestoreCommentedOut(std::string& text, const std::string& nl, std::string& revived) {
  std::set<std::string> active;
  for (const DropsSeg& s : DropsSegments(text)) if (s.kind > 0) active.insert(DropsSegId(s));
  const auto& defs = DefaultBlocks();
  std::vector<std::pair<size_t, std::string>> adds;
  int kind = 0; std::string pend, names;
  for (size_t ls = 0; ; ) {
    bool eof = ls >= text.size();
    size_t le = eof ? ls : text.find('\n', ls); le = eof ? ls : (le == std::string::npos ? text.size() : le + 1);
    std::string t = eof ? std::string() : Trim(text.substr(ls, le - ls));
    if (IsCommentLine(t)) {
      size_t c = t.find_first_not_of("#; \t"); std::string u = c == std::string::npos ? std::string() : t.substr(c);
      if (u == "[affix]") kind = 2; else if (u == "[unique]") kind = 3; else if (!u.empty() && u[0] == '[') kind = 0;
      else if (kind && u.compare(0, 5, "name=") == 0) {
        std::string id = std::string(kind == 2 ? "affix:" : "unique:") + Trim(u.substr(5)); auto d = defs.find(id);
        if (d != defs.end() && active.insert(id).second) {
          std::string b = DefaultBlockText(d->second), w = "\nweight=";
          size_t wp = b.find(w);
          if (wp != std::string::npos) b.replace(wp + w.size(), b.find('\n', wp + 1) - wp - w.size(), "0");
          else { size_t np = b.find("\nname="); b.insert(b.find('\n', np + 1) + 1, "weight=0\n"); }
          names += (names.empty() ? "" : ", ") + d->second.name; pend += WithNewlines(b, nl);
        }
      }
    } else {                                                          // a run of comment lines ends here: the copies go under it
      if (!pend.empty()) adds.push_back({ ls, (ls > 0 && text[ls - 1] != '\n' ? nl : std::string()) + pend });
      pend.clear(); kind = 0;
    }
    if (eof) break;
    ls = le;
  }
  for (size_t i = adds.size(); i-- > 0; ) text.insert(adds[i].first, adds[i].second);
  revived += names;
}
// After a clean-out: the one-line pointer to drops.default.ini, above [drops], unless the file mentions it already.
static void AddDefaultsPointer(std::string& text, const std::string& nl) {
  if (text.find("drops.default.ini") != std::string::npos) return;
  size_t at = text.find("[drops]");
  while (at != std::string::npos && at > 0 && text[at - 1] != '\n') at = text.find("[drops]", at + 7);
  text.insert(at == std::string::npos ? 0 : at, DROPS_DEFAULT_POINTER + nl);
}

struct DropsMigration { std::string fixedNames, kept, dups, revived, notes; int stripped = 0, heads = 0; };
// Everything MigrateDrops does to the text. strip = false leaves out migration 27 (the one-time removal of unchanged
// built-in copies, used when no backup could be made) and records migrated=26 at most, so it runs at a later start.
// From migrated=27 on, only blocks an older version appended under its head line are removed.
static void MigrateDropsText(std::string& text, bool strip, DropsMigration& m) {
  std::string nl = FirstLineCrlf(text) ? "\r\n" : "\n";
  std::string& fixedNames = m.fixedNames;
  int done = DropsMigrated(text, nl);
  UpdateBuiltinCopies(text, nl, done, fixedNames);
  // [drops] settings whose defaults changed with the 2026-10-29 buff: a line still at the old default takes the new one,
  // and effect_counts / drawback_chance are written above uses= so they can be found. Only inside [drops]: the Lazarus
  // unique also has a uses=3 line.
  static const char* kDropsLineUpdates[][2] = { { "uses=3", "uses=4" }, { "unique_chance=0.02", "unique_chance=0.04" },
                                                { "unique_crate_chance=0.02,0.05,0.12", "unique_crate_chance=0.04,0.10,0.20" } };
  auto dropsEnd = [&](size_t ds) { size_t e = text.find(nl + "[", ds + 7); return e == std::string::npos ? text.size() : e; };
  size_t ds = text.find("[drops]");
  if (ds != std::string::npos && done < 1) {
    for (auto& u : kDropsLineUpdates) {
      std::string ol = nl + u[0] + nl; size_t lp = text.find(ol, ds);
      if (lp == std::string::npos || lp >= dropsEnd(ds)) continue;
      text.replace(lp, ol.size(), nl + u[1] + nl);
      fixedNames += std::string(u[0], strchr(u[0], '=') - u[0]) + " ";
    }
    size_t de = dropsEnd(ds), ec = text.find(nl + "effect_counts=", ds);
    if (ec == std::string::npos || ec >= de) {
      size_t at = text.find(nl + "# uses:", ds); if (at == std::string::npos || at >= de) at = text.find(nl + "uses=", ds);
      if (at != std::string::npos && at < de) {
        text.insert(at + nl.size(), "# effect_counts: odds of 1, 2 and 3 effects on a found gun (Common, Uncommon, Rare)" + nl + "effect_counts=35,45,20" + nl +
                    "# drawback_chance: odds of one drawback ON TOP of the effects; the good effects then roll in the top half of their range" + nl + "drawback_chance=0.15" + nl);
        fixedNames += "effect_counts drawback_chance ";
      }
    }
  }
  if (ds != std::string::npos && done < 3) {                           // the co-op switches, above debug=
    size_t de = dropsEnd(ds), cg = text.find(nl + "coop_guns=", ds);
    if (cg == std::string::npos || cg >= de) {
      size_t at = text.find(nl + "# debug=1", ds); if (at == std::string::npos || at >= de) at = de;
      std::string block, def = kDefaultDrops; size_t a = def.find("# Co-op ("), b = def.find("# debug=1", a);
      if (a != std::string::npos && b != std::string::npos) block = def.substr(a, b - a);
      block = WithNewlines(block, nl);
      text.insert(at + (at < text.size() ? nl.size() : 0), at < text.size() ? block : nl + block);
      fixedNames += "coop_guns coop_elites coop_visuals coop_helpers ";
    }
  }
  if (ds != std::string::npos && done < 5) {                           // worn-out guns give their tier's material
    std::string ol = nl + "# Crates. Scrapping a gun gives Scrap Iron (Common), Brass (Uncommon) or Gunmetal (Rare); a worn-out gun gives 1 Scrap Iron." + nl;
    size_t lp = text.find(ol, ds);
    if (lp != std::string::npos && lp < dropsEnd(ds)) {
      text.replace(lp, ol.size(), nl + "# Crates. Scrapping a gun gives Scrap Iron (Common), Brass (Uncommon) or Gunmetal (Rare, 2 for a Unique); a worn-out" + nl + "# gun gives the same." + nl);
      fixedNames += "worn-out note ";
    }
  }
  if (ds != std::string::npos && done < 6) {                           // loot grid 6x6 -> 8x8
    for (auto& u : { std::make_pair("loot_cols=6", "loot_cols=8"), std::make_pair("loot_rows=6", "loot_rows=8") }) {
      std::string ol = nl + u.first + nl; size_t lp = text.find(ol, ds);
      if (lp == std::string::npos || lp >= dropsEnd(ds)) continue;
      text.replace(lp, ol.size(), nl + u.second + nl);
      fixedNames += std::string(u.first, strchr(u.first, '=') - u.first) + " ";
    }
  }
  if (ds != std::string::npos && done < 8) {                           // the torpedo kill cam, above the co-op lines
    size_t de = dropsEnd(ds), kp = text.find(nl + "killcam=", ds);
    if (kp == std::string::npos || kp >= de) {
      size_t at = text.find(nl + "# Co-op (", ds); if (at == std::string::npos || at >= de) at = text.find(nl + "# debug=1", ds);
      if (at == std::string::npos || at >= de) at = de;
      std::string block, def = kDefaultDrops; size_t a = def.find("# killcam:"), b = def.find("# Co-op (", a);
      if (a != std::string::npos && b != std::string::npos) block = def.substr(a, b - a);
      block = WithNewlines(block, nl);
      text.insert(at + (at < text.size() ? nl.size() : 0), at < text.size() ? block : nl + block);
      fixedNames += "killcam killcam_cooldown killcam_slow chomp_volume crew_tracers crew_marker crew_aim_line ";
    }
  }
  if (ds != std::string::npos && done < 10) {                          // the crew weapon looks, above the co-op lines
    size_t de = dropsEnd(ds), cp = text.find(nl + "crew_tracers=", ds);
    if (cp == std::string::npos || cp >= de) {
      size_t at = text.find(nl + "# Co-op (", ds); if (at == std::string::npos || at >= de) at = text.find(nl + "# debug=1", ds);
      if (at == std::string::npos || at >= de) at = de;
      std::string block, def = kDefaultDrops; size_t a = def.find("# crew_tracers:"), b = def.find("# Co-op (", a);
      if (a != std::string::npos && b != std::string::npos) block = def.substr(a, b - a);
      block = WithNewlines(block, nl);
      text.insert(at + (at < text.size() ? nl.size() : 0), at < text.size() ? block : nl + block);
      fixedNames += "crew_tracers crew_marker crew_aim_line ";
    }
  }
  if (ds != std::string::npos && done < 11) {                          // fewer, better drops and the loot keys (0.9.1)
    for (auto& u : { std::make_pair("chance=1.0", "chance=0.4"), std::make_pair("effect_counts=35,45,20", "effect_counts=20,50,30") }) {
      std::string ol = nl + u.first + nl; size_t lp = text.find(ol, ds);   // only a line still at the old default
      if (lp == std::string::npos || lp >= dropsEnd(ds)) continue;
      text.replace(lp, ol.size(), nl + u.second + nl);
      fixedNames += std::string(u.first, strchr(u.first, '=') - u.first) + " ";
    }
    size_t de = dropsEnd(ds), tp = text.find(nl + "torpedo_share=", ds);
    if (tp == std::string::npos || tp >= de) {
      size_t at = text.find(nl + "# Crates.", ds); if (at == std::string::npos || at >= de) at = text.find(nl + "# killcam:", ds);
      if (at == std::string::npos || at >= de) at = text.find(nl + "# debug=1", ds);
      if (at == std::string::npos || at >= de) at = de;
      std::string block, def = kDefaultDrops; size_t a = def.find("# torpedo_share:"), b = def.find("# Crates.", a);
      if (a != std::string::npos && b != std::string::npos) block = def.substr(a, b - a);
      block = WithNewlines(block, nl);
      text.insert(at + (at < text.size() ? nl.size() : 0), at < text.size() ? block : nl + block);
      fixedNames += "torpedo_share auto_scrap ";
    }
    de = dropsEnd(ds); size_t cv = text.find(nl + "chomp_volume=", ds);   // the crew build's default had no chomp_volume line
    if (cv == std::string::npos || cv >= de) {
      size_t at = text.find(nl + "# crew_tracers:", ds); if (at == std::string::npos || at >= de) at = text.find(nl + "# Co-op (", ds);
      if (at == std::string::npos || at >= de) at = text.find(nl + "# debug=1", ds);
      if (at == std::string::npos || at >= de) at = de;
      std::string block, def = kDefaultDrops; size_t a = def.find("# chomp_volume:"), b = def.find("# crew_tracers:", a);
      if (a != std::string::npos && b != std::string::npos) block = def.substr(a, b - a);
      block = WithNewlines(block, nl);
      if (!block.empty()) { text.insert(at + (at < text.size() ? nl.size() : 0), at < text.size() ? block : nl + block); fixedNames += "chomp_volume "; }
    }
  }
  if (ds != std::string::npos && done < 12) {                          // paint schemes, under cosmetic_chance
    size_t de = dropsEnd(ds), pp = text.find(nl + "paint_chance=", ds);
    if (pp == std::string::npos || pp >= de) {
      size_t at = text.find(nl + "cosmetic_chance=", ds);
      if (at != std::string::npos && at < de) { at = text.find(nl, at + nl.size()); if (at == std::string::npos || at > de) at = de; }
      else { at = text.find(nl + "# effect_counts:", ds); if (at == std::string::npos || at >= de) at = text.find(nl + "# debug=1", ds); if (at == std::string::npos || at >= de) at = de; }
      std::string block, def = kDefaultDrops; size_t a = def.find("# paint_chance:"), b = def.find("# effect_counts:", a);
      if (a != std::string::npos && b != std::string::npos) block = def.substr(a, b - a);
      block = WithNewlines(block, nl);
      text.insert(at + (at < text.size() ? nl.size() : 0), at < text.size() ? block : nl + block);
      fixedNames += "paint_chance ";
    }
  }
  if (ds != std::string::npos && done < 14) {                          // the 0.9.2 keys: co-op torpedoes under coop_helpers=, effect_streaks, barrel_smoke
    size_t de = dropsEnd(ds), tp = text.find(nl + "coop_torpedoes=", ds);   // migration 3 copies the whole co-op block, this key too
    if (tp == std::string::npos || tp >= de) {
      size_t at = text.find(nl + "coop_helpers=", ds);
      if (at != std::string::npos && at < de) { at = text.find(nl, at + nl.size()); if (at == std::string::npos || at > de) at = de; }
      else { at = text.find(nl + "# debug=1", ds); if (at == std::string::npos || at >= de) at = de; }
      std::string block, def = kDefaultDrops; size_t a = def.find("# coop_torpedoes:"), b = def.find("# debug=1", a);
      if (a != std::string::npos && b != std::string::npos) block = def.substr(a, b - a);
      block = WithNewlines(block, nl);
      if (!block.empty()) { text.insert(at + (at < text.size() ? nl.size() : 0), at < text.size() ? block : nl + block); fixedNames += "coop_torpedoes "; }
    }
    de = dropsEnd(ds); size_t sp = text.find(nl + "effect_streaks=", ds);   // heal and chain streaks, above the co-op lines (files older
    if (sp == std::string::npos || sp >= de) {                         // than migration 9 or 10 already got them from those blocks)
      size_t at = text.find(nl + "# Co-op (", ds); if (at == std::string::npos || at >= de) at = text.find(nl + "# debug=1", ds);
      if (at == std::string::npos || at >= de) at = de;
      const char* last = "effect_streaks=1\n";                         // the block ends with its key's line
      std::string block, def = kDefaultDrops; size_t a = def.find("# effect_streaks:"), b = def.find(last, a);
      if (a != std::string::npos && b != std::string::npos) block = def.substr(a, b + strlen(last) - a);
      block = WithNewlines(block, nl);
      if (!block.empty()) { text.insert(at + (at < text.size() ? nl.size() : 0), at < text.size() ? block : nl + block); fixedNames += "effect_streaks "; }
    }
    de = dropsEnd(ds); size_t bp = text.find(nl + "barrel_smoke=", ds);    // smoking barrels, after effect_streaks (files older than
    if (bp == std::string::npos || bp >= de) {                         // migration 10 already got them from that block)
      size_t at = text.find(nl + "# Co-op (", ds); if (at == std::string::npos || at >= de) at = text.find(nl + "# debug=1", ds);
      if (at == std::string::npos || at >= de) at = de;
      const char* last = "barrel_smoke_seconds=4\n";                   // the block ends with its last key's line
      std::string block, def = kDefaultDrops; size_t a = def.find("# barrel_smoke:"), b = def.find(last, a);
      if (a != std::string::npos && b != std::string::npos) block = def.substr(a, b + strlen(last) - a);
      block = WithNewlines(block, nl);
      if (!block.empty()) { text.insert(at + (at < text.size() ? nl.size() : 0), at < text.size() ? block : nl + block); fixedNames += "barrel_smoke barrel_smoke_after barrel_smoke_seconds "; }
    }
  }
  if (ds != std::string::npos && done < 15) {                          // female crew (0.9.3-dev), above the co-op lines (migrations 8
    size_t de = dropsEnd(ds), fp = text.find(nl + "female_crew=", ds);  // and 10 copy ranges that now hold it, hence the check)
    if (fp == std::string::npos || fp >= de) {
      size_t at = text.find(nl + "# Co-op (", ds); if (at == std::string::npos || at >= de) at = text.find(nl + "# debug=1", ds);
      if (at == std::string::npos || at >= de) at = de;
      std::string block, def = kDefaultDrops; size_t a = def.find("# female_crew:");   // the block ends with its key's line, found
      size_t b = a == std::string::npos ? a : def.find("\nfemale_crew=", a);           // by the key, so a new default value keeps it
      size_t e = b == std::string::npos ? b : def.find('\n', b + 1);
      if (e != std::string::npos) block = def.substr(a, e + 1 - a);
      else m.notes += "the female_crew block is missing from the default drops.ini; not added. ";
      block = WithNewlines(block, nl);
      if (!block.empty()) { text.insert(at + (at < text.size() ? nl.size() : 0), at < text.size() ? block : nl + block); fixedNames += "female_crew "; }
    }
  }
  if (ds != std::string::npos && done < 16) {                          // female crew phase 2: default 100 -> 25, only while the line is
    size_t de = dropsEnd(ds);                                          // still the old default (a value the player set stays); the old
    auto conv = [&](const std::string& b) { return WithNewlines(b, nl); };
    std::string oldBlock = conv("# female_crew: percent of crew members who are women (test): their own hair, no beard or pipe and a female figure that\n"
                                "# the clothes follow. 100 = all of them, 0 = stock figures and hair (beards and pipes\n"
                                "# taken from women stay off in the save). Picked from the name, so saves and co-op players with the mod agree\n"
                                "female_crew=100\n");
    size_t op = text.find(oldBlock, ds);                               // comment is replaced too while it is untouched
    std::string def = kDefaultDrops; size_t a = def.find("# female_crew:"), b = a == std::string::npos ? a : def.find("\nfemale_crew=", a);
    size_t e = b == std::string::npos ? b : def.find('\n', b + 1);
    if (op != std::string::npos && op < de && e != std::string::npos && (op == 0 || text[op - 1] == '\n')) {
      text.replace(op, oldBlock.size(), conv(def.substr(a, e + 1 - a))); fixedNames += "female_crew(25) ";
    } else {
      size_t lp = text.find(nl + "female_crew=100", ds), le = lp == std::string::npos ? lp : lp + nl.size() + 15;
      if (lp != std::string::npos && lp < de && (le == text.size() || text.compare(le, nl.size(), nl) == 0)) {
        text.replace(lp + nl.size(), 15, "female_crew=25"); fixedNames += "female_crew(25) ";
      }
    }
  }
  if (ds != std::string::npos && done < 17) {                          // no_females, right after the female_crew line
    size_t de = dropsEnd(ds), np = text.find(nl + "no_females=", ds);
    if (np == std::string::npos || np >= de) {
      size_t at = text.find(nl + "female_crew=", ds);
      if (at != std::string::npos && at < de) { at = text.find(nl, at + nl.size()); if (at == std::string::npos || at > de) at = de; }
      else { at = text.find(nl + "# Co-op (", ds); if (at == std::string::npos || at >= de) at = text.find(nl + "# debug=1", ds); if (at == std::string::npos || at >= de) at = de; }
      const char* last = "no_females=0\n";                             // the block ends with its key's line
      std::string block, def = kDefaultDrops; size_t a = def.find("# no_females"), b = a == std::string::npos ? a : def.find(last, a);
      if (a != std::string::npos && b != std::string::npos) block = def.substr(a, b + strlen(last) - a);
      else m.notes += "the no_females block is missing from the default drops.ini; not added. ";
      block = WithNewlines(block, nl);
      if (!block.empty()) { text.insert(at + (at < text.size() ? nl.size() : 0), at < text.size() ? block : nl + block); fixedNames += "no_females "; }
    }
  }
  if (ds != std::string::npos && done < 18) {                          // female_crew help: genders are stored;
    size_t de = dropsEnd(ds);                                          // only the comment, only while untouched, the value stays
    auto conv = [&](const std::string& b) { return WithNewlines(b, nl); };
    std::string oldC = conv("# female_crew: percent of crew members who are women: their own hair, no beard or pipe and a female figure that the\n"
                            "# clothes follow. New women get women's first names. Crew you already have keep their names; the percent picks which of\n"
                            "# them are women. Enemy crews too. 0 = stock figures, hair and names (beards and pipes taken from women stay off in the\n"
                            "# save). Picked from the name, so saves agree; co-op players need the mod and the same percent\n");
    std::string def = kDefaultDrops; size_t a = def.find("# female_crew:"), b = a == std::string::npos ? a : def.find("\nfemale_crew=", a);
    size_t op = text.find(oldC, ds);
    if (op != std::string::npos && op < de && b != std::string::npos && (op == 0 || text[op - 1] == '\n')) {
      text.replace(op, oldC.size(), conv(def.substr(a, b + 1 - a))); fixedNames += "female_crew(help) ";
    }
  }
  if (ds != std::string::npos && done < 19) {                          // utility gear: smoke_seconds and raft_speed, above
    size_t de = dropsEnd(ds), sp = text.find(nl + "smoke_seconds=", ds);   // crew_tracers (migration 11's chomp_volume block holds them)
    if (sp == std::string::npos || sp >= de) {
      size_t at = text.find(nl + "# crew_tracers:", ds); if (at == std::string::npos || at >= de) at = text.find(nl + "# Co-op (", ds);
      if (at == std::string::npos || at >= de) at = text.find(nl + "# debug=1", ds);
      if (at == std::string::npos || at >= de) at = de;
      const char* last = "raft_speed=8\n";                             // the block ends with its last key's line
      std::string block, def = kDefaultDrops; size_t a = def.find("# smoke_seconds:"), b = a == std::string::npos ? a : def.find(last, a);
      if (a != std::string::npos && b != std::string::npos) block = def.substr(a, b + strlen(last) - a);
      block = WithNewlines(block, nl);
      if (!block.empty()) { text.insert(at + (at < text.size() ? nl.size() : 0), at < text.size() ? block : nl + block); fixedNames += "smoke_seconds raft_speed "; }
    }
  }
  if (ds != std::string::npos && done < 20) {                          // the talking crew: crew_talk and crew_chatter, above
    size_t de = dropsEnd(ds), sp = text.find(nl + "crew_talk=", ds);   // effect_streaks
    if (sp == std::string::npos || sp >= de) {
      size_t at = text.find(nl + "# effect_streaks:", ds); if (at == std::string::npos || at >= de) at = text.find(nl + "# Co-op (", ds);
      if (at == std::string::npos || at >= de) at = text.find(nl + "# debug=1", ds);
      if (at == std::string::npos || at >= de) at = de;
      const char* last = "crew_chatter=1\n";
      std::string block, def = kDefaultDrops; size_t a = def.find("# crew_talk:"), b = a == std::string::npos ? a : def.find(last, a);
      if (a != std::string::npos && b != std::string::npos) block = def.substr(a, b + strlen(last) - a);
      block = WithNewlines(block, nl);
      if (!block.empty()) { text.insert(at + (at < text.size() ? nl.size() : 0), at < text.size() ? block : nl + block); fixedNames += "crew_talk crew_chatter "; }
    }
  }
  if (ds != std::string::npos && done < 21) {                          // the newsreel switch, above the co-op block
    size_t de = dropsEnd(ds), sp = text.find(nl + "newsreel=", ds);
    if (sp == std::string::npos || sp >= de) {
      size_t at = text.find(nl + "# Co-op (", ds); if (at == std::string::npos || at >= de) at = text.find(nl + "# debug=1", ds);
      if (at == std::string::npos || at >= de) at = de;
      const char* last = "newsreel_keep=10\n";
      std::string block, def = kDefaultDrops; size_t a = def.find("# newsreel:"), b = a == std::string::npos ? a : def.find(last, a);
      if (a != std::string::npos && b != std::string::npos) block = def.substr(a, b + strlen(last) - a);
      block = WithNewlines(block, nl);
      if (!block.empty()) { text.insert(at + (at < text.size() ? nl.size() : 0), at < text.size() ? block : nl + block); fixedNames += "newsreel newsreel_keep "; }
    }
  }
  if (ds != std::string::npos && done < 22) {                          // mod_gun_share (0.9.6), under side_grades=
    size_t de = dropsEnd(ds), sp = text.find(nl + "mod_gun_share=", ds);
    if (sp == std::string::npos || sp >= de) {
      size_t at = text.find(nl + "side_grades=", ds);
      if (at != std::string::npos && at < de) { size_t le = text.find(nl, at + nl.size()); at = le == std::string::npos || le > de ? de : le; }
      else { at = text.find(nl + "# tracer_rarity:", ds); if (at == std::string::npos || at >= de) at = de; }
      const char* last = "mod_gun_share=0.25\n";
      std::string block, def = kDefaultDrops; size_t a = def.find("# mod_gun_share:"), b = a == std::string::npos ? a : def.find(last, a);
      if (a != std::string::npos && b != std::string::npos) block = def.substr(a, b + strlen(last) - a);
      block = WithNewlines(block, nl);
      if (!block.empty()) { text.insert(at + (at < text.size() ? nl.size() : 0), at < text.size() ? block : nl + block); fixedNames += "mod_gun_share "; }
    }
  }
  if (ds != std::string::npos && done < 23) {                          // crew_stories and crew_letters (0.9.8), under crew_chatter=
    size_t de = dropsEnd(ds), sp = text.find(nl + "crew_stories=", ds);
    if (sp == std::string::npos || sp >= de) {
      size_t at = text.find(nl + "crew_chatter=", ds);
      if (at != std::string::npos && at < de) { size_t le = text.find(nl, at + nl.size()); at = le == std::string::npos || le > de ? de : le; }
      else { at = text.find(nl + "# effect_streaks:", ds); if (at == std::string::npos || at >= de) at = de; }
      const char* last = "crew_letters=1\n";
      std::string block, def = kDefaultDrops; size_t a = def.find("# crew_stories:"), b = a == std::string::npos ? a : def.find(last, a);
      if (a != std::string::npos && b != std::string::npos) block = def.substr(a, b + strlen(last) - a);
      block = WithNewlines(block, nl);
      if (!block.empty()) { text.insert(at + (at < text.size() ? nl.size() : 0), at < text.size() ? block : nl + block); fixedNames += "crew_stories crew_letters "; }
    }
  }
  if (ds != std::string::npos && done < 24) {                          // balance pass: crate costs follow rarity (Uniques: UpdateBuiltinCopies)
    std::string ol = nl + "crate_cost=5,3,2" + nl; size_t lp = text.find(ol, ds);   // only a line still at the old default
    if (lp != std::string::npos && lp < dropsEnd(ds)) { text.replace(lp, ol.size(), nl + "crate_cost=2,3,4" + nl); fixedNames += "crate_cost "; }
  }
  if (ds != std::string::npos && done < 25) {                          // kill_marks (0.9.10), under newsreel_keep=
    size_t de = dropsEnd(ds), sp = text.find(nl + "kill_marks=", ds);
    if (sp == std::string::npos || sp >= de) {
      size_t at = text.find(nl + "newsreel_keep=", ds);
      if (at != std::string::npos && at < de) { size_t le = text.find(nl, at + nl.size()); at = le == std::string::npos || le > de ? de : le; }
      else { at = text.find(nl + "# Co-op (", ds); if (at == std::string::npos || at >= de) at = de; }
      const char* last = "kill_marks=1\n";
      std::string block, def = kDefaultDrops; size_t a = def.find("# kill_marks:"), b = a == std::string::npos ? a : def.find(last, a);
      if (a != std::string::npos && b != std::string::npos) block = def.substr(a, b + strlen(last) - a);
      block = WithNewlines(block, nl);
      if (!block.empty()) { text.insert(at + (at < text.size() ? nl.size() : 0), at < text.size() ? block : nl + block); fixedNames += "kill_marks "; }
    }
  }
  int target = strip ? kMigrations : kMigrations - 1;
  if (ds != std::string::npos && done < target) { SetMigrated(text, nl, target); fixedNames += "migrated "; }   // so these run once
  if (!strip) return;
  bool all = done < 27;                                               // migration 27: the one-time removal of unchanged copies
  if (all) RestoreCommentedOut(text, nl, m.revived);
  m.stripped = StripDefaults(text, all, m.kept, m.dups, m.heads);
  if (m.stripped || m.heads) AddDefaultsPointer(text, nl);
}

// ---- [boat] blocks in packs (wm_drops.h reads them, wm_boat_clone.h builds the boats). One record per extra player boat:
// a runtime copy of a stock boat (donor) with a class of its own (id; the save identity, never rename it).
struct XtSpec { std::string name, from; float x, y, z; };             // an added slot: Name copied from the boat's slot From, root frame
struct BoatDef {
  std::string cls, donor, title, model, hide, strip, source;          // model: as PackAsset resolved it at parse time; source: the file
  std::vector<XtSpec> slots;
  float hp = 1, cam = 0, scale = 1, overboard = 1;                   // overboard: share of blast overboard rolls its crew keep
  bool placeholder = false;                                           // made at load for a saved boat whose pack is gone
  // runtime (wm_boat_clone.h)
  void *craft = nullptr, *stock = nullptr, *nav = nullptr, *sprite = nullptr;
  bool spriteTried = false, refused = false;
  float camMax = 0;
};
static bool SameText(const std::string& a, const std::string& b) {   // case-insensitive
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); i++) if (tolower((unsigned char)a[i]) != tolower((unsigned char)b[i])) return false;
  return true;
}
// id: 3-24 characters of A-Z a-z 0-9 '-', at least one letter (it becomes a class name and a save value)
static bool BoatIdOk(const std::string& id) {
  if (id.size() < 3 || id.size() > 24) return false;
  bool letter = false;
  for (char ch : id) { if (isalpha((unsigned char)ch)) letter = true; else if (!isdigit((unsigned char)ch) && ch != '-') return false; }
  return letter;
}
// slots=Name:From:x:y:z;... (metres, |n| <= 20). An entry with From '-', a bad number or a repeated name is skipped
// (listed in `skipped`). Returns whether any entry was usable.
static bool ParseXtSpecs(const std::string& spec, std::vector<XtSpec>& out, std::string& skipped) {
  auto trim = [](const std::string& s) { size_t a = s.find_first_not_of(" \t"), b = s.find_last_not_of(" \t"); return a == std::string::npos ? std::string() : s.substr(a, b - a + 1); };
  size_t at = 0, n0 = out.size();
  while (at <= spec.size()) {
    size_t end = spec.find(';', at); if (end == std::string::npos) end = spec.size();
    std::string item = trim(spec.substr(at, end - at)); at = end + 1;
    if (item.empty()) continue;
    std::vector<std::string> f; size_t p = 0;
    while (true) { size_t q = item.find(':', p); f.push_back(trim(item.substr(p, q == std::string::npos ? std::string::npos : q - p))); if (q == std::string::npos) break; p = q + 1; }
    bool ok = (f.size() == 5 || f.size() == 6) && !f[0].empty() && !f[1].empty() && f[1] != "-";   // a 6th field (yaw) is ignored here
    float n[3] = {};
    for (int i = 0; ok && i < 3; i++) { char* e = nullptr; n[i] = strtof(f[2 + i].c_str(), &e); ok = !f[2 + i].empty() && e && *e == 0 && n[i] >= -20 && n[i] <= 20; }
    for (size_t i = 0; ok && i < out.size(); i++) if (out[i].name == f[0]) ok = false;
    if (!ok) { skipped += " '" + item + "'"; continue; }
    out.push_back({ f[0], f[1], n[0], n[1], n[2] });
  }
  return out.size() > n0;
}
// One key of a [boat] block. Returns 0 for an unknown key, 1 when set, 2 when the value is refused (the default stays)
// and 3 for a key that is read but does nothing; `msg` says why for 2 and 3. model is stored as given: the caller
// resolves it against the pack folder.
static int BoatKey(BoatDef& d, const std::string& k, const std::string& v, std::string& msg) {
  auto num = [&](float& out, float lo, float hi, float def) {
    char* e = nullptr; float x = strtof(v.c_str(), &e);
    if (v.empty() || !e || *e || !(x >= lo && x <= hi)) { out = def; char b[96]; snprintf(b, sizeof b, "'%s' is not a number from %g to %g; %g is used", v.c_str(), lo, hi, def); msg = b; return 2; }
    out = x; return 1;
  };
  msg.clear();
  if (k == "id") { if (!BoatIdOk(v)) { msg = "'" + v + "' is not 3-24 letters, digits or '-' with a letter"; return 2; } d.cls = v; }
  else if (k == "donor") d.donor = v;
  else if (k == "title") d.title = v;
  else if (k == "model") { if (!v.empty() && !SafeAssetName(v)) { msg = "'" + v + "' is not a file name inside BoatCrewMod"; return 2; } d.model = v; }
  else if (k == "hide") d.hide = v;
  else if (k == "strip") d.strip = v;
  else if (k == "slots") {
    std::string skipped; d.slots.clear();
    ParseXtSpecs(v, d.slots, skipped);
    if (!skipped.empty()) { msg = "slots skipped (not Name:From:x:y:z, or a repeated name):" + skipped; return 2; }
  }
  else if (k == "hp") return num(d.hp, 0.1f, 20.0f, 1.0f);
  else if (k == "scale") return num(d.scale, 0.5f, 6.0f, 1.0f);
  else if (k == "camera") return num(d.cam, 0.5f, 12.0f, 0.0f);
  else if (k == "overboard") return num(d.overboard, 0.0f, 1.0f, 1.0f);
  else if (k == "grant") { msg = "grant is no longer needed; the roster grants new boats"; return 3; }
  else return 0;
  return 1;
}
// Why a finished [boat] block cannot be used ("" = it can).
static std::string BoatBlockProblem(const BoatDef& d) {
  if (d.cls.empty()) return "no usable id=";
  if (d.donor.empty()) return "no donor=";
  if (SameText(d.cls, d.donor)) return "id is the donor's class";
  return "";
}
