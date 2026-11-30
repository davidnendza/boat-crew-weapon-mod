// wm_midi.h: reads a Standard MIDI File (format 0 or 1) into the Chicago Organ's tune format: one entry per shot.
// Standalone (std only), so tools/midi_test.cpp checks it offline. Rhythm and tempo are dropped: the gun's fire rate is
// the tempo. Only one part is played, the tune: a track named like one (melody, lead, vocal, voice, solo, tune, theme,
// singer), else the highest part (track and channel) with at least a quarter of the busiest part's notes, so backing
// chords and bass stay out. In that part, notes that start together (within 1/32 of a beat, for played-in chords) are
// one entry, and the entry keeps the highest of them; drums (channel 10) are left out. The whole tune is moved by octaves so its
// middle sits near the organ sample's pitch, then any note still outside MIDI 36-96 is folded in by octaves.
#pragma once
#include <algorithm>
#include <array>
#include <cctype>
#include <cstring>
#include <cstdint>
#include <map>
#include <string>
#include <vector>

struct MidiTune {
  std::vector<std::array<unsigned char, 4>> ev;                      // one entry per shot: the note, then zeros
  int tracks = 0, notes = 0, drums = 0, shift = 0, parts = 0;        // tracks read, note-ons in the part played, drum hits left out, octave shift, parts with notes
  std::string part;                                                  // the part played: its track name, or 'track N'
  std::string error;                                                 // why the file was not read (empty when it was)
};
static const size_t kMidiMaxEntries = 4000;                          // a long piano piece; more is cut off

static bool MidiRead(const std::vector<unsigned char>& d, MidiTune& out) {
  out = MidiTune();
  size_t n = d.size(), p = 0;
  auto u16 = [&](size_t at) { return (unsigned)d[at] << 8 | d[at + 1]; };
  auto u32 = [&](size_t at) { return (uint32_t)d[at] << 24 | (uint32_t)d[at + 1] << 16 | (uint32_t)d[at + 2] << 8 | d[at + 3]; };
  if (n < 14 || memcmp(d.data(), "MThd", 4) != 0) { out.error = "not a MIDI file (no MThd header)"; return false; }
  uint32_t hlen = u32(4);
  if (hlen < 6 || 8 + (size_t)hlen > n) { out.error = "broken MThd header"; return false; }
  unsigned format = u16(8), division = u16(12);
  if (format > 1) { out.error = "MIDI format 2 (separate songs per track) is not supported"; return false; }
  if (division == 0) { out.error = "MIDI division 0"; return false; }
  uint32_t tol = (division & 0x8000) ? 8 : (std::max)(1u, division / 32);   // SMPTE time: a few ticks
  struct On { uint64_t tick; unsigned char note; int part; };
  std::vector<On> on;                                                // every note-on; part = track * 16 + channel
  std::vector<std::string> names;                                    // track names (meta 0x03), by track
  p = 8 + hlen;
  while (p + 8 <= n) {
    uint32_t len = u32(p + 4);
    size_t s = p + 8, e = len > n - s ? n : s + len;                  // a chunk that runs past the end is read to the end
    bool track = memcmp(&d[p], "MTrk", 4) == 0;
    p = e;
    if (!track) continue;
    out.tracks++; names.push_back("");
    uint64_t tick = 0; unsigned char status = 0;                     // 64 bits: huge deltas cannot wrap round
    size_t q = s;
    auto vlq = [&](uint32_t& v) {                                    // variable-length quantity, at most 4 bytes
      v = 0;
      for (int k = 0; k < 4; k++) { if (q >= e) return false; unsigned char b = d[q++]; v = v << 7 | (b & 0x7F); if (!(b & 0x80)) return true; }
      return false;
    };
    while (q < e) {
      uint32_t dt; if (!vlq(dt)) break;
      tick += dt;
      if (q >= e) break;
      unsigned char b = d[q];
      if (b == 0xFF) {                                               // meta event: skipped, ends running status
        if (q + 2 > e) break;
        unsigned char type = d[q + 1]; q += 2; uint32_t ml; if (!vlq(ml) || ml > e - q) break;
        if (type == 0x03 && names.back().empty()) names.back().assign((const char*)&d[q], ml < 64 ? ml : 64);
        q += ml; status = 0;
        if (type == 0x2F) break;                                     // end of track
        continue;
      }
      if (b == 0xF0 || b == 0xF7) { q++; uint32_t sl; if (!vlq(sl) || sl > e - q) break; q += sl; status = 0; continue; }
      if (b & 0x80) { if (b >= 0xF0) break; status = b; q++; }       // other system messages do not belong in a file
      else if (!status) break;                                       // running status with nothing to run on
      unsigned hi = status & 0xF0, need = (hi == 0xC0 || hi == 0xD0) ? 1 : 2;
      if (q + need > e) break;
      unsigned char a1 = d[q], a2 = need > 1 ? d[q + 1] : 0; q += need;
      if (hi == 0x90 && a2 > 0 && a1 < 128) {
        if ((status & 0x0F) == 9) out.drums++;
        else on.push_back({ tick, a1, (out.tracks - 1) * 16 + (status & 0x0F) });
      }
    }
  }
  if (!out.tracks) { out.error = "no MTrk track"; return false; }
  if (on.empty()) { out.error = out.drums ? "only drums" : "no notes"; return false; }
  std::map<int, std::pair<int, int>> parts;                          // part -> (notes, sum of pitches)
  for (auto& o : on) { parts[o.part].first++; parts[o.part].second += o.note; }
  out.parts = (int)parts.size();
  int busiest = 0; for (auto& kv : parts) busiest = (std::max)(busiest, kv.second.first);
  static const char* kTuneWords[] = { "melod", "lead", "vocal", "voice", "solo", "tune", "theme", "sing" };
  int best = -1, named = -1; double bestAvg = -1;
  for (auto& kv : parts) {
    std::string nm = names[kv.first / 16]; for (auto& ch : nm) ch = (char)tolower((unsigned char)ch);
    for (const char* w : kTuneWords) if (named < 0 && nm.find(w) != std::string::npos) named = kv.first;
    double avg = (double)kv.second.second / kv.second.first;
    if (kv.second.first * 4 >= busiest && avg > bestAvg) { bestAvg = avg; best = kv.first; }
  }
  if (named >= 0) best = named;
  out.part = names[best / 16].empty() ? "track " + std::to_string(best / 16 + 1) : names[best / 16];
  on.erase(std::remove_if(on.begin(), on.end(), [&](const On& o) { return o.part != best; }), on.end());
  out.notes = (int)on.size();
  std::stable_sort(on.begin(), on.end(), [](const On& a, const On& b) { return a.tick < b.tick; });
  std::vector<int> top;
  for (size_t i = 0; i < on.size() && top.size() < kMidiMaxEntries;) {
    uint64_t t0 = on[i].tick; int hiNote = 0;
    for (; i < on.size() && on[i].tick - t0 <= tol; i++) hiNote = (std::max)(hiNote, (int)on[i].note);
    top.push_back(hiNote);
  }
  std::vector<int> sorted = top; std::nth_element(sorted.begin(), sorted.begin() + sorted.size() / 2, sorted.end());
  int mid = sorted[sorted.size() / 2];
  out.shift = (int)((66 - mid) / 12.0 + (66 >= mid ? 0.5 : -0.5)) * 12;   // whole octaves toward 66 (F#4, near organ.wav's D4)
  for (int m : top) {
    m += out.shift;
    while (m < 36) m += 12;
    while (m > 96) m -= 12;
    std::array<unsigned char, 4> ev = { (unsigned char)m, 0, 0, 0 };
    out.ev.push_back(ev);
  }
  return true;
}
