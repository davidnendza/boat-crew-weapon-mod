// drops.ini text rules with no game calls (a fragment of weaponmod.cpp, included in order, not standalone; the offline
// test tools/drops_split_test.cpp includes it too, so keep it free of IL2CPP, logging and file access)
// The file's own line ending, read from its first line. One CRLF line added to an LF file must not switch every search
// to CRLF: that once hid migrated=, re-ran every migration and glued the [drops] header to the next line.
static bool FirstLineCrlf(const std::string& t) { size_t f = t.find('\n'); return f != std::string::npos && f > 0 && t[f - 1] == '\r'; }
// migrated=N in [drops]: which numbered updates the file has had (0 = none).
static int DropsMigrated(const std::string& text, const std::string& nl) {
  size_t mp = text.find(nl + "migrated="); return mp == std::string::npos ? 0 : atoi(text.c_str() + mp + nl.size() + 9);
}
// Brings old copies of built-in [affix] / [unique] text in a player's file up to date, so StripDefaults can tell an
// untouched copy from an edit. Rows with since=0 match only text that is still exactly old and run every launch; a row
// with since=N skips files already at migrated=N. Adds each changed name to fixedNames.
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
  if (done < 24 && text.find("[drops]") != std::string::npos) {   // the migration-24 balance pass: Uniques last 8 missions, not 6
    int nu = 0;
    for (size_t up = text.find("[unique]" + nl); up != std::string::npos; up = text.find("[unique]" + nl, up + 8)) {
      size_t ue = text.find(nl + "[", up + 8); if (ue == std::string::npos) ue = text.size();
      size_t lp = text.find(nl + "uses=6" + nl, up);
      if (lp != std::string::npos && lp < ue) { text.replace(lp + nl.size(), 6, "uses=8"); nu++; }
    }
    if (nu) fixedNames += "uses(" + std::to_string(nu) + " uniques) ";
  }
}

// One piece of a drops.ini: kind 0 = text that is not a gun/effect block (the header comment, [drops], an unknown
// section), 1 [template], 2 [affix], 3 [unique]. Blocks are compared by their key lines, read as ReadDropsText reads
// them: blank, '#' and ';' lines left out, key and value trimmed, the last name= / label= / family= counting.
struct DropsSeg { size_t begin = 0, end = 0; int kind = 0; std::string name, label, family, text; std::vector<std::string> keys; };
// Comment lines older versions wrote above the blocks they appended. One of them goes with the block below it even
// after [drops], so a downgrade and upgrade leave nothing behind in [drops].
static const char* kDropsAppendHeads[] = { "# Guns, torpedoes, effects and Uniques added by BoatCrewWeaponMod",
                                           "# Guns and effects added by BoatCrewWeaponMod", "# Uniques: rare hand-made" };
static std::vector<DropsSeg> DropsSegments(const std::string& text) {
  std::vector<DropsSeg> segs(1);
  size_t runStart = std::string::npos, headAt = std::string::npos, prevStart = 0; bool prevBlank = false;
  for (size_t ls = 0; ls < text.size(); ) {
    size_t le = text.find('\n', ls); le = le == std::string::npos ? text.size() : le + 1;
    std::string t = Trim(text.substr(ls, le - ls));
    if (t.empty() || t[0] == '#' || t[0] == ';') {
      if (runStart == std::string::npos) runStart = ls;
      if (headAt == std::string::npos)
        for (const char* h : kDropsAppendHeads)
          if (t.compare(0, strlen(h), h) == 0) headAt = prevBlank && prevStart >= runStart ? prevStart : ls;   // and the blank line its writer put above it
    } else if (t[0] == '[') {
      int kind = t == "[template]" ? 1 : t == "[affix]" ? 2 : t == "[unique]" ? 3 : 0;
      size_t cut = runStart == std::string::npos ? ls : segs.back().kind ? runStart : headAt != std::string::npos ? headAt : ls;
      segs.back().end = cut; segs.emplace_back(); segs.back().begin = cut; segs.back().kind = kind;
      runStart = headAt = std::string::npos;
    } else {
      runStart = headAt = std::string::npos;
      DropsSeg& s = segs.back(); size_t eq = t.find('=');
      if (s.kind && eq != std::string::npos) {
        std::string k = Trim(t.substr(0, eq)), v = Trim(t.substr(eq + 1));
        s.keys.push_back(k + "=" + v);
        if (k == "name") s.name = v; else if (k == "label") s.label = v; else if (k == "family") s.family = v; else if (k == "text") s.text = v;
      }
    }
    prevBlank = t.empty(); prevStart = ls; ls = le;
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
static const std::map<std::string, std::vector<std::string>>& DefaultBlockKeys() {
  static std::map<std::string, std::vector<std::string>> m;
  if (m.empty()) for (const DropsSeg& s : DropsSegments(kDefaultDrops)) if (s.kind) m[DropsSegId(s)] = s.keys;
  return m;
}
// Removes every [template] / [affix] / [unique] block that equals the built-in block of the same kind and identity, or
// an untouched copy of a kRetiredAffixes effect, with the comment lines above it. Everything else stays as it is.
// Returns how many were removed; kept lists the player's own blocks ("Rapid (changed), Foo (new)"), dups the
// identities that appear more than once among them (the last one counts when read).
// shortcut: no old-text table for templates; add one when a shipped template line first changes.
static int StripDefaults(std::string& text, std::string& kept, std::string& dups) {
  const auto& defs = DefaultBlockKeys();
  std::string out; std::set<std::string> seen; int removed = 0;
  for (const DropsSeg& s : DropsSegments(text)) {
    if (s.kind) {
      std::string id = DropsSegId(s); auto d = defs.find(id);
      bool same = d != defs.end() && d->second == s.keys;
      if (s.kind == 2 && d == defs.end())
        for (auto& r : kRetiredAffixes) if (s.name == r[0] && s.text == r[1]) same = true;
      if (same) { removed++; continue; }
      std::string shown = id.substr(id.find(':') + 1); if (shown.empty() || shown == " ()") shown = "a block with no name";
      kept += (kept.empty() ? "" : ", ") + shown + (d == defs.end() ? " (new)" : " (changed)");
      if (!seen.insert(id).second) dups += (dups.empty() ? "" : ", ") + shown;
    }
    out.append(text, s.begin, s.end - s.begin);
  }
  if (removed) text = out;
  return removed;
}
// After a clean-out: the one-line pointer to drops.default.ini, above [drops], unless the file mentions it already.
static void AddDefaultsPointer(std::string& text, const std::string& nl) {
  if (text.find("drops.default.ini") != std::string::npos) return;
  size_t at = text.find("[drops]");
  while (at != std::string::npos && at > 0 && text[at - 1] != '\n') at = text.find("[drops]", at + 7);
  text.insert(at == std::string::npos ? 0 : at, DROPS_DEFAULT_POINTER + nl);
}
