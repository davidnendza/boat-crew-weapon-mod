// Offline check of src/wm_midi.h: a hand-made file with running status, a chord, a sysex, a program change, a drum hit
// and a second track, a few broken files, then any .mid files given on the command line (their entries are printed).
// cl /nologo /EHsc /O2 tools\midi_test.cpp /Fe:out\midi_test.exe && out\midi_test.exe sounds\organ\ode_to_joy.mid
#include <cstdio>
#include "../src/wm_midi.h"

static int g_fail = 0;
#define CHECK(c) do { if (!(c)) { printf("FAIL line %d: %s\n", __LINE__, #c); g_fail++; } } while (0)

int main(int argc, char** argv) {
  std::vector<unsigned char> f = {
    'M','T','h','d', 0,0,0,6, 0,1, 0,2, 0,96,
    'M','T','r','k', 0,0,0,41,
    0x00, 0xFF,0x51,0x03, 0x07,0xA1,0x20,             // tempo
    0x00, 0x90,60,64,  0x00, 64,64,                   // chord at 0 (running status): top 64
    0x60, 62,0,                                       // velocity 0 = note off, at 96
    0x00, 0xC0,5,                                     // program change (one data byte)
    0x00, 0xF0,0x03,0x7E,0x7F,0xF7,                   // sysex ends running status
    0x00, 0x90,67,80,  0x02, 65,80,                   // 96 and 98 (within 96/32 = 3 ticks): one entry, top 67
    0x60, 0x99,36,100,                                // drum hit, left out
    0x00, 0xFF,0x2F,0x00,
    'M','T','r','k', 0,0,0,8,
    0x82,0x2C, 0x90,48,70,  0x00,0xFF,0x2F,           // tick 300 on track 2 (end-of-track cut short: still read)
  };
  MidiTune t;
  CHECK(MidiRead(f, t));
  CHECK(t.tracks == 2); CHECK(t.notes == 4); CHECK(t.drums == 1); CHECK(t.shift == 0); CHECK(t.parts == 2);
  CHECK(t.ev.size() == 2);                           // track 2's lone C3 is a lower part of its own: left out
  if (t.ev.size() == 2) { CHECK(t.ev[0][0] == 64); CHECK(t.ev[1][0] == 67); CHECK(t.ev[0][1] == 0); }

  // the review's case: melody E5 E5 F5 in quarters on track 1, eighth-note backing (top C5) on track 2: the melody only
  std::vector<unsigned char> mel = { 'M','T','h','d', 0,0,0,6, 0,1, 0,2, 0x01,0xE0,
    'M','T','r','k', 0,0,0,12, 0x00,0x90,76,80, 0x83,0x60,76,80, 0x83,0x60,77,80,
    'M','T','r','k', 0,0,0,23, 0x00,0x91,72,60, 0x00,64,60, 0x81,0x70,72,60, 0x81,0x70,72,60, 0x81,0x70,72,60, 0x81,0x70,72,60 };
  CHECK(MidiRead(mel, t) && t.ev.size() == 3 && t.part == "track 1");
  if (t.ev.size() == 3) { CHECK(t.ev[0][0] == 76 - 12 && t.ev[1][0] == 76 - 12 && t.ev[2][0] == 77 - 12); }
  // a track named 'Lead Vocal' wins even below the backing
  std::vector<unsigned char> named = { 'M','T','h','d', 0,0,0,6, 0,1, 0,2, 0,96,
    'M','T','r','k', 0,0,0,7, 0x00,0x90,84,80, 0x10,84,80,
    'M','T','r','k', 0,0,0,21, 0x00,0xFF,0x03,10,'L','e','a','d',' ','V','o','c','a','l', 0x00,0x91,60,80, 0x10,62,80 };
  CHECK(MidiRead(named, t) && t.part == "Lead Vocal" && t.ev.size() == 2 && t.ev[0][0] == 60 && t.ev[1][0] == 62);

  std::vector<unsigned char> riff = { 'R','I','F','F', 0,0,0,0, 'W','A','V','E', 0,0 };
  CHECK(!MidiRead(riff, t) && !t.error.empty());
  std::vector<unsigned char> drums = { 'M','T','h','d', 0,0,0,6, 0,0, 0,1, 0,96, 'M','T','r','k', 0,0,0,4, 0x00, 0x99,36,100 };
  CHECK(!MidiRead(drums, t) && t.error == "only drums");
  std::vector<unsigned char> runOnNothing = { 'M','T','h','d', 0,0,0,6, 0,0, 0,1, 0,96, 'M','T','r','k', 0,0,0,3, 0x00, 60,64 };
  CHECK(!MidiRead(runOnNothing, t) && t.error == "no notes");
  std::vector<unsigned char> high = { 'M','T','h','d', 0,0,0,6, 0,0, 0,1, 0,96, 'M','T','r','k', 0,0,0,8,
    0x00, 0x90,100,64, 0x10, 0x90,127,64 };            // median 127: down 5 octaves to 67, 100 then down to 40
  CHECK(MidiRead(high, t) && t.ev.size() == 2 && t.ev[1][0] == 67 && t.ev[0][0] == 40 && t.shift == -60);
  std::vector<unsigned char> huge = { 'M','T','h','d', 0,0,0,6, 0,0, 0,1, 0,96, 'M','T','r','k', 0xFF,0xFF,0xFF,0xFF, 0x00, 0x90,60 };
  CHECK(!MidiRead(huge, t));                         // chunk longer than the file, message cut short: no crash
  for (size_t cut = 0; cut < f.size(); cut++) { std::vector<unsigned char> g(f.begin(), f.begin() + cut); MidiRead(g, t); }   // every truncation: no crash

  for (int i = 1; i < argc; i++) {
    FILE* fp = fopen(argv[i], "rb"); if (!fp) { printf("%s: cannot open\n", argv[i]); g_fail++; continue; }
    std::vector<unsigned char> d; int c; while ((c = fgetc(fp)) != EOF) d.push_back((unsigned char)c); fclose(fp);
    bool ok = MidiRead(d, t);
    printf("%s: %s, %d tracks, %d notes, %d drums, shift %d, %zu entries:", argv[i], ok ? "ok" : t.error.c_str(), t.tracks, t.notes, t.drums, t.shift, t.ev.size());
    for (auto& e : t.ev) printf(" %d", e[0]);
    printf("\n");
    if (!ok) g_fail++;
  }
  printf(g_fail ? "%d FAILED\n" : "all checks passed\n", g_fail);
  return g_fail ? 1 : 0;
}
