// Extra player boats: [boat] blocks in content packs (wm_drops.h, g_boats), plus the TEST drops.ini extra_boat=<donor>
// keys as one more boat of class donor + "B" (a fragment of weaponmod.cpp, included in order, not standalone). Each boat
// is a runtime copy of a stock boat (its donor) with a class of its own (its id), listed next to the six stock boats.
//
// Every way the game picks the player's boat (campaign load, the owned-boat roster, waves, the co-op host) looks it up
// in GameManager.instance.playerCrafts (List<NavigableCraft>) by CustomCollection.collectionClass. Each copy is ADDED
// to that list with its own class and GameObject name ("PT-109B Player"); the stock boat stays and stays usable.
// - Ownership: BoatTypeRosterFillMissing gives every registered class to the player for free (no grant of our own).
// - Loadout screen: its showroom boat is the donor's (picked by EntityType), so CraftCustomizationManager.Awake is
//   hooked and relabels it with the copy's class for a visit while a copy is the selected boat.
// - Saves: wm_hull_camo.h's getParameters hook saves a copy's class as its donor class plus CustomParameter_MOD_BOAT,
//   so a game without the mod loads a stock boat; the setDataBlock detour below turns a loaded owned-boat entry (a data
//   proxy, "Proxy CollectionObject ...") back into the copy's class and never renames a live boat. A saved boat whose
//   pack is gone becomes a placeholder copy of its donor ("<id> (pack missing)"), so the save keeps it.
// Copies are made from an inactive stock boat (an active one is switched off for the copy and back on), so none of
// their Awake/OnEnable runs before the game selects them. Instantiate(original, parent) is stripped from this build, so
// a copy is moved next to the stock boat afterwards.
static void* g_cloneGm = nullptr;                                     // the GameManager the copies were added to
static int g_cloneFaults = 0;
static void* g_cloneLastPc = (void*)-1;                               // the player boat the last tick saw
static DWORD g_cloneNextCheck = 0;
static bool g_boatSaveOk = false;                                     // set by wm_hull_camo.h when the save swap can run
static const char* kBoatKey = "MOD_BOAT";                             // CustomParameter_MOD_BOAT = the copy's class, in saves

static void* GmInstance() {
  static void* f = nullptr; if (!f) { void* k = FindClass("Core", "GameManager"); f = k ? il2cpp_class_get_field_from_name(k, "instance") : nullptr; }
  void* v = nullptr; if (f) il2cpp_field_static_get_value(f, &v);
  return v;
}

// CustomCollection lookups shared by the pieces below
static struct { bool ok = false; int offClass = -1, offName = -1, offPValue = -1; void *setClass = nullptr, *getCustom = nullptr, *removeCustom = nullptr; } g_xc;
static bool ExtraLookups() {
  static bool tried = false;
  if (tried) return g_xc.ok;
  tried = true;
  void* k = FindClass("Core.Customization", "CustomCollection");
  g_xc.offClass = FieldOffset(k, "collectionClass"); g_xc.offName = FieldOffset(k, "collectionName");
  g_xc.offPValue = FieldOffset("Cotanius.Modules.Data", "Parameter", "value");
  g_xc.setClass = k ? FindMethod(k, "set_CollectionClass", 1) : nullptr;
  g_xc.getCustom = k ? FindMethod(k, "getCustomParameter", 1) : nullptr;
  g_xc.removeCustom = k ? FindMethod(k, "removeCustomParameter", 1) : nullptr;
  g_xc.ok = g_xc.offClass >= 0 && g_xc.offName >= 0 && g_xc.offPValue >= 0 && g_xc.setClass && g_xc.getCustom && g_xc.removeCustom;
  if (!g_xc.ok) Log("extra boat: CustomCollection lookups failed (class +%d name +%d set_CollectionClass %p getCustomParameter %p removeCustomParameter %p); off",
                    g_xc.offClass, g_xc.offName, g_xc.setClass, g_xc.getCustom, g_xc.removeCustom);
  return g_xc.ok;
}
static std::string CollClass(void* coll) { return coll && g_xc.offClass >= 0 ? Str(*(void**)((char*)coll + g_xc.offClass)) : ""; }
static std::string CollName(void* coll) { return coll && g_xc.offName >= 0 ? Str(*(void**)((char*)coll + g_xc.offName)) : ""; }
static void SetCollClass(void* coll, const std::string& cls) { void* a[1] = { il2cpp_string_new(cls.c_str()) }; Invoke(g_xc.setClass, coll, a); }
static void* CollOf(void* craft) { return craft ? FindChildComponent(craft, "Core.Customization", "CustomCollection") : nullptr; }

static const char* CraftClass(void* craft, int offClass) {
  void* cc = CollOf(craft);
  return cc ? Str(*(void**)((char*)cc + offClass)) : "(no CustomCollection)";
}

static bool IsUnder(void* tr, void* root) {                           // tr is root or one of its descendants
  for (int i = 0; tr && i < 64; i++, tr = Invoke(m_getParent, tr)) if (tr == root) return true;
  return false;
}
// The boats: by class (anyState: also one not registered yet; never a refused one), by copy, under a copy, and the one
// the player sails.
static BoatDef* BoatOfClass(const std::string& cls, bool anyState = false) {
  for (BoatDef& d : g_boats) if (!d.refused && d.cls == cls && (anyState || d.craft)) return &d;
  return nullptr;
}
static BoatDef* BoatOfCraft(void* craft) {
  if (craft) for (BoatDef& d : g_boats) if (d.craft == craft) return &d;
  return nullptr;
}
static BoatDef* BoatUnder(void* tr) {
  for (BoatDef& d : g_boats) if (d.craft && Alive(d.craft) && IsUnder(tr, Invoke(m_getTransform, d.craft))) return &d;
  return nullptr;
}
static BoatDef* LiveBoat() { return BoatOfCraft(PlayerCraft()); }
// The model= file without '.obj' (BoatCrewMod\models\x or a pack's models\x), empty when unset or not a safe name.
static std::string ModelBase(const BoatDef& d) {
  std::string f = d.model.empty() ? std::string() : AssetFile(d.model, "models");
  if (f.size() > 4) f.resize(f.size() - 4);
  return f;
}
// The donor's PT hull list hides the PT-109 under a model only when hide= is unset; any other donor hides nothing then.
static bool UsesPtHideList(const BoatDef& d) { return d.hide.empty() && d.donor == "PT-109"; }

// The crew walk on a separate nav-world copy of the deck (the NavigationObject, outside the boat and shared by the donor
// and all its copies, BoatDef.nav); its navigationProxy names the boat it serves, so RepointNav moves it to the live one.
// Battle camera (traced 11-29): PlayerFreeCamera (PFC) clamps the follow distance (hand local z, +0x11C) to
// [minDistance +0xCC, maxDistance +0xD0]; the live boat's PlayerCameraControlManager (PCCM, one per boat prefab, static
// instance set in OnEnable) caps maxDistance at its defaultMaxCameraDistance (+0x20) in free mode (only ever lerps it DOWN,
// updateCamera 0x1807F312F) and, when max > 425, snaps it to +0x20 (0x1807F3553). The copy keeps PT-109's numbers on a
// 1.5x hull, so it looks very close: its own PCCM's default and far bonus are raised, and PFC max is lifted while it sails.
static void ExtraCamera(BoatDef& bd, void* clone) {                  // sets bd.camMax, the copy's raised default (0 = untouched)
  float f = bd.cam > 0 ? bd.cam : bd.scale;
  if (f == 1.0f) return;
  void* pccm = FindChildComponent(clone, "Core.Player", "PlayerCameraControlManager");
  int oDef = FieldOffset("Core.Player", "PlayerCameraControlManager", "defaultMaxCameraDistance");
  int oFar = FieldOffset("Core.Player", "PlayerCameraControlManager", "defaultMaxCameraDistanceFarBonus");
  if (!pccm || oDef < 0 || oFar < 0) { Log("extra boat: camera: no PlayerCameraControlManager on the copy (%p, %d, %d); camera left as it is", pccm, oDef, oFar); return; }
  float d = *(float*)((char*)pccm + oDef), b = *(float*)((char*)pccm + oFar);
  if (d + b > 0 && (d + b) * f > 425.0f) f = 425.0f / (d + b);          // above 425 the game snaps max back to the default
  *(float*)((char*)pccm + oDef) = d * f; *(float*)((char*)pccm + oFar) = b * f; bd.camMax = d * f;
  Log("extra boat: %s camera x%.2f: defaultMaxCameraDistance %.1f -> %.1f, far bonus %.1f -> %.1f", bd.cls.c_str(), f, d, d * f, b, b * f);
}
static void SafeExtraCamera(BoatDef& bd, void* clone) { __try { ExtraCamera(bd, clone); } __except (EXCEPTION_EXECUTE_HANDLER) { Log("extra boat: camera: fault"); } }
// Every tick while the copy sails: the game never raises PFC.maxDistance in free mode, so lift it to the copy's default
// (other boats lerp it back down by themselves) and open each battle zoomed out once. Also logs each boat's camera default
// once, so the sub chaser's number can be read off the log.
static void ExtraCameraTick() {
  static void *fPfc = nullptr, *fPccm = nullptr, *mDist = nullptr; static int oMax = -2, oDef = -1;
  if (oMax == -2) {
    void* pfc = FindClass("Core.Player", "PlayerFreeCamera"); void* pc = FindClass("Core.Player", "PlayerCameraControlManager");
    fPfc = pfc ? il2cpp_class_get_field_from_name(pfc, "instance") : nullptr; fPccm = pc ? il2cpp_class_get_field_from_name(pc, "instance") : nullptr;
    oMax = pfc ? FieldOffset(pfc, "maxDistance") : -1; oDef = pc ? FieldOffset(pc, "defaultMaxCameraDistance") : -1;
    mDist = pfc ? FindMethod(pfc, "cameraDistance", 1) : nullptr;
    if (!fPfc || !fPccm || oMax < 0 || oDef < 0) Log("extra boat: camera tick: a lookup failed (%p %p %d %d)", fPfc, fPccm, oMax, oDef);
  }
  if (!fPfc || !fPccm || oMax < 0 || oDef < 0) return;
  void* cc = nullptr; il2cpp_field_static_get_value(fPccm, &cc);
  static void* seenPccm = nullptr;
  if (cc && cc != seenPccm && Alive(cc)) { seenPccm = cc; void* pc = PlayerCraft(); DLog("camera: boat '%s' camera manager: default max distance %.1f", pc ? NameOf(pc).c_str() : "?", *(float*)((char*)cc + oDef)); }
  BoatDef* live = LiveBoat();
  if (!live || live->camMax <= 0) return;
  void* pfc = nullptr; il2cpp_field_static_get_value(fPfc, &pfc);
  if (!pfc || !Alive(pfc)) return;
  float* mx = (float*)((char*)pfc + oMax);
  if (*mx < live->camMax && live->camMax <= 425.0f) *mx = live->camMax;
  static void* openedIn = nullptr; void* eng = EngagementInstance();
  if (eng && eng != openedIn && mDist && *mx >= live->camMax) { openedIn = eng; float t = 0.7f; void* a[1] = { &t }; Invoke(mDist, pfc, a);
    Log("extra boat: camera: battle opened zoomed out (max distance %.1f)", *mx); }
}
static void SafeExtraCameraTick() {
  static int faults = 0; if (faults >= 3) return;
  __try { ExtraCameraTick(); } __except (EXCEPTION_EXECUTE_HANDLER) { if (++faults >= 3) Log("extra boat: camera tick: faults; off"); }
}
// ---- a boat's own look ([boat] model=<obj in BoatCrewMod\models or the pack's models>, e.g. pirate_hull from
// tools/pirate_hull.py): the donor's hull meshes on the copy are hidden with forceRenderingOff (nothing in the game sets
// it back) and the model hangs on the copy's root in the root's frame, so it scales with the boat. Guns, crew, colliders,
// float points and the crew deck stay the donor's. The model's .mtl colours ('kd.*') are drawn with a lit Diffuse material
// of our own, so the look does not depend on which shader the OBJ importer picks.
static void* MaterialFromShader(const char* n);                        // wm_crew_looks.h
static const char* kHideOnModel[] = { "PT-109_Body", "PT-109_Frame", "PT-109_FloorAndWalls", "Ship_Structure_Intake", "Ship_Decor_Radar",
  "Rigged PT-Antenna", "Ship_Decor_LifeBoat", "FlagHorizontal", "BoatObject_PANEL", "BoatObject_Display", "BoatObject_Throttle",
  "PT-109_ROPE", "Ship_Decor_LifeRing", "Ship_Decor_Cargo_Net", "WM kill marks" };   // PT-shaped deck dressing, and marks copied from the stock boat
// [boat] hide=Name,Name replaces kHideOnModel with exact names (the root itself is never matched); a name no part has,
// such as 'none', hides nothing, so a model can sit ON the donor hull (the gunboat's tub bases). kHideOnModel is used
// only for a PT-109 donor with hide unset (UsesPtHideList).
static std::vector<std::string> HideNames(const std::string& list) {
  std::vector<std::string> out; std::string cur;
  for (char ch : list + ",") {
    if (ch != ',') { cur += ch; continue; }
    size_t a = cur.find_first_not_of(" \t"), b = cur.find_last_not_of(" \t");
    if (a != std::string::npos) out.push_back(cur.substr(a, b - a + 1));
    cur.clear();
  }
  return out;
}
static void HideByName(void* t, int depth, int& hidden, int& nodes, const std::vector<std::string>& exact, bool ptList) {
  if (!t || depth > 16) return;
  std::string n = NameOf(t);
  bool match = false;
  if (ptList) { for (const char* h : kHideOnModel) if (n.compare(0, strlen(h), h) == 0) { match = true; break; } }
  else if (depth > 0) { for (const std::string& h : exact) if (n == h) { match = true; break; } }
  if (match) {
    nodes++;
    for (void* r : RenderersUnder(t)) { if (!IsMeshRenderer(r)) continue; bool off = true; void* a[1] = { &off }; Invoke(g_mapi.forceOff, r, a); hidden++; }
    return;
  }
  int c = Unbox32(Invoke(g_mapi.childCount, t));
  for (int i = 0; i < c && i < 512; i++) { void* a[1] = { &i }; HideByName(Invoke(g_mapi.getChild, t, a), depth + 1, hidden, nodes, exact, ptList); }
}
static std::map<std::string, std::array<float, 3>> ReadMtlColors(const std::string& path) {   // newmtl name -> Kd
  std::map<std::string, std::array<float, 3>> out;
  FILE* f = fopen(path.c_str(), "rb"); if (!f) return out;
  char line[512]; std::string cur;
  while (fgets(line, sizeof line, f)) {
    char name[256]; float r, g, b;
    if (sscanf(line, " newmtl %255s", name) == 1) cur = name;
    else if (!cur.empty() && sscanf(line, " Kd %f %f %f", &r, &g, &b) == 3) out[cur] = { r, g, b };
  }
  fclose(f);
  return out;
}
static void ApplyExtraModel(BoatDef& d, void* cloneTr, bool showroom) {
  if (d.model.empty()) return;
  if (!ModelApiReady()) { Log("extra boat look: the model API is missing; %s keeps the %s look", d.cls.c_str(), d.donor.c_str()); return; }
  std::string base = ModelBase(d);
  if (base.empty()) { Log("extra boat look: '%s' is not a file name inside BoatCrewMod; not used", d.model.c_str()); return; }
  if (GetFileAttributesA((base + ".obj").c_str()) == INVALID_FILE_ATTRIBUTES) { Log("extra boat look: %s.obj not found; %s keeps the %s look", base.c_str(), d.cls.c_str(), d.donor.c_str()); return; }
  void* root = LoadModelCopy(base + ".obj", d.cls);
  if (!root) return;
  int hidden = 0, nodes = 0;
  if (UsesPtHideList(d) || !d.hide.empty()) HideByName(cloneTr, 0, hidden, nodes, HideNames(d.hide), UsesPtHideList(d));
  void* rootT = Invoke(g_mapi.goTransform, root);
  { bool keepWorld = false; void* a[2] = { cloneTr, &keepWorld }; Invoke(m_setParent, rootT, a); }
  V3 zero = { 0, 0, 0 }, one = { 1, 1, 1 }; Q4 ident = { 0, 0, 0, 1 };
  { void* a[1] = { &zero }; Invoke(m_setLocalPos, rootT, a); } { void* a[1] = { &ident }; Invoke(m_setLocalRot, rootT, a); } { void* a[1] = { &one }; Invoke(m_setLocalScale, rootT, a); }
  { bool on = true; void* a[1] = { &on }; Invoke(m_setActive, root, a); }
  SetName(root, (d.cls + " Look").c_str());
  // the loadout screen's slot cameras look down from 6-13 m above the deck: no masts, sails, rigging or flag there
  int stripped = 0;
  if (showroom) {
    int n = Unbox32(Invoke(g_mapi.childCount, rootT));
    for (int i = 0; i < n && i < 64; i++) {
      void* a[1] = { &i }; void* c = Invoke(g_mapi.getChild, rootT, a); if (!c) continue;
      std::string cn = NameOf(c);
      for (const char* pre : { "masts", "sails", "rigging", "flag" })
        if (cn.compare(0, strlen(pre), pre) == 0) { bool off = false; void* b[1] = { &off }; Invoke(m_setActive, Invoke(m_getGameObject, c), b); stripped++; break; }
    }
  }
  // materials: one Diffuse per .mtl colour, made once and kept (hideFlags DontUnloadUnusedAsset, GC handle); keyed by
  // .mtl file and colour name, so two boats' .mtl files may reuse a name
  static std::map<std::string, void*> mats; static void *setColor = nullptr, *hideFlags = nullptr;
  if (!setColor) { void* mc = FindClass("UnityEngine", "Material"); setColor = mc ? FindMethod(mc, "SetColor", 2, "System.String", "UnityEngine.Color") : nullptr;
                   void* uo = FindClass("UnityEngine", "Object"); hideFlags = uo ? FindMethod(uo, "set_hideFlags", 1) : nullptr; }
  auto colors = ReadMtlColors(base + ".mtl");
  int own = 0, kept = 0, parts = 0;
  for (void* r : RenderersUnder(rootT)) {
    parts++;
    void* cur = Invoke(g_mapi.getMat, r);
    std::string cn = cur ? NameOf(cur) : std::string();
    size_t sp = cn.find(" ("); if (sp != std::string::npos) cn.resize(sp);
    auto c = colors.find(cn);
    void*& m = mats[base + "|" + cn];
    if (m && !Alive(m)) m = nullptr;
    if (!m && c != colors.end() && setColor) {
      m = MaterialFromShader("Legacy Shaders/Diffuse");
      if (m) {
        float col[4] = { c->second[0], c->second[1], c->second[2], 1.0f };
        void* sa[2] = { il2cpp_string_new("_Color"), col }; Invoke(setColor, m, sa);
        if (hideFlags) { int keep = 32; void* a[1] = { &keep }; Invoke(hideFlags, m, a); }
        Pin(m);
      }
    }
    if (m) { void* a[1] = { m }; Invoke(g_mapi.setMat, r, a); own++; } else kept++;
  }
  Log("extra boat look: '%s' on %s%s (%d stock meshes hidden in %d parts; model %d parts, %d in Diffuse colours, %d kept the importer's material%s)",
      d.model.c_str(), d.cls.c_str(), showroom ? " (loadout screen)" : "", hidden, nodes, parts, own, kept,
      showroom ? (", " + std::to_string(stripped) + " rig parts left off").c_str() : "");
}
static void ApplyExtraModelGuarded(BoatDef& d, void* cloneTr, bool showroom = false) {
  __try { ApplyExtraModel(d, cloneTr, showroom); }
  __except (EXCEPTION_EXECUTE_HANDLER) { Log("extra boat look: fault while applying the model; the copy may show both looks"); }
}
// ---- added turret slots ([boat] slots=, e.g. the pirate's broadside tubs): cloned from the boat's own slots.
// Traced 2026-11-29 (pirate-ship-research): WeaponManager.OnValidate rebuilds systems[] only when refresh (+0x48) is set,
// and setting it would rebuild every mounts list from the children (shifting saved gun positions), so the grown array is
// written by hand. Each clone starts empty (only mounts[0] active: Awake recomputes selectedIndex from the active mount),
// gets hull = null (a shared hull HealthPart is switched on/off by both slots' selections) and its own CustomSlot (save key
// <prefix>~<name>, load by name in validate, cost in getTotalCost). CrewAI.Awake caches the boat's WeaponSystems when the
// boat first activates, so on the inactive copy the clones are crewed for free. The loadout screen's showroom boat is
// rebuilt each visit and gets the same slots each time. Positions: root frame, clear of the tubes, racks and other tubs.
// [boat] slots=Name:From:x:y:z;... (root frame, metres; parsed by ParseXtSpecs in wm_drops_text.h, BoatDef.slots): each
// entry is a new slot Name copied from the boat's slot From.
static void* ChildNamed(void* t, const char* name) {
  int n = Unbox32(Invoke(g_mapi.childCount, t));
  for (int i = 0; i < n && i < 256; i++) { void* a[1] = { &i }; void* c = Invoke(g_mapi.getChild, t, a); if (c && NameOf(c) == name) return c; }
  return nullptr;
}
// The model's sails ('sails*' parts under '<class> Look') hide the deck from the battle camera (David, 11-30): they are
// switched off while a battle is on and back on outside it. Masts, yards and flag stay.
static void SailsTick() {
  static void* craft = nullptr; static std::vector<void*> sails; static int shown = -1;
  BoatDef* live = LiveBoat();
  if (!live || live->model.empty() || !Alive(live->craft)) return;
  if (craft != live->craft || (!sails.empty() && !Alive(sails[0]))) {               // another boat, or its look was rebuilt
    craft = live->craft; sails.clear(); shown = -1;
    void* look = ChildNamed(Invoke(m_getTransform, live->craft), (live->cls + " Look").c_str());
    int n = look ? Unbox32(Invoke(g_mapi.childCount, look)) : 0;
    for (int i = 0; i < n && i < 64; i++) {
      void* a[1] = { &i }; void* c = Invoke(g_mapi.getChild, look, a);
      if (c && NameOf(c).compare(0, 5, "sails") == 0) sails.push_back(Invoke(m_getGameObject, c));
    }
    if (!sails.empty()) Log("extra boat look: %s: %d sail part(s) found; hidden in battle", live->cls.c_str(), (int)sails.size());
  }
  int want = EngagementInstance() ? 0 : 1;
  if (want == shown) return;
  shown = want;
  bool on = want != 0; void* a[1] = { &on };
  for (void* g : sails) if (Alive(g)) Invoke(m_setActive, g, a);
  DLog("extra boat look: sails %s", on ? "set again (no battle)" : "furled for the battle");
}
// Each new slot's camera point with its source: XtCamSync re-places it every tick (the loadout screen reads only its world pose).
struct XtCam { void *cam, *srcCam, *srcTr, *cTr; std::string name; bool logged; void* h[4]; };   // h: GC pins of the four
static std::vector<XtCam> g_xtCams;
// 11-30: the points made at creation looked at the docks in the loadout screen (Port and Stbd), cause not pinned. The
// screen lerps the camera to the point's world position and rotation (CraftCustomizationManager.LateUpdate), so each tick
// every point is set to the source view moved by (new turret - source turret), with the source view's rotation.
static size_t g_xtCamAt = 0;                                           // the entry being synced (dropped if it faults)
static void XtCamDrop(size_t i) { for (void* h : g_xtCams[i].h) Unpin(h); g_xtCams.erase(g_xtCams.begin() + i); }
static void XtCamSync() {
  static void *getPos = nullptr, *setPos = nullptr, *getRot = nullptr, *setRot = nullptr; static bool tried = false;
  if (!tried) {
    tried = true; void* tr = FindClass("UnityEngine", "Transform");
    if (tr) { getPos = FindMethod(tr, "get_position", 0); setPos = FindMethod(tr, "set_position", 1); getRot = FindMethod(tr, "get_rotation", 0); setRot = FindMethod(tr, "set_rotation", 1); }
    if (!getPos || !setPos || !getRot || !setRot) { getPos = nullptr; Log("extra turrets: Transform position/rotation lookups failed; loadout camera sync off"); }
  }
  if (!getPos) return;
  for (size_t i = 0; i < g_xtCams.size();) {
    XtCam& x = g_xtCams[i]; g_xtCamAt = i;
    if (!Alive(x.cam) || !Alive(x.srcCam) || !Alive(x.srcTr) || !Alive(x.cTr)) { XtCamDrop(i); continue; }
    i++;
    void* pk = Invoke(getPos, x.srcCam); void* pa = Invoke(getPos, x.srcTr); void* pb = Invoke(getPos, x.cTr); void* rk = Invoke(getRot, x.srcCam);
    if (!pk || !pa || !pb || !rk) continue;
    V3 k = *(V3*)((char*)pk + 0x10), a = *(V3*)((char*)pa + 0x10), b = *(V3*)((char*)pb + 0x10); Q4 r = *(Q4*)((char*)rk + 0x10);
    V3 c = { k.x + b.x - a.x, k.y + b.y - a.y, k.z + b.z - a.z };
    if (!x.logged) {
      void* pc = Invoke(getPos, x.cam); V3 o = pc ? *(V3*)((char*)pc + 0x10) : V3{};
      Log("extra turrets: '%s' camera synced: turret (%.1f, %.1f, %.1f), source turret (%.1f, %.1f, %.1f), source view (%.1f, %.1f, %.1f), "
          "point was (%.1f, %.1f, %.1f), now (%.1f, %.1f, %.1f)", x.name.c_str(), b.x, b.y, b.z, a.x, a.y, a.z, k.x, k.y, k.z, o.x, o.y, o.z, c.x, c.y, c.z);
      x.logged = true;
    }
    { void* args[1] = { &c }; Invoke(setPos, x.cam, args); }
    { void* args[1] = { &r }; Invoke(setRot, x.cam, args); }
  }
}
static void SafeXtCamSync() {
  static int faults = 0; if (faults >= 3) return;
  __try { XtCamSync(); }
  __except (EXCEPTION_EXECUTE_HANDLER) {                                  // drop the entry that faulted, not the whole sync
    if (g_xtCamAt < g_xtCams.size()) XtCamDrop(g_xtCamAt);
    Log("extra turrets: camera sync fault (entry dropped)"); if (++faults >= 3) Log("extra turrets: camera sync faults; off");
  }
}
static void SafeSailsTick() {
  static int faults = 0; if (faults >= 3) return;
  __try { SailsTick(); } __except (EXCEPTION_EXECUTE_HANDLER) { if (++faults >= 3) Log("extra boat look: sails faults; off"); }
}
static void* EmptyListLike(void* list) {                              // a new, empty list of the same type
  void* cls = il2cpp_object_get_class(list); void* nl = il2cpp_object_new(cls);
  void* ctor = il2cpp_class_get_method_from_name(cls, ".ctor", 0);
  if (!nl || !ctor) return nullptr;
  void* exc = nullptr; il2cpp_runtime_invoke(ctor, nl, nullptr, &exc);
  return exc ? nullptr : nl;
}
// The loadout camera lerps in world space to CustomSlot.cameraPoint's position and rotation (LateUpdate 0x1808E63F0).
// A copy of the source slot's point is moved by the world offset between the two turrets (same view direction), then
// parented to the new turret keeping world, so it follows the turret wherever the boat goes. (A world shift at CcmAwake
// without the parent left the view on the dock; copying the local pose relative to the source turret came out mirrored
// for the Port slots, 11-30.)
static void* ExtraCameraPoint(void* srcCam, void* srcTr, void* cTr, const char* name, void* mGetPos, void* mSetPos) {
  if (!srcCam || !mGetPos || !mSetPos) return srcCam;
  void* pk = Invoke(mGetPos, srcCam); void* ps = Invoke(mGetPos, srcTr); void* pt = Invoke(mGetPos, cTr);
  if (!pk || !ps || !pt) return srcCam;
  V3 k = *(V3*)((char*)pk + 0x10), a = *(V3*)((char*)ps + 0x10), b = *(V3*)((char*)pt + 0x10);
  void* cam = CloneObject(srcCam);                                    // a Transform in, a Transform out, at the source's world pose
  if (!cam) return srcCam;
  SetName(Invoke(m_getGameObject, cam), (std::string(name) + " Camera").c_str());
  V3 c = { k.x + b.x - a.x, k.y + b.y - a.y, k.z + b.z - a.z };
  { void* args[1] = { &c }; Invoke(mSetPos, cam, args); }
  { bool keepWorld = true; void* args[2] = { cTr, &keepWorld }; Invoke(m_setParent, cam, args); }
  DLog("extra turrets: '%s' camera point (%.1f, %.1f, %.1f), source's (%.1f, %.1f, %.1f)", name, c.x, c.y, c.z, k.x, k.y, k.z);
  g_xtCams.push_back({ cam, srcCam, srcTr, cTr, name, false, { Pin(cam), Pin(srcCam), Pin(srcTr), Pin(cTr) } });
  return cam;
}
// Each new slot's own hull part. CrewAI.syncPawnTaskCosts reads WeaponSystem.hull of every gunner task without a null
// check (0x18098f38e), and a shared hull would be switched off by the other slot's select, so the source slot's
// 'Hull Components' HealthPart is copied, moved by the turret's offset, kept inactive (select turns it on with a gun),
// made non-vital and never drawn (Instantiate drops forceRenderingOff; the PT tub would show on the pirate look).
static void* ExtraHullPart(void* srcHull, void* srcTr, void* cTr, const char* name, void* mActive, void* mGetPos, void* mSetPos) {
  static int oVital = -2;
  if (oVital == -2) oVital = FieldOffset("Core", "HealthPart", "vital");
  if (!srcHull || !mGetPos || !mSetPos) return nullptr;
  void* hGo = Invoke(m_getGameObject, srcHull);
  void* act = Invoke(mActive, hGo); bool hOn = act && *(bool*)((char*)act + 0x10);
  bool off = false, on = true; void* aOff[1] = { &off }; void* aOn[1] = { &on };
  if (hOn) Invoke(m_setActive, hGo, aOff);
  void* h = CloneObject(srcHull);
  if (hOn) Invoke(m_setActive, hGo, aOn);
  if (!h) return nullptr;
  void* hTr = Invoke(m_getTransform, h); void* sTr = Invoke(m_getTransform, srcHull);
  std::string nm = std::string(name) + " Hull"; SetName(Invoke(m_getGameObject, h), nm.c_str());
  { bool keepWorld = true; void* a[2] = { Invoke(m_getParent, sTr), &keepWorld }; Invoke(m_setParent, hTr, a); }
  void* ps = Invoke(mGetPos, srcTr); void* pc = Invoke(mGetPos, cTr); void* ph = Invoke(mGetPos, sTr);
  if (ps && pc && ph) {
    V3 a = *(V3*)((char*)ps + 0x10), b = *(V3*)((char*)pc + 0x10), k = *(V3*)((char*)ph + 0x10);
    V3 w = { k.x + b.x - a.x, k.y + b.y - a.y, k.z + b.z - a.z }; void* args[1] = { &w }; Invoke(mSetPos, hTr, args);
  }
  std::vector<void*> rs; int kept = 0; std::vector<std::string> none;
  CollectRenderersExcept(hTr, 0, none, rs, &kept);
  for (void* r : rs) { bool t = true; void* a[1] = { &t }; Invoke(g_mapi.forceOff, r, a); g_forcedOff.insert(*(void**)((char*)r + 0x10)); }
  if (oVital >= 0) *(bool*)((char*)h + oVital) = false;
  // [NonSerialized] fields come out of Instantiate as 0: maxHP = MAXHp * the three multipliers = 0, so the part reads as
  // destroyed and its gun's VisualReactor.checkDamage (hp <= 0) throbs red. Copy them, the HP and the team codes.
  static int oMul[3] = { -2 }, oHp = -1, oEnt = -1, oTeam = -1, oMax = -1;
  if (oMul[0] == -2) {
    oMul[0] = FieldOffset("Core", "HealthPart", "multiplierMAX"); oMul[1] = FieldOffset("Core", "HealthPart", "multiplierProgressionEngine");
    oMul[2] = FieldOffset("Core", "HealthPart", "multiplierUpgradeEngine"); oHp = FieldOffset("Core", "HealthPart", "_hp");
    oEnt = FieldOffset("Core", "HealthPart", "entityCode"); oTeam = FieldOffset("Core", "HealthPart", "teamCode"); oMax = FieldOffset("Core", "HealthPart", "MAXHp");
  }
  for (int o : oMul) if (o >= 0) *(float*)((char*)h + o) = *(float*)((char*)srcHull + o);
  if (oHp >= 0) *(float*)((char*)h + oHp) = *(float*)((char*)srcHull + oHp);
  // the new tubs stand at the hull edge where shells land (the stock ones sit inboard): twice the HP, or every few hits the
  // destroyed mount throws its gunner overboard (GunMount.FixedUpdateMe, gunboat test 12-06)
  if (oMax >= 0 && oHp >= 0) { *(int*)((char*)h + oMax) *= 2; *(float*)((char*)h + oHp) *= 2; }
  if (oEnt >= 0) *(int*)((char*)h + oEnt) = *(int*)((char*)srcHull + oEnt);
  if (oTeam >= 0) *(int*)((char*)h + oTeam) = *(int*)((char*)srcHull + oTeam);
  return h;
}
static std::vector<void*> g_xtAdded;                                 // every extra slot made (battle boat and showroom boats); dead ones pruned
static void* g_xtSrcOff[16]; static int g_xtSrcOffN = 0;              // sources switched off during AddExtraTurrets (back on at the end, or on a fault)
static void ExtraTurretSourcesOn() {
  bool on = true; void* a[1] = { &on };
  for (int i = 0; i < g_xtSrcOffN; i++) Invoke(m_setActive, g_xtSrcOff[i], a);
  g_xtSrcOffN = 0;
}
static volatile int g_xtStep = 0;                                    // last step AddExtraTurrets reached (for the fault line)
static void AddExtraTurrets(void* boat, void* coll, const char* where, const std::vector<XtSpec>& specs) {
  g_xtStep = 1;
  static bool ok = false, tried = false;
  static void *wsCls = nullptr, *wsType = nullptr, *slotCls = nullptr, *mActive = nullptr, *mGetPos = nullptr, *mSetPos = nullptr; static void* (*arrNew)(void*, size_t) = nullptr;
  static int oName = -1, oSym = -1;
  static int oWm = -1, oSystems = -1, oHull = -1, oMounts = -1, oSel = -1, oSelIdx = -1, oAssigned = -1, oSlots = -1;
  static int sName = -1, sHide = -1, sMain = -1, sObjC = -1, sConf = -1, sOff = -1, sCam = -1, sColl = -1;
  if (!tried) {
    tried = true;
    wsCls = FindClass("Core", "WeaponSystem"); wsType = wsCls ? il2cpp_type_get_object(il2cpp_class_get_type(wsCls)) : nullptr;
    slotCls = FindClass("Core.Customization", "CustomSlot");
    arrNew = (void* (*)(void*, size_t))GetProcAddress(g_ga, "il2cpp_array_new");
    { void* go = FindClass("UnityEngine", "GameObject"); mActive = go ? FindMethod(go, "get_activeSelf", 0) : nullptr; }   // the global one is set only later (seat icons)
    { void* tr = FindClass("UnityEngine", "Transform"); mGetPos = tr ? FindMethod(tr, "get_position", 0) : nullptr; mSetPos = tr ? FindMethod(tr, "set_position", 1) : nullptr; }
    oWm = FieldOffset("Core", "CombatEntity", "weaponManager"); oSystems = FieldOffset("Core", "WeaponManager", "systems");
    oName = FieldOffset(wsCls, "displayName"); oSym = FieldOffset(wsCls, "symmetric");
    oHull = FieldOffset(wsCls, "hull"); oMounts = FieldOffset(wsCls, "mounts"); oSel = FieldOffset(wsCls, "selected");
    oSelIdx = FieldOffset(wsCls, "selectedIndex"); oAssigned = FieldOffset(wsCls, "assignedIndex");
    oSlots = FieldOffset("Core.Customization", "CustomCollection", "slots");
    sName = FieldOffset(slotCls, "name"); sHide = FieldOffset(slotCls, "hide"); sMain = FieldOffset(slotCls, "mainObject");
    sObjC = FieldOffset(slotCls, "objectConflicts"); sConf = FieldOffset(slotCls, "conflicts"); sOff = FieldOffset(slotCls, "entireSlotIsOffensive");
    sCam = FieldOffset(slotCls, "cameraPoint"); sColl = FieldOffset(slotCls, "collection");
    ok = wsCls && wsType && slotCls && arrNew && mActive && oWm >= 0 && oSystems >= 0 && oHull >= 0 && oMounts >= 0 && oSel >= 0 && oSelIdx >= 0 && oAssigned >= 0 && oSlots >= 0 &&
         sName >= 0 && sMain >= 0 && sObjC >= 0 && sConf >= 0 && sCam >= 0 && sColl >= 0 && ModelApiReady();
    if (!ok) Log("extra turrets: a lookup failed (activeSelf %p WeaponSystem %p CustomSlot %p array_new %p weaponManager %d systems %d hull %d mounts %d slots %d slot fields %d/%d/%d/%d/%d/%d); no extra turrets",
                 mActive, wsCls, slotCls, arrNew, oWm, oSystems, oHull, oMounts, oSlots, sName, sMain, sObjC, sConf, sCam, sColl);
  }
  if (!ok || !boat || !coll || specs.empty()) return;
  void* boatTr = Invoke(m_getTransform, boat);
  void* wsTr = boatTr ? ChildNamed(boatTr, "Weapon Systems") : nullptr;
  void* wm = *(void**)((char*)boat + oWm);
  void* sys = wm ? *(void**)((char*)wm + oSystems) : nullptr;
  void* slots = *(void**)((char*)coll + oSlots);
  if (!wsTr || !wm || !sys || !slots) { Log("extra turrets (%s): no Weapon Systems / WeaponManager / slots (%p %p %p %p)", where, wsTr, wm, sys, slots); return; }
  g_xtStep = 2;
  int n = ArrLen(sys), nSlots0 = ListCount(slots);
  std::vector<void*> added;
  std::string text;
  g_xtSrcOffN = 0;
  int already = 0;
  for (const XtSpec& sp : specs) {
    if (void* there = ChildNamed(wsTr, sp.name.c_str())) {            // the battle boat keeps its slots; the showroom boat is new each visit
      void* tws = Invoke(g_mapi.getComponent, there, (void**)&wsType);
      if (std::find(g_xtAdded.begin(), g_xtAdded.end(), tws) != g_xtAdded.end()) already++;
      else Log("extra turrets (%s): '%s' is already a slot of the donor; not added (pick another name)", where, sp.name.c_str());
      continue;
    }
    const struct { const char *name, *from; float x, y, z; } e = { sp.name.c_str(), sp.from.c_str(), sp.x, sp.y, sp.z };
    void* srcTr = ChildNamed(wsTr, e.from);
    void* srcWs = srcTr ? Invoke(g_mapi.getComponent, srcTr, (void**)&wsType) : nullptr;
    if (!srcWs) { Log("extra turrets (%s): no '%s' to copy for '%s'", where, e.from, e.name); continue; }
    void* srcSlot = nullptr;
    for (int i = 0; i < ListCount(slots); i++) { void* sl = ListAt(slots, i); if (sl && *(void**)((char*)sl + sMain) == srcWs) { srcSlot = sl; break; } }
    if (!srcSlot) { Log("extra turrets (%s): '%s' has no CustomSlot; '%s' not added", where, e.from, e.name); continue; }
    g_xtStep = 10;
    void* srcGo = Invoke(m_getGameObject, srcTr);
    void* act = Invoke(mActive, srcGo); bool srcOn = act && *(bool*)((char*)act + 0x10);
    bool off = false, on = true; void* aOff[1] = { &off }; void* aOn[1] = { &on };
    // an inactive source gives an inactive copy: no Awake yet. Sources stay off until every copy exists: switching one back
    // on runs its first Awake (the mod's Inject adds 183 guns), and the next copy would take those along.
    if (srcOn && g_xtSrcOffN < 16) { Invoke(m_setActive, srcGo, aOff); g_xtSrcOff[g_xtSrcOffN++] = srcGo; }
    void* cloneWs = CloneObject(srcWs);                                 // clone the component: m_getTransform is Component's, not GameObject's
    void* cloneGo = cloneWs ? Invoke(m_getGameObject, cloneWs) : nullptr;
    if (!cloneGo) { Log("extra turrets (%s): Instantiate of '%s' failed", where, e.from); continue; }
    g_xtStep = 11;
    void* cTr = Invoke(m_getTransform, cloneWs);
    SetName(cloneGo, e.name);
    { bool keepWorld = false; void* a[2] = { wsTr, &keepWorld }; Invoke(m_setParent, cTr, a); }
    V3 pos = { e.x, e.y, e.z }, one = { 1, 1, 1 };
    void* rb = Invoke(m_getLocalRot, srcTr); Q4 rot = rb ? *(Q4*)((char*)rb + 0x10) : Q4{ 0, 0, 0, 1 };
    { void* a[1] = { &pos }; Invoke(m_setLocalPos, cTr, a); } { void* a[1] = { &rot }; Invoke(m_setLocalRot, cTr, a); } { void* a[1] = { &one }; Invoke(m_setLocalScale, cTr, a); }
    g_xtStep = 12;
    void* cws = Invoke(g_mapi.getComponent, cTr, (void**)&wsType);
    if (!cws) { Log("extra turrets (%s): '%s' copy has no WeaponSystem", where, e.name); continue; }
    // empty: only mounts[0] ('None') active, so Awake picks index 0; no shared hull part
    void* mounts = *(void**)((char*)cws + oMounts);
    int nm = mounts ? ListCount(mounts) : 0;
    for (int i = 0; i < nm; i++) { void* m = ListAt(mounts, i); if (!m) continue; bool want = i == 0; void* a[1] = { &want }; Invoke(m_setActive, Invoke(m_getGameObject, m), a); }
    if (nm > 0) SetRef(cws, (char*)cws + oSel, ListAt(mounts, 0));
    *(int*)((char*)cws + oSelIdx) = 0;
    *(int*)((char*)cws + oAssigned) = n + (int)added.size();
    SetRef(cws, (char*)cws + oHull, ExtraHullPart(*(void**)((char*)srcWs + oHull), srcTr, cTr, e.name, mActive, mGetPos, mSetPos));
    if (oName >= 0) SetRef(cws, (char*)cws + oName, il2cpp_string_new(e.name));   // the loadout row title (SlotElementUI.setObject)
    if (oSym >= 0) SetRef(cws, (char*)cws + oSym, nullptr);
    // gun models: the copy's stock gun meshes that a model hid stay hidden on the clone (Instantiate drops forceRenderingOff)
    std::vector<void*> rs, rc; int kept = 0; std::vector<std::string> none;
    CollectRenderersExcept(srcTr, 0, none, rs, &kept); CollectRenderersExcept(cTr, 0, none, rc, &kept);
    g_xtStep = 13;
    int hid = 0;
    if (rs.size() == rc.size())
      for (size_t i = 0; i < rs.size(); i++) if (g_forcedOff.count(*(void**)((char*)rs[i] + 0x10))) {
        bool t = true; void* a[1] = { &t }; Invoke(g_mapi.forceOff, rc[i], a); g_forcedOff.insert(*(void**)((char*)rc[i] + 0x10)); hid++;
      }
    g_xtStep = 14;
    Invoke(m_setActive, cloneGo, aOn);                                  // on the inactive copy it stays inactive in the hierarchy
    // its own CustomSlot: fresh conflict lists (null lists throw in CustomSlot.select)
    g_xtStep = 15;
    void* sl = il2cpp_object_new(slotCls);
    void* lo = *(void**)((char*)srcSlot + sObjC); void* lc = *(void**)((char*)srcSlot + sConf);
    void* nlo = lo ? EmptyListLike(lo) : nullptr; void* nlc = lc ? EmptyListLike(lc) : nullptr;
    if (!sl || !nlo || !nlc) { Log("extra turrets (%s): could not make the CustomSlot for '%s'", where, e.name); continue; }
    SetRef(sl, (char*)sl + sName, il2cpp_string_new(e.name));
    if (sHide >= 0) *(bool*)((char*)sl + sHide) = false;
    SetRef(sl, (char*)sl + sMain, cws);
    SetRef(sl, (char*)sl + sObjC, nlo); SetRef(sl, (char*)sl + sConf, nlc);
    if (sOff >= 0) *(bool*)((char*)sl + sOff) = false;
    SetRef(sl, (char*)sl + sCam, ExtraCameraPoint(*(void**)((char*)srcSlot + sCam), srcTr, cTr, e.name, mGetPos, mSetPos));
    SetRef(sl, (char*)sl + sColl, coll);
    g_xtStep = 16;
    if (!ListAdd(slots, sl)) { Log("extra turrets (%s): could not add the CustomSlot for '%s'", where, e.name); continue; }
    added.push_back(cws); g_xtAdded.push_back(cws);
    char buf[160]; snprintf(buf, sizeof buf, " '%s' at (%.1f, %.1f, %.1f) from %s (%d mounts, %d model meshes hidden);", e.name, e.x, e.y, e.z, e.from, nm, hid);
    text += buf;
  }
  ExtraTurretSourcesOn();
  if (added.empty()) { if (already) DLog("extra turrets (%s): already there (%d)", where, already); return; }
  g_xtStep = 20;
  void* grown = arrNew(wsCls, (size_t)n + added.size());
  if (!grown) { Log("extra turrets (%s): il2cpp_array_new failed; the new slots are not in WeaponManager.systems", where); return; }
  for (int i = 0; i < n; i++) SetRef(grown, (char*)ArrData(grown) + 8 * (size_t)i, ArrAt(sys, i));
  for (size_t k = 0; k < added.size(); k++) SetRef(grown, (char*)ArrData(grown) + 8 * ((size_t)n + k), added[k]);
  SetRef(wm, (char*)wm + oSystems, grown);
  Log("extra turrets (%s): systems %d -> %d, CustomSlots %d -> %d:%s", where, n, n + (int)added.size(), nSlots0, ListCount(slots), text.c_str());
}
static void AddExtraTurretsGuarded(void* boat, void* coll, const char* where, const std::vector<XtSpec>& specs) {
  static int faults = 0;
  if (faults >= 3) return;
  __try { AddExtraTurrets(boat, coll, where, specs); }
  __except (EXCEPTION_EXECUTE_HANDLER) {
    __try { ExtraTurretSourcesOn(); } __except (EXCEPTION_EXECUTE_HANDLER) {}
    if (++faults >= 3) Log("extra turrets: faults; no more extra turrets this session"); else Log("extra turrets (%s): fault at step %d", where, g_xtStep); }
}
// [boat] strip=Name,Name (the PT gunboat, traced 12-06): torpedo launchers taken off the copy. The
// loadout screen's torpedo list (fillCraftSlotsTorpedoes 0x1808E7EB0), the HUD and the firing read WeaponManager.launchers;
// the cost (getTotalCost 0x1808ED450) and the save walk CustomCollection.slots. So each named launcher's GameObject is
// switched off, its CustomSlot leaves the slots list and launchers[] is written again without it (no nulls: the torpedo
// list does not check for them). A second run finds nothing to take off.
static void StripLaunchers(void* boat, void* coll, const char* where, const std::string& strip) {
  static int oWm = -2, oLaunch = -1, oSlots = -1, sMain = -1; static void* lCls = nullptr; static void* (*arrNew)(void*, size_t) = nullptr;
  if (strip.empty() || !boat || !coll) return;
  if (oWm == -2) {
    oWm = FieldOffset("Core", "CombatEntity", "weaponManager"); oLaunch = FieldOffset("Core", "WeaponManager", "launchers");
    oSlots = FieldOffset("Core.Customization", "CustomCollection", "slots"); sMain = FieldOffset("Core.Customization", "CustomSlot", "mainObject");
    lCls = FindClass("Core", "TorpedoLauncher"); arrNew = (void* (*)(void*, size_t))GetProcAddress(g_ga, "il2cpp_array_new");
    if (oWm < 0 || oLaunch < 0 || oSlots < 0 || sMain < 0 || !lCls || !arrNew)
      Log("gunboat: MISSING PIECES (weaponManager %d launchers %d slots %d mainObject %d TorpedoLauncher %p array_new %p); torpedoes stay", oWm, oLaunch, oSlots, sMain, lCls, (void*)arrNew);
  }
  if (oWm < 0 || oLaunch < 0 || oSlots < 0 || sMain < 0 || !lCls || !arrNew) return;
  std::vector<std::string> names; { std::string cur; for (char ch : strip + ",") { if (ch != ',') { cur += ch; continue; }
    size_t a = cur.find_first_not_of(" 	"), b = cur.find_last_not_of(" 	"); if (a != std::string::npos) names.push_back(cur.substr(a, b - a + 1)); cur.clear(); } }
  void* wm = *(void**)((char*)boat + oWm);
  void* arr = wm ? *(void**)((char*)wm + oLaunch) : nullptr;
  void* slots = *(void**)((char*)coll + oSlots);
  if (!arr || !slots) { Log("gunboat (%s): no launchers or slots (%p %p)", where, arr, slots); return; }
  int n = ArrLen(arr), slots0 = ListCount(slots);
  std::vector<void*> keep; std::string off; std::vector<bool> hit(names.size(), false);
  for (int i = 0; i < n; i++) {
    void* L = ArrAt(arr, i); if (!L) continue;
    std::string nm = NameOf(L);
    size_t k = 0; while (k < names.size() && names[k] != nm) k++;
    if (k == names.size()) { keep.push_back(L); continue; }
    hit[k] = true;
    bool f = false; void* a[1] = { &f }; Invoke(m_setActive, Invoke(m_getGameObject, L), a);
    for (int j = ListCount(slots) - 1; j >= 0; j--) { void* sl = ListAt(slots, j); if (sl && *(void**)((char*)sl + sMain) == L) ListRemoveAt(slots, j); }
    off += " '" + nm + "'";
  }
  if ((int)keep.size() == n) { DLog("gunboat (%s): no launcher left to take off", where); return; }
  void* grown = arrNew(lCls, keep.size());
  if (!grown) { Log("gunboat (%s): il2cpp_array_new failed; launchers[] unchanged", where); return; }
  for (size_t i = 0; i < keep.size(); i++) SetRef(grown, (char*)ArrData(grown) + 8 * i, keep[i]);
  SetRef(wm, (char*)wm + oLaunch, grown);
  std::string missing; for (size_t k = 0; k < names.size(); k++) if (!hit[k]) missing += " '" + names[k] + "'";
  Log("gunboat (%s): launchers %d -> %d, CustomSlots %d -> %d, off:%s%s%s", where, n, (int)keep.size(), slots0, ListCount(slots), off.c_str(),
      missing.empty() ? "" : "; not found among launchers:", missing.c_str());
}
static void StripLaunchersGuarded(void* boat, void* coll, const char* where, const std::string& strip) {
  static int faults = 0; if (faults >= 3) return;
  __try { StripLaunchers(boat, coll, where, strip); } __except (EXCEPTION_EXECUTE_HANDLER) { if (++faults >= 3) Log("gunboat: strip faults; off"); else Log("gunboat (%s): strip fault", where); }
}

// ---- a copy's roster card: own type label and silhouette. ItemBoatType's ctor (0x18086B300, called directly from
// InventoryBoatType.startSequence, so a code detour) copies the boat type's entityTitle into _desc and its
// entitySilhouette into _sprite; for a copy's class they are overwritten after it runs. The label is [boat] title, the
// picture <model>_silhouette.png next to the model (512x171, white, shape in alpha; tools/silhouette.py).
static void (*g_itemBoatCtorOrig)(void*, void*, void*) = nullptr;
static void* ExtraSilhouette(BoatDef& d) {
  static void *create = nullptr, *hideFlags = nullptr;
  if (d.sprite && Alive(d.sprite)) return d.sprite;
  if (d.sprite) { d.sprite = nullptr; d.spriteTried = false; }        // destroyed with a scene: build it again
  if (d.spriteTried || d.model.empty()) return nullptr;
  d.spriteTried = true;
  if (!create) { void* sk = FindClass("UnityEngine", "Sprite"); create = sk ? FindMethod(sk, "Create", 4) : nullptr;
                 void* uo = FindClass("UnityEngine", "Object"); hideFlags = uo ? FindMethod(uo, "set_hideFlags", 1) : nullptr; }
  std::string base = ModelBase(d), path = base + "_silhouette.png";
  void* tex = nullptr;
  if (!create || base.empty() || LoadPngTex(path, &tex)) { Log("boat roster: %s missing or unreadable (Sprite.Create %p); the %s card keeps the %s picture", path.c_str(), create, d.cls.c_str(), d.donor.c_str()); return nullptr; }
  float rect[4] = { 0, 0, 512, 171 }, pivot[2] = { 0.5f, 0.5f }, ppu = 28.444445f;   // as '[Silhouette] PT-109'
  void* a[4] = { tex, rect, pivot, &ppu };
  void* got = Invoke(create, nullptr, a);
  if (!got) { Log("boat roster: Sprite.Create failed for %s", path.c_str()); return nullptr; }
  if (hideFlags) { int keep = 32; void* h[1] = { &keep }; Invoke(hideFlags, got, h); }
  Pin(got);
  d.sprite = got;
  return got;
}
static void SafeGrowRosterPanels();                                    // below
static void AfterItemBoatCtor(void* self, void* coll) {
  // the roster builds a card per boat right here, so the panels are sized while it is on screen (12-11: the 5 s tick never
  // got to it and the roster looped)
  static DWORD grownAt = 0; if (GetTickCount() - grownAt > 500) { grownAt = GetTickCount(); SafeGrowRosterPanels(); }
  BoatDef* d = coll ? BoatOfClass(CollClass(coll)) : nullptr;
  if (!d) return;
  static int oDesc = -2, oSprite = -2;
  if (oDesc == -2) { oDesc = FieldOffset("Core.BoatTypeManagement", "ItemBoatType", "_desc"); oSprite = FieldOffset("Core.BoatTypeManagement", "ItemBoatType", "_sprite"); }
  if (!d->title.empty() && oDesc >= 0) SetRef(self, (char*)self + oDesc, il2cpp_string_new(d->title.c_str()));
  void* sp = oSprite >= 0 ? ExtraSilhouette(*d) : nullptr;
  if (sp) SetRef(self, (char*)self + oSprite, sp);
  static DWORD toldAt = 0;
  if (GetTickCount() - toldAt > 10000) { toldAt = GetTickCount(); Log("boat roster: card %s (%s) label '%s', silhouette %s", CollName(coll).c_str(), d->cls.c_str(), d->title.empty() ? "(stock)" : d->title.c_str(), sp ? "ok" : "stock"); }
}
static void Hooked_ItemBoatCtor(void* self, void* coll, void* mi) {
  g_itemBoatCtorOrig(self, coll, mi);
  static int faults = 0;
  if (g_boats.empty() || !g_xc.ok || !self || faults >= 3) return;
  __try { AfterItemBoatCtor(self, coll); }
  __except (EXCEPTION_EXECUTE_HANDLER) { if (++faults >= 3) Log("boat roster: faults; the extra boats' cards keep the donor look"); }
}

// ---- the crew screen header: InventoryCharactersEntry.fillCraftHeader 0x1808BF6A0 (only called from
// RosterManagerCharacters.OnEnable) writes the boat type's entityTitle and entitySilhouette, which a pack boat shares with
// its donor. After OnEnable each header whose crewOverride (set there to the boat's CrewManager) is a pack boat's gets
// the pack's title and card picture.
static void (*g_rmcOnEnableOrig)(void*, void*) = nullptr;
static void FixCrewHeaders(void* self) {
  static int oEntries = -2, oHdr = -1, oCrew = -1, oTitle = -1, oImage = -1, oCm = -1; static void *setText = nullptr, *setSprite = nullptr;
  if (oEntries == -2) {
    void* rm = FindClass("Core.CharacterManagement", "RosterManagerCharacters");
    oEntries = rm ? FieldOffset(rm, "charactersEntries") : -1;
    void *it = nullptr, *ek = nullptr, *k; while (rm && (k = il2cpp_class_get_nested_types(rm, &it))) if (!strcmp(il2cpp_class_get_name(k), "InventoryCharactersEntry")) ek = k;
    oHdr = ek ? FieldOffset(ek, "craftHeader") : -1; oCrew = ek ? FieldOffset(ek, "crewOverride") : -1;
    oTitle = FieldOffset("Core.CharacterManagement", "CraftHeaderUI", "title_class"); oImage = FieldOffset("Core.CharacterManagement", "CraftHeaderUI", "image_class");
    oCm = FieldOffset("Core", "CombatEntity", "crewManager");
    void* t = FindClass("TMPro", "TMP_Text"); setText = t ? FindMethod(t, "set_text", 1) : nullptr;
    void* im = FindClass("UnityEngine.UI", "Image"); setSprite = im ? FindMethod(im, "set_sprite", 1) : nullptr;
    if (oEntries < 0 || oHdr < 0 || oCrew < 0 || oTitle < 0 || oImage < 0 || oCm < 0 || !setText || !setSprite)
      Log("crew header: MISSING PIECES (entries %d header %d crew %d title %d image %d crewManager %d set_text %p set_sprite %p); pack boats show the donor's title",
          oEntries, oHdr, oCrew, oTitle, oImage, oCm, setText, setSprite);
  }
  if (oEntries < 0 || oHdr < 0 || oCrew < 0 || oTitle < 0 || oImage < 0 || oCm < 0 || !setText || !setSprite) return;
  void* list = *(void**)((char*)self + oEntries);
  for (int i = 0, n = list ? ListCount(list) : 0; i < n; i++) {
    void* e = ListAt(list, i); if (!e) continue;
    void* hdr = *(void**)((char*)e + oHdr); void* cm = *(void**)((char*)e + oCrew);
    if (!hdr || !cm) continue;
    BoatDef* d = nullptr; for (BoatDef& b : g_boats) if (b.craft && Alive(b.craft) && *(void**)((char*)b.craft + oCm) == cm) d = &b;
    if (!d) continue;
    void* txt = *(void**)((char*)hdr + oTitle); void* img = *(void**)((char*)hdr + oImage);
    if (txt && !d->title.empty()) { void* a[1] = { il2cpp_string_new(d->title.c_str()) }; Invoke(setText, txt, a); }
    void* sp = ExtraSilhouette(*d);
    if (img && sp) { void* a[1] = { sp }; Invoke(setSprite, img, a); }
    static std::set<std::string> told;
    if (told.insert(d->cls).second) Log("crew header: %s shows '%s', picture %s", d->cls.c_str(), d->title.empty() ? "(stock)" : d->title.c_str(), sp ? "ok" : "stock");
  }
}
static void Hooked_RmcOnEnable(void* self, void* mi) {
  g_rmcOnEnableOrig(self, mi);
  static int faults = 0;
  if (g_boats.empty() || !self || faults >= 3) return;
  __try { FixCrewHeaders(self); } __except (EXCEPTION_EXECUTE_HANDLER) { if (++faults >= 3) Log("crew header: faults; off"); }
}

// One boat into GameManager.playerCrafts (from ExtraBoatAdd's pass over g_boats, or for a placeholder made at load).
// A boat that is already there is left alone; an id that is a stock class or a donor that is not a stock boat is refused
// for the session (BoatDef.refused: never matched by class, so never saved).
static void AddBoat(void* gm, BoatDef& d) {
  static int offList = -1, oCraft = -1, oNav = -1, oPreset = -1, oAlt = -1;
  static void *m_activeSelf = nullptr, *m_getScene = nullptr, *m_moveToScene = nullptr;
  if (d.refused || !ExtraLookups()) return;
  if (offList < 0) {
    offList = FieldOffset("Core", "GameManager", "playerCrafts");
    void* go = FindClass("UnityEngine", "GameObject");
    m_activeSelf = go ? FindMethod(go, "get_activeSelf", 0) : nullptr;
    m_getScene = go ? FindMethod(go, "get_scene", 0) : nullptr;
    void* sm = FindClass("UnityEngine.SceneManagement", "SceneManager");
    m_moveToScene = sm ? FindMethod(sm, "MoveGameObjectToScene", 2) : nullptr;
  }
  void* list = offList >= 0 ? *(void**)((char*)gm + offList) : nullptr;
  int n = ListCount(list);
  if (n <= 0) return;
  if (!m_activeSelf) { Log("extra boat: GameObject.get_activeSelf missing; %s not added", d.cls.c_str()); return; }
  void* ncClass = il2cpp_object_get_class(ListAt(list, 0));
  if (oCraft < 0) {
    oCraft = FieldOffset(ncClass, "craft"); oNav = FieldOffset(ncClass, "nav");
    oPreset = FieldOffset(ncClass, "campaignLoadoutPreset"); oAlt = FieldOffset(ncClass, "nonPlayerAlternative");
  }
  if (oCraft < 0 || oNav < 0 || oPreset < 0 || oAlt < 0) { Log("extra boat: NavigableCraft fields missing (%d %d %d %d); %s not added", oCraft, oNav, oPreset, oAlt, d.cls.c_str()); return; }

  int at = -1; std::string all;
  for (int i = 0; i < n; i++) {
    void* e = ListAt(list, i); void* c = e ? *(void**)((char*)e + oCraft) : nullptr;
    std::string cls = c ? CraftClass(c, g_xc.offClass) : "(empty)";
    all += (i ? ", " : "") + cls;
    if (SameText(cls, d.cls)) {
      if (c && c == d.craft) { DLog("extra boat: %s is already in playerCrafts", d.cls.c_str()); return; }
      d.refused = true; Log("extra boat: %s (%s) REFUSED: the id is a stock boat's class (%s); pick another id", d.cls.c_str(), d.source.c_str(), cls.c_str()); return;
    }
    if (at < 0 && cls == d.donor && !BoatOfCraft(c)) at = i;
  }
  if (at < 0) {
    d.refused = true;
    Log("extra boat: %s (%s) REFUSED: donor '%s' is not a stock player boat (player boats: %s)", d.cls.c_str(), d.source.c_str(), d.donor.c_str(), all.c_str());
    return;
  }

  void* entry = ListAt(list, at);
  void* stock = *(void**)((char*)entry + oCraft);
  void* stockGo = Invoke(m_getGameObject, stock); void* stockTr = Invoke(m_getTransform, stock);
  void* parent = Invoke(m_getParent, stockTr);
  void* act = Invoke(m_activeSelf, stockGo); bool stockActive = act && *(bool*)((char*)act + 0x10);

  bool off = false, on = true; void* aOff[1] = { &off }; void* aOn[1] = { &on };
  if (stockActive) Invoke(m_setActive, stockGo, aOff);                 // an inactive original gives an inactive copy
  void* clone = CloneObject(stock);
  if (stockActive) Invoke(m_setActive, stockGo, aOn);
  if (!clone) { Log("extra boat: Instantiate threw; %s not added", d.cls.c_str()); return; }
  void* cloneGo = Invoke(m_getGameObject, clone); void* cloneTr = Invoke(m_getTransform, clone);
  std::string goName = d.cls + " Player";
  SetName(cloneGo, goName.c_str());
  void* coll = CollOf(clone);
  if (!coll) { Log("extra boat: the copy has no CustomCollection; %s not added", d.cls.c_str()); return; }
  SetCollClass(coll, d.cls);                                    // writes collectionClass and parameters['Class']
  { bool stay = false; void* a[2] = { parent, &stay }; Invoke(m_setParent, cloneTr, a); }   // the 1-arg SetParent ignores a[1]
  if (!parent) {                                                       // a root object: put it in the stock boat's scene
    void* scene = m_getScene ? Invoke(m_getScene, stockGo) : nullptr;  // boxed Scene: its handle after the 0x10 header
    if (scene && m_moveToScene) { void* a[2] = { cloneGo, (char*)scene + 0x10 }; Invoke(m_moveToScene, nullptr, a); }
    else Log("extra boat: the stock boat is a root object and the copy could not be moved to its scene (get_scene %p MoveGameObjectToScene %p)", m_getScene, m_moveToScene);
  }

  void* nav = *(void**)((char*)entry + oNav); void* cloneNav = nav; const char* navWhere = "none"; void* sharedNav = nullptr;
  if (nav) {
    void* navTr = Invoke(m_getTransform, nav);
    if (IsUnder(navTr, stockTr)) { cloneNav = FindChildComponent(clone, "Core", "NavigationObject"); navWhere = cloneNav ? "inside the boat, the copy's own" : "inside the boat, but the copy has none (shared)"; if (!cloneNav) cloneNav = nav; }
    else { navWhere = "outside the boat (shared with the stock boat)"; sharedNav = nav; }   // RepointNav moves it to whichever boat sails
  }

  void* nc = il2cpp_object_new(ncClass);
  { void* ctor = il2cpp_class_get_method_from_name(ncClass, ".ctor", 0); if (ctor) Invoke(ctor, nc); }
  SetRef(nc, (char*)nc + oCraft, clone);
  SetRef(nc, (char*)nc + oNav, cloneNav);
  SetRef(nc, (char*)nc + oPreset, *(void**)((char*)entry + oPreset));
  SetRef(nc, (char*)nc + oAlt, *(void**)((char*)entry + oAlt));     // partners and the AI see the donor ("PT-109 Callin")
  // Gun models hide the stock gun meshes with Renderer.forceRenderingOff, which Instantiate does not copy: a stock boat
  // that already had its mod guns would show the stock guns over the models on the copy. get_forceRenderingOff is
  // stripped, so the stock side is checked against the renderers the gun models hid (g_forcedOff).
  {
    std::vector<void*> rs, rc; int kept = 0; std::vector<std::string> none;
    bool api = g_mapi.forceOff && g_mapi.getComponent && g_mapi.childCount && g_mapi.rendererType;
    if (api) { CollectRenderersExcept(stockTr, 0, none, rs, &kept); CollectRenderersExcept(cloneTr, 0, none, rc, &kept); }
    int copied = 0;
    if (rs.size() == rc.size())
      for (size_t i = 0; i < rs.size(); i++) if (g_forcedOff.count(*(void**)((char*)rs[i] + 0x10))) {
        bool t = true; void* a[1] = { &t }; Invoke(g_mapi.forceOff, rc[i], a); copied++;
        g_forcedOff.insert(*(void**)((char*)rc[i] + 0x10));             // the extra turret clones copy this rule from the copy
      }
    DLog("extra boat: %d hidden stock gun meshes hidden on the copy too (%d/%d renderers%s)", copied, (int)rs.size(), (int)rc.size(),
         !api ? ", the gun model API is not ready" : rs.size() != rc.size() ? ", trees differ: nothing copied" : "");
  }
  if (d.scale != 1.0f) {                                               // the whole boat: hull, colliders, float points, deck, seats
    V3 s = { d.scale, d.scale, d.scale }; void* a[1] = { &s }; Invoke(m_setLocalScale, cloneTr, a);
    Log("extra boat: %s scaled x%.2f (crew are shrunk back to normal size each frame)", d.cls.c_str(), d.scale);
  }
  SafeExtraCamera(d, clone);
  AddExtraTurretsGuarded(clone, coll, "battle boat", d.slots);
  StripLaunchersGuarded(clone, coll, "battle boat", d.strip);
  ApplyExtraModelGuarded(d, cloneTr);
  if (!ListAdd(list, nc)) { Log("extra boat: could not add %s to playerCrafts; the copy stays unused", d.cls.c_str()); return; }
  d.craft = clone; d.stock = stock; d.nav = sharedNav; g_cloneLastPc = (void*)-1;
  Pin(clone); Pin(stock);
  Log("extra boat: registered %s%s from %s as playerCrafts[%d] (copy of '%s' entry %d, copy %p, GameObject '%s', stock was %s, parent %s, nav %s, preset %p, non-player name '%s')",
      d.cls.c_str(), d.placeholder ? " (PLACEHOLDER: its pack is missing)" : "", d.source.c_str(), n, NameOf(stockGo).c_str(), at, clone, goName.c_str(), stockActive ? "active" : "inactive",
      parent ? NameOf(Invoke(m_getGameObject, parent)).c_str() : "(root)", navWhere, *(void**)((char*)entry + oPreset), Str(*(void**)((char*)entry + oAlt)));
}
// Every boat once per GameManager (a boat that failed or came later is added by AddBoat on its own).
static void ExtraBoatAdd(void* gm) {
  if (!ExtraLookups()) { g_cloneGm = gm; return; }
  static int offList = -2; if (offList == -2) offList = FieldOffset("Core", "GameManager", "playerCrafts");
  if (offList < 0 || ListCount(*(void**)((char*)gm + offList)) <= 0) return;   // not filled yet: try again next time
  g_cloneGm = gm;                                                      // one pass per GameManager
  Log("extra boat: adding %d boat(s) to GameManager.playerCrafts (%d player boats now)", (int)g_boats.size(), ListCount(*(void**)((char*)gm + offList)));
  for (size_t i = 0; i < g_boats.size(); i++) AddBoat(gm, g_boats[i]);   // by index: a load hook may add a placeholder meanwhile
}
static void EnsureExtraBoat() {                                        // idempotent: once per GameManager
  if (g_boats.empty()) return;
  if (!g_boatSaveOk) {                                                 // without the save swap a save would hold a class vanilla cannot load
    static bool told = false; if (!told) { told = true; Log("extra boat: the save hook is off (hull camo save lookups); the extra boats are off"); }
    return;
  }
  void* gm = GmInstance();
  if (gm && gm != g_cloneGm) ExtraBoatAdd(gm);
}

// A donor's family: its stock boat and every registered copy of it. They share the donor's nav world (when it sits
// outside the boat) and only one of them may be live.
static std::vector<void*> Family(const std::string& donor) {
  std::vector<void*> v;
  for (BoatDef& d : g_boats) if (d.craft && d.donor == donor)
    for (void* c : { d.craft, d.stock }) if (c && Alive(c) && std::find(v.begin(), v.end(), c) == v.end()) v.push_back(c);
  return v;
}
static const BoatDef* DonorBoatOf(void* pc) {                            // a boat whose donor family pc belongs to
  if (pc) for (BoatDef& d : g_boats) if (d.craft && (d.craft == pc || d.stock == pc)) return &d;
  return nullptr;
}
// CrewNavigation asks MeshNavigationManager.instance.findObject(boat GameObject), which matches objects[i].navigationProxy;
// every nav world that names another member of the live boat's family is pointed at the live boat.
static void* g_cloneMnm = nullptr;
static void RepointNav(void* pc, const std::string& donor) {
  static void* fInst = nullptr; static int offObjects = -1, offProxy = -1; static void* m_refresh = nullptr;
  if (!fInst) {
    void* k = FindClass("Core.MeshNav", "MeshNavigationManager");
    fInst = k ? il2cpp_class_get_field_from_name(k, "instance") : nullptr; offObjects = FieldOffset(k, "objects");
    void* nk = FindClass("Core.MeshNav", "NavigationObject");
    offProxy = FieldOffset(nk, "navigationProxy"); m_refresh = nk ? FindMethod(nk, "refreshDynamics", 0) : nullptr;
    if (!fInst || offObjects < 0 || offProxy < 0) { Log("extra boat: MeshNavigationManager lookups failed (%p %d %d)", fInst, offObjects, offProxy); g_cloneMnm = (void*)1; }
  }
  if (!fInst || offObjects < 0 || offProxy < 0) return;
  void* mnm = nullptr; il2cpp_field_static_get_value(fInst, &mnm);
  if (!mnm) return;                                                    // checked every tick: a battle may set the links after its start
  void* to = Invoke(m_getGameObject, pc);
  std::vector<void*> from;
  for (void* c : Family(donor)) if (c != pc) from.push_back(Invoke(m_getGameObject, c));
  void* arr = *(void**)((char*)mnm + offObjects); int n = ArrLen(arr), moved = 0, there = 0;
  for (int i = 0; i < n; i++) {
    void* no = ArrAt(arr, i); if (!no) continue;
    void** p = (void**)((char*)no + offProxy);
    if (*p == to) there++;
    if (!*p || std::find(from.begin(), from.end(), *p) == from.end()) continue;
    std::string was = Alive(*p) ? NameOf(*p) : std::string("?");
    SetRef(no, p, to); moved++;
    void* exc = nullptr; if (m_refresh) il2cpp_runtime_invoke(m_refresh, no, nullptr, &exc);
    Log("extra boat: MeshNavigationManager %p: nav world '%s' now points at '%s' (was '%s'; refreshDynamics %s)", mnm, NameOf(Invoke(m_getGameObject, no)).c_str(),
        NameOf(to).c_str(), was.c_str(), exc ? "threw" : "done");
  }
  if (!moved && mnm != g_cloneMnm) DLog("extra boat: MeshNavigationManager %p: %d nav worlds, %d already on '%s'", mnm, n, there, NameOf(to).c_str());
  g_cloneMnm = mnm;
}

// Only one boat of a family may be live: an active idle one keeps its crew AI scoring tasks against the shared nav
// world, which then names another boat ("Navigation object of ... is missing" every task). Every other active member is
// switched off; a copy's CrewAI.navigation.craft that names another member of the family is pointed at the copy.
static void SettleCopy(void* pc, const std::string& donor) {
  static void* m_isActive = nullptr; static int offNav = -1, offCraft = -1;
  if (!m_isActive) {
    void* go = FindClass("UnityEngine", "GameObject"); m_isActive = go ? FindMethod(go, "get_activeSelf", 0) : nullptr;
    offNav = FieldOffset(FindClass("Core", "CrewAI"), "navigation"); offCraft = FieldOffset(FindClass("Core", "CrewNavigation"), "craft");
    DLog("extra boat: settle lookups activeSelf %p CrewAI.navigation %d CrewNavigation.craft %d", m_isActive, offNav, offCraft);
  }
  std::vector<void*> fam = Family(donor);
  for (void* c : fam) {
    if (c == pc) continue;
    void* go = Invoke(m_getGameObject, c);
    void* act = m_isActive ? Invoke(m_isActive, go) : nullptr;
    if (act && *(bool*)((char*)act + 0x10)) {
      bool off = false; void* a[1] = { &off }; Invoke(m_setActive, go, a);
      Log("extra boat: '%s' was still active while '%s' sails; switched it off", NameOf(go).c_str(), NameOf(Invoke(m_getGameObject, pc)).c_str());
    }
  }
  if (offNav < 0 || offCraft < 0) return;
  static std::map<void*, void*> lastCraft;
  for (BoatDef& d : g_boats) {
    if (!d.craft || d.donor != donor || !Alive(d.craft)) continue;
    void* ai = FindChildComponent(d.craft, "Core", "CrewAI");
    void* cn = ai ? *(void**)((char*)ai + offNav) : nullptr;
    void** p = cn ? (void**)((char*)cn + offCraft) : nullptr;
    if (!p || *p == lastCraft[d.craft]) continue;
    lastCraft[d.craft] = *p;
    DLog("extra boat: %s's CrewAI %p navigation.craft = %p (%s)", d.cls.c_str(), ai, *p, *p == d.craft ? "its own boat" : "another boat");
    if (*p != d.craft && std::find(fam.begin(), fam.end(), *p) != fam.end()) {
      SetRef(cn, p, d.craft); lastCraft[d.craft] = d.craft;
      Log("extra boat: %s's CrewAI.navigation.craft pointed at its own boat", d.cls.c_str());
    }
  }
}

// ---- ownership: BoatTypeRosterFillMissing gives the player every class in playerCrafts (that is how a new boat is
// granted). Which boats the campaign owns is logged when it changes.
static void* CampaignCurrent() {
  static void* f = nullptr; if (!f) { void* k = FindClass("Core.Campaign", "CampaignState"); f = k ? il2cpp_class_get_field_from_name(k, "_current") : nullptr; }
  void* v = nullptr; if (f) il2cpp_field_static_get_value(f, &v);
  return v;
}
static std::string OwnedBoats(void* state, int offLoadouts, std::set<std::string>* classes) {
  void* list = *(void**)((char*)state + offLoadouts); std::string s; int n = ListCount(list);
  for (int i = 0; i < n; i++) {
    void* c = ListAt(list, i); std::string cls = CollClass(c);
    if (classes) classes->insert(cls);
    s += (i ? ", " : "") + cls + ":" + CollName(c);
  }
  return s;
}
static void OwnedBoatsLog() {
  static int off = -2; if (off == -2) off = FieldOffset("Core.Campaign", "CampaignState", "craftLoadouts");
  void* state = off >= 0 ? CampaignCurrent() : nullptr;
  if (!state) return;
  std::set<std::string> owned; std::string all = OwnedBoats(state, off, &owned);
  static std::string told; if (all == told) return;
  told = all;
  std::string mine;
  for (const BoatDef& d : g_boats) if (d.craft) mine += " " + d.cls + (owned.count(d.cls) ? " owned;" : " not owned yet (the roster adds it);");
  Log("extra boat: the campaign owns %s. Extra boats:%s", all.c_str(), mine.empty() ? " none registered" : mine.c_str());
}

// ---- loadout screen: CraftCustomizationManager.Awake picks its showroom boat by EntityType, so the donor's; while the
// copy is the selected boat, that showroom boat takes the copy's class for this visit (the showroom is rebuilt each
// visit), so the screen loads and writes the extra boat's own entry.
// The loadout list's rows are a premade pool (SlotGroupUI.slots +0x20, serialized); fillSlots 0x18090C9E0 indexes it for
// every listed weapon system without checking its size, so 4 more slots throw ArgumentOutOfRange and leave the rows stuck
// white. Copies of the last row are added (Selector2D.collectButtons finds them by GetComponentsInChildren).
static void GrowSlotRows(void* ccm, int extra) {
  static int oGroup = -2, oRows = -1; static void *mGetSib = nullptr, *mSetSib = nullptr;
  if (oGroup == -2) {
    oGroup = FieldOffset("Core.Customization", "CraftCustomizationManager", "slotGroup"); oRows = FieldOffset("Core.Customization", "SlotGroupUI", "slots");
    void* tr = FindClass("UnityEngine", "Transform");
    mGetSib = tr ? FindMethod(tr, "GetSiblingIndex", 0) : nullptr; mSetSib = tr ? FindMethod(tr, "SetSiblingIndex", 1) : nullptr;
  }
  void* grp = oGroup >= 0 ? *(void**)((char*)ccm + oGroup) : nullptr;
  void* rows = grp && oRows >= 0 ? *(void**)((char*)grp + oRows) : nullptr;
  int n0 = ListCount(rows);
  if (!rows || n0 == 0 || !mGetSib || !mSetSib) { Log("loadout rows: no row pool (group %p rows %p); the extra slots may break the list", grp, rows); return; }
  for (int k = 0; k < extra; k++) {
    void* last = ListAt(rows, ListCount(rows) - 1);
    void* c = last ? CloneObject(last) : nullptr;
    if (!c) break;
    void* lTr = Invoke(m_getTransform, last); void* cTr = Invoke(m_getTransform, c);
    { bool keepWorld = false; void* a[2] = { Invoke(m_getParent, lTr), &keepWorld }; Invoke(m_setParent, cTr, a); }
    int idx = Unbox32(Invoke(mGetSib, lTr)) + 1; void* a[1] = { &idx }; Invoke(mSetSib, cTr, a);
    if (!ListAdd(rows, c)) break;
  }
  Log("loadout rows: pool %d -> %d rows", n0, ListCount(rows));
  // The rows have no layout group: each sits at its own anchoredPosition, so the copies stacked on the last row (11-30,
  // the Aft row hidden behind Rockets). All rows are re-spaced over the pool's span and shrunk to fit.
  // shortcut: room for n0 + extra - 2 rows (the PT-109 lists 6 of its 8 pooled rows); another donor would need its own count
  static void *mGetAp = nullptr, *mSetAp = nullptr;
  if (!mGetAp) { void* rt = FindClass("UnityEngine", "RectTransform"); mGetAp = rt ? FindMethod(rt, "get_anchoredPosition", 0) : nullptr; mSetAp = rt ? FindMethod(rt, "set_anchoredPosition", 1) : nullptr; }
  int want = n0 + extra - 2, n = ListCount(rows);
  if (!mGetAp || !mSetAp || n0 < 2 || want <= n0) return;
  auto ap = [&](int i, float* out) { void* r = Invoke(mGetAp, Invoke(m_getTransform, ListAt(rows, i))); if (!r) return false; memcpy(out, (char*)r + 0x10, 8); return true; };
  float p0[2], p1[2], q[2];
  if (!ap(0, p0) || !ap(n0 - 1, p1)) return;
  std::string was;
  for (int i = 0; i < n0; i++) if (ap(i, q)) { char b[40]; snprintf(b, sizeof b, " (%.0f, %.0f)", q[0], q[1]); was += b; }
  float f = (float)(n0 - 1) / (float)(want - 1), d[2] = { (p1[0] - p0[0]) / (n0 - 1) * f, (p1[1] - p0[1]) / (n0 - 1) * f };
  for (int i = 0; i < n; i++) {
    void* tr = Invoke(m_getTransform, ListAt(rows, i));
    float np[2] = { p0[0] + d[0] * i, p0[1] + d[1] * i }; void* a[1] = { np }; Invoke(mSetAp, tr, a);
    void* sb = Invoke(m_getLocalScale, tr); V3 sc = sb ? *(V3*)((char*)sb + 0x10) : V3{ 1, 1, 1 };
    if (i >= n0) { void* lb = Invoke(m_getLocalScale, Invoke(m_getTransform, ListAt(rows, 0))); if (lb) sc = *(V3*)((char*)lb + 0x10); }
    else { sc.x *= f; sc.y *= f; }
    void* b[1] = { &sc }; Invoke(m_setLocalScale, tr, b);
  }
  Log("loadout rows: re-spaced for %d rows, x%.2f size (pool rows were at%s)", want, f, was.c_str());
}
// MinimapManager.sizeCircles 0x18074C6A0 gives each distinct gun range (GunType.engagementDistance of every selected,
// active slot) a circleWeaponRange (+0x78, a serialized pool) entry and indexes past the pool unchecked (0x18074CC1A).
// The extra turret slots can exceed it: ArgumentOutOfRange every frame, and the rest of Update (map, eye, radar) skipped.
// Distinct ranges never exceed the slot count, so the pool is grown to the boat's systems length, once per minimap.
static void GrowMinimapCircles() {
  static void* fInst = nullptr; static int oCircles = -2, oWm = -1, oSys = -1; static void* doneList = nullptr;
  if (oCircles == -2) {
    void* mm = FindClass("Core", "MinimapManager");
    fInst = mm ? il2cpp_class_get_field_from_name(mm, "instance") : nullptr;
    oCircles = mm ? FieldOffset(mm, "circleWeaponRange") : -1;
    oWm = FieldOffset("Core", "CombatEntity", "weaponManager"); oSys = FieldOffset("Core", "WeaponManager", "systems");
    if (!fInst || oCircles < 0 || oWm < 0 || oSys < 0) Log("minimap circles: a lookup failed; the extra slots may break the minimap");
  }
  if (!fInst || oCircles < 0 || oWm < 0 || oSys < 0) return;
  void* inst = nullptr; il2cpp_field_static_get_value(fInst, &inst);
  void* list = inst && Alive(inst) ? *(void**)((char*)inst + oCircles) : nullptr;
  if (!list || list == doneList) return;                               // one try per minimap: a failed clone never spams
  void* pc = PlayerCraft(); void* wm = pc ? *(void**)((char*)pc + oWm) : nullptr;
  int want = ArrLen(wm ? *(void**)((char*)wm + oSys) : nullptr);
  int n0 = ListCount(list);
  if (want == 0 || n0 == 0) return;
  doneList = list;
  if (n0 >= want) return;
  while (ListCount(list) < want) {
    void* last = ListAt(list, ListCount(list) - 1);
    void* c = last && Alive(last) ? CloneObject(last) : nullptr;       // Instantiate(RectTransform) returns the copy's RectTransform
    if (!c) break;
    { bool keepWorld = false; void* a[2] = { Invoke(m_getParent, last), &keepWorld }; Invoke(m_setParent, c, a); }
    { bool off = false; void* a[1] = { &off }; Invoke(m_setActive, Invoke(m_getGameObject, c), a); }   // sizeCircles turns it on when used
    if (!ListAdd(list, c)) break;
  }
  Log("minimap circles: pool %d -> %d (the boat has %d weapon systems)", n0, ListCount(list), want);
}
static void SafeGrowMinimapCircles() {
  static int faults = 0; if (faults >= 3) return;
  __try { GrowMinimapCircles(); } __except (EXCEPTION_EXECUTE_HANDLER) { if (++faults >= 3) Log("minimap circles: faults; off"); }
}

// Diagnostic (11-29): the QF 2-pdr Octuple in BoatWeaponSlot_MainGun_Fore never fired on the scaled copy. Every 5 s in
// battle: each Fore seat's boat-local spot, who last sat there and how far away he is, the nav-world deck obstacles that
// are ON within 2 m of it (with the boat-side proxy that drives each, DynamicBlocker.update 0x18085DB20), and the fire
// control's obstruction for the slot (TurretCaster.obstruction +0x1C, 3 = blocked by our own boat). Once per battle: how
// the DynamicBlockers pair (refreshDynamics zips both proxy lists sorted by treeID, so injected gun clones can shift it).
static void ForeGunDiag(BoatDef& live) {
  static bool tried = false, ok = false;
  static void *mGetPos = nullptr, *mInvPt = nullptr, *mInHier = nullptr;
  static int oWm = -1, oSys = -1, oSel = -1, oSeats = -1, oDyn = -1, oTree = -1, oCasters = -1;
  if (!tried) {
    tried = true;
    void* tr = FindClass("UnityEngine", "Transform"); mGetPos = tr ? FindMethod(tr, "get_position", 0) : nullptr; mInvPt = tr ? FindMethod(tr, "InverseTransformPoint", 1) : nullptr;
    void* go = FindClass("UnityEngine", "GameObject"); mInHier = go ? FindMethod(go, "get_activeInHierarchy", 0) : nullptr;
    oWm = FieldOffset("Core", "CombatEntity", "weaponManager"); oSys = FieldOffset("Core", "WeaponManager", "systems");
    oSel = FieldOffset("Core", "WeaponSystem", "selected"); oSeats = FieldOffset("Core", "GunMount", "seats");
    oDyn = FieldOffset("Core.MeshNav", "NavigationObject", "dynamics"); oTree = FieldOffset("Core.MeshNav", "NavigationProxy", "treeID");
    oCasters = FieldOffset("Core", "FireControlMaster", "systemCasters");
    ok = mGetPos && mInvPt && mInHier && oWm >= 0 && oSys >= 0 && oSel >= 0 && oSeats >= 0 && oDyn >= 0 && oTree >= 0;
    Log("fore diag: %s (pos %p invPt %p inHier %p wm %d sys %d sel %d seats %d dyn %d tree %d casters %d)", ok ? "ready" : "a lookup failed, off",
        mGetPos, mInvPt, mInHier, oWm, oSys, oSel, oSeats, oDyn, oTree, oCasters);
  }
  if (!ok || !EngagementInstance()) return;
  static void* battle = nullptr; static int lines = 0, calls = 0;
  void* eng = EngagementInstance();
  bool fresh = eng != battle; if (fresh) { battle = eng; lines = 0; calls = 0; }
  if (lines >= 200 || (calls++ % 6 != 0)) return;                    // every 30 s (called every 5 s)
  auto active = [&](void* comp) { if (!Alive(comp)) return false; void* r = Invoke(mInHier, Invoke(m_getGameObject, comp)); return r && *(bool*)((char*)r + 0x10); };
  auto tree = [&](void* np) { void* t = np ? *(void**)((char*)np + oTree) : nullptr; return t ? Str(t) : std::string("-"); };
  void* dyn = live.nav && Alive(live.nav) ? *(void**)((char*)live.nav + oDyn) : nullptr;
  if (fresh && dyn) {
    int n = ListCount(dyn), none = 0, diff = 0, dead = 0, on = 0;
    for (int i = 0; i < n; i++) {
      void* b = ListAt(dyn, i); if (!b) continue;
      void* sf = *(void**)((char*)b + 0x18), *px = *(void**)((char*)b + 0x20);
      if (!px) { none++; continue; } if (!Alive(px)) { dead++; continue; }
      if (tree(sf) != tree(px)) diff++;
      if (active(sf)) on++;
    }
    Log("fore diag: nav world has %d deck blockers: %d paired to a proxy with another treeID, %d with no proxy, %d with a destroyed proxy, %d on now", n, diff, none, dead, on); lines++;
  }
  void* craftTr = Invoke(m_getTransform, live.craft);
  void* wm = *(void**)((char*)live.craft + oWm); void* sys = wm ? *(void**)((char*)wm + oSys) : nullptr;
  V3 navPos = dyn ? GetV3(mGetPos, Invoke(m_getTransform, live.nav)) : V3{ 0, 0, 0 };
  for (int i = 0; i < ArrLen(sys); i++) {
    void* ws = ArrAt(sys, i); if (!ws) continue;
    std::string wn = NameOf(ws);                                       // the fore gun, the stock tubs and every added slot
    if (wn != "BoatWeaponSlot_MainGun_Fore" && wn != "Left Turret" && wn != "Right Turret" && std::find(g_xtAdded.begin(), g_xtAdded.end(), ws) == g_xtAdded.end()) continue;
    void* gm = *(void**)((char*)ws + oSel); if (!gm) continue;
    void* seats = *(void**)((char*)gm + oSeats);
    std::string text;
    for (int k = 0; k < ArrLen(seats); k++) {
      void* st = ArrAt(seats, k); if (!st) continue;
      void* tr = *(void**)((char*)st + 0x18); void* man = *(void**)((char*)st + 0x30);
      V3 w = GetV3(mGetPos, tr); void* a[1] = { &w }; void* lr = Invoke(mInvPt, craftTr, a); V3 l = lr ? *(V3*)((char*)lr + 0x10) : V3{ 0, 0, 0 };
      char buf[200];
      if (man && Alive(man)) { V3 m = GetV3(mGetPos, Invoke(m_getTransform, man)); float d = sqrtf((m.x - w.x) * (m.x - w.x) + (m.y - w.y) * (m.y - w.y) + (m.z - w.z) * (m.z - w.z));
        snprintf(buf, sizeof buf, " seat %d at local (%.2f, %.2f, %.2f), last man '%s' %.1f m away (world), idle %.0f s;", k, l.x, l.y, l.z, NameOf(man).c_str(), d, *(float*)((char*)st + 0x28)); }
      else snprintf(buf, sizeof buf, " seat %d at local (%.2f, %.2f, %.2f), never manned, idle %.0f s;", k, l.x, l.y, l.z, *(float*)((char*)st + 0x28));
      text += buf;
      for (int d = 0; dyn && d < ListCount(dyn); d++) {
        void* b = ListAt(dyn, d); if (!b) continue;
        void* sf = *(void**)((char*)b + 0x18), *px = *(void**)((char*)b + 0x20);
        if (!active(sf)) continue;
        V3 q = GetV3(mGetPos, Invoke(m_getTransform, sf)); q.x -= navPos.x; q.y -= navPos.y; q.z -= navPos.z;
        float dd = sqrtf((q.x - l.x) * (q.x - l.x) + (q.z - l.z) * (q.z - l.z));
        if (dd > 2.0f) continue;
        void* pp = px && Alive(px) ? Invoke(m_getParent, Invoke(m_getTransform, px)) : nullptr;
        snprintf(buf, sizeof buf, " ON '%s' %.1f m off (treeID '%s', proxy '%s' under '%s', treeID '%s');", NameOf(sf).c_str(), dd, tree(sf).c_str(),
                 px && Alive(px) ? NameOf(px).c_str() : "none", pp ? NameOf(pp).c_str() : "-", tree(px).c_str());
        text += buf;
      }
    }
    void* fcm = oCasters >= 0 ? FindChildComponent(live.craft, "Core", "FireControlMaster") : nullptr;
    void* casters = fcm ? *(void**)((char*)fcm + oCasters) : nullptr;
    for (int c = 0; c < ListCount(casters); c++) {
      void* tc = ListAt(casters, c); if (!tc || *(void**)((char*)tc + 0x10) != ws) continue;
      void* tgt = *(void**)((char*)tc + 0x28);
      char buf[160]; snprintf(buf, sizeof buf, " fire control: obstruction %d, target '%s'", *(int*)((char*)tc + 0x1C), tgt && Alive(tgt) ? NameOf(tgt).c_str() : "none");
      text += buf;
    }
    if (!casters) text += " fire control: no casters found";
    Log("fore diag: '%s' (%s):%s", NameOf(gm).c_str(), NameOf(ws).c_str(), text.c_str()); lines++;
  }
}
static void SafeForeGunDiag() {
  static int faults = 0; if (faults >= 3) return;
  BoatDef* live = LiveBoat(); if (!live) return;
  __try { ForeGunDiag(*live); } __except (EXCEPTION_EXECUTE_HANDLER) { if (++faults >= 3) Log("fore diag: faults; off"); }
}
// VisualReactor.checkDamage 0x180A05EC0 shows matDamage (the red throb) while healthPart._hp (+0x40) <= 0 and nothing
// is exploding; OnEnable 0x180A05590 sets healthPart = gun.weaponSystem.hull. Every second: each extra slot's gun, its
// hull part and what its reactor reads, logged on change; outside battle a hull part at 0 HP gets its full HP back.
// The heal runs every tick: the parts read 0 HP the moment a gun is picked, and a once-a-second heal showed 1 s of red.
static void ExtraHullCheck(bool logNow) {
  static int oHull = -2, oSel = -1, oVr = -1, oHp = -1, oMax = -1, oMul[3] = { -1, -1, -1 };
  if (oHull == -2) {
    oHull = FieldOffset("Core", "WeaponSystem", "hull"); oSel = FieldOffset("Core", "WeaponSystem", "selected"); oVr = FieldOffset("Core", "GunMount", "visualReactor");
    oHp = FieldOffset("Core", "HealthPart", "_hp"); oMax = FieldOffset("Core", "HealthPart", "MAXHp");
    oMul[0] = FieldOffset("Core", "HealthPart", "multiplierMAX"); oMul[1] = FieldOffset("Core", "HealthPart", "multiplierProgressionEngine"); oMul[2] = FieldOffset("Core", "HealthPart", "multiplierUpgradeEngine");
    if (oHull < 0 || oSel < 0 || oVr < 0 || oHp < 0 || oMax < 0) Log("extra turrets: hull check lookups failed (%d %d %d %d %d)", oHull, oSel, oVr, oHp, oMax);
  }
  if (oHull < 0 || oSel < 0 || oVr < 0 || oHp < 0 || oMax < 0) return;
  static std::map<void*, std::string> seen;
  bool battle = EngagementInstance() != nullptr;
  for (size_t i = 0; i < g_xtAdded.size();) {
    void* ws = g_xtAdded[i];
    if (!Alive(ws)) { seen.erase(ws); g_xtAdded.erase(g_xtAdded.begin() + i); continue; }
    i++;
    void* gun = *(void**)((char*)ws + oSel); void* hull = *(void**)((char*)ws + oHull);
    static std::map<void*, int> healed;
    if (hull && Alive(hull) && !battle && *(float*)((char*)hull + oHp) <= 0) {
      float mul = 1; for (int o : oMul) if (o >= 0) { float m = *(float*)((char*)hull + o); if (m > 0) mul *= m; }
      *(float*)((char*)hull + oHp) = *(int*)((char*)hull + oMax) * mul; healed[ws]++;
    }
    if (!logNow || !gun || !Alive(gun) || NameOf(gun) == "None") continue;
    void* vr = *(void**)((char*)gun + oVr); void* vp = vr && Alive(vr) ? *(void**)((char*)vr + 0x68) : nullptr;
    std::string fix;
    if (healed[ws]) { fix = ", hull part healed x" + std::to_string(healed[ws]); healed[ws] = 0; }
    char b[400];
    snprintf(b, sizeof b, "gun '%s', hull part %s hp %.0f (MAXHp %d, multipliers %.2f/%.2f/%.2f), reactor reads %s hp %.0f, damaged look %d%s",
             NameOf(gun).c_str(), hull ? (Alive(hull) ? ("'" + NameOf(hull) + "'").c_str() : "destroyed") : "none", hull ? *(float*)((char*)hull + oHp) : 0.0f, hull ? *(int*)((char*)hull + oMax) : 0,
             hull && oMul[0] >= 0 ? *(float*)((char*)hull + oMul[0]) : 0.0f, hull && oMul[1] >= 0 ? *(float*)((char*)hull + oMul[1]) : 0.0f, hull && oMul[2] >= 0 ? *(float*)((char*)hull + oMul[2]) : 0.0f,
             !vp ? "no part" : vp == hull ? "its hull part," : Alive(vp) ? ("another part '" + NameOf(vp) + "'").c_str() : "a destroyed part", vp && Alive(vp) ? *(float*)((char*)vp + oHp) : 0.0f,
             vr && Alive(vr) ? (int)*(bool*)((char*)vr + 0x80) : -1, fix.c_str());
    if (seen[ws] != b) { seen[ws] = b; Log("extra turrets: '%s' %s", NameOf(ws).c_str(), b); }
  }
}
static void SafeExtraHullCheck() {
  static int faults = 0; static DWORD next = 0; if (faults >= 3) return;
  DWORD now = GetTickCount(); bool logNow = !next || (LONG)(now - next) >= 0; if (logNow) next = now + 1000;
  __try { ExtraHullCheck(logNow); } __except (EXCEPTION_EXECUTE_HANDLER) { if (++faults >= 3) Log("extra turrets: hull check faults; off"); }
}
static void SafeGrowSlotRows(void* ccm, int extra) { __try { GrowSlotRows(ccm, extra); } __except (EXCEPTION_EXECUTE_HANDLER) { Log("loadout rows: fault"); } }
static void (*g_ccmAwakeOrig)(void*, void*) = nullptr;
static bool SwapMethodPointer(void* mi, void* hook, void** orig);     // wm_hull_camo.h
static void CcmRelabel(void* self) {
  static int offSel = -2;
  if (offSel == -2) offSel = FieldOffset("Core.Customization", "CraftCustomizationManager", "selectedCraft");
  void* sel = offSel >= 0 ? *(void**)((char*)self + offSel) : nullptr;
  void* coll = CollOf(sel);
  BoatDef* d = LiveBoat();
  if (!d) { DLog("showroom: Awake, the selected boat is not an extra boat; showroom '%s' keeps class %s", sel ? NameOf(Invoke(m_getGameObject, sel)).c_str() : "-", CollClass(coll).c_str()); return; }
  if (!coll) { Log("showroom: Awake, the showroom boat has no CustomCollection; not relabelled"); return; }
  std::string was = CollClass(coll);
  SetCollClass(coll, d->cls);
  ApplyExtraModelGuarded(*d, Invoke(m_getTransform, sel), true);       // the showroom is rebuilt each visit, so each visit
  AddExtraTurretsGuarded(sel, coll, "loadout screen", d->slots);
  StripLaunchersGuarded(sel, coll, "loadout screen", d->strip);
  if (!d->slots.empty()) SafeGrowSlotRows(self, (int)d->slots.size());
  Log("showroom: Awake relabelled '%s' %s -> %s (if the game's 'Attempting craft load from save' line in Player.log names %s, it ran too early)",
      NameOf(Invoke(m_getGameObject, sel)).c_str(), was.c_str(), d->cls.c_str(), was.c_str());
}
static void Hooked_CcmAwake(void* self, void* mi) {
  g_ccmAwakeOrig(self, mi);
  static int faults = 0;
  if (g_boats.empty() || faults >= 3) return;
  __try { CcmRelabel(self); }
  __except (EXCEPTION_EXECUTE_HANDLER) { if (++faults >= 3) Log("showroom: faults while relabelling; off"); }
}

// ---- loading: CustomCollection.setDataBlock (called directly from a dozen places, so a code detour). A data proxy
// (an owned-boat entry, GameObject "Proxy CollectionObject ...") that carries MOD_BOAT takes that boat's class; a live
// boat keeps the class it had. Either way the key is removed, so a stock boat never inherits it. An entry whose boat no
// pack defines gets a placeholder boat (a plain copy of the donor it was saved as), so the save keeps it.
static void (*g_setDataBlockOrig)(void*, void*, void*) = nullptr;
static void AfterSetDataBlock(void* self, void* beforeStr) {      // beforeStr: the managed class string before the call
  std::string go = NameOf(Invoke(m_getGameObject, self));
  bool proxy = go.compare(0, 22, "Proxy CollectionObject") == 0;
  std::string before = beforeStr ? std::string(Str(beforeStr)) : std::string();
  // A live boat that had a copy's class keeps it, key or not: a loadout preset saved from the donor carries the donor
  // class, and the loadout screen would then save over the donor's entry.
  if (!proxy && BoatOfClass(before) && CollClass(self) != before) {
    std::string said = CollClass(self);
    SetCollClass(self, before);
    Log("boat load: live boat '%s' kept %s (the data said %s)", go.c_str(), before.c_str(), said.c_str());
  }
  void* ka[1] = { il2cpp_string_new(kBoatKey) };
  void* p = Invoke(g_xc.getCustom, self, ka);
  if (!p) return;
  std::string want = Str(*(void**)((char*)p + g_xc.offPValue));
  std::string now = CollClass(self);
  BoatDef* d = BoatOfClass(want, true);
  if (!d) {
    bool known = false; for (const BoatDef& b : g_boats) if (SameText(b.cls, want)) known = true;   // a refused boat
    if (!proxy || known || !BoatIdOk(want) || now.empty()) {
      if (!proxy) Invoke(g_xc.removeCustom, self, ka);
      Log("boat load: '%s' carries %s=%s, which is not a usable boat here; left as %s%s", go.c_str(), kBoatKey, want.c_str(), now.c_str(), proxy ? ", key kept" : "");
      return;
    }
    BoatDef ph; ph.cls = want; ph.donor = now; ph.title = want + " (pack missing)"; ph.placeholder = true; ph.source = "a save (no pack defines it)";
    g_boats.push_back(ph); d = &g_boats.back();
    Log("boat load: '%s' (%s) carries %s=%s but no pack has boat %s; kept as a placeholder copy of %s", go.c_str(), CollName(self).c_str(), kBoatKey, want.c_str(), want.c_str(), now.c_str());
  }
  if (proxy) {                                                         // the game looks the class up in playerCrafts next: register first
    EnsureExtraBoat();
    void* gm = GmInstance();
    if (!d->craft && gm && g_cloneGm == gm && g_boatSaveOk) AddBoat(gm, *d);   // the pass for this GameManager ran before this boat existed
    if (!d->craft || d->refused || g_cloneGm != gm) {
      Log("boat load: owned-boat entry '%s' carries %s=%s but that boat is not registered; left as %s, key kept", go.c_str(), kBoatKey, want.c_str(), now.c_str());
      return;
    }
  }
  Invoke(g_xc.removeCustom, self, ka);                                 // so a stock boat never inherits it; the save adds it again
  std::string to = proxy ? want : before;
  if (now != to && !to.empty()) SetCollClass(self, to);
  Log("boat load: %s '%s' (%s): %s -> %s", proxy ? "owned-boat entry" : "live boat", go.c_str(), CollName(self).c_str(), now.c_str(), (to.empty() ? now : to).c_str());
}
static void Hooked_SetDataBlock(void* self, void* data, void* mi) {
  void* before = (g_xc.ok && self) ? *(void**)((char*)self + g_xc.offClass) : nullptr;   // on the stack, so the GC keeps it
  g_setDataBlockOrig(self, data, mi);
  static int faults = 0;
  if (!g_xc.ok || !self || faults >= 3) return;                     // with no boat defined too: a saved MOD_BOAT still gets its placeholder
  __try { AfterSetDataBlock(self, before); }
  __except (EXCEPTION_EXECUTE_HANDLER) { if (++faults >= 3) Log("boat load: faults; extra boats may load as their donor class"); }
}

static void ExtraBoatInstall() {
  static bool tried = false;
  if (tried) return;
  tried = true;
  if (!ExtraLookups()) return;
  void* k = FindClass("Core.Customization", "CraftCustomizationManager");
  void* awake = k ? il2cpp_class_get_method_from_name(k, "Awake", 0) : nullptr;
  if (!awake || !SwapMethodPointer(awake, (void*)&Hooked_CcmAwake, (void**)&g_ccmAwakeOrig)) Log("extra boat: could not hook CraftCustomizationManager.Awake; the loadout screen edits the donor");
  static const unsigned char kSetDataBlock[15] = { 0x48, 0x89, 0x54, 0x24, 0x10, 0x48, 0x89, 0x4C, 0x24, 0x08, 0x53, 0x56, 0x57, 0x41, 0x54 };
  void* kc = FindClass("Core.Customization", "CustomCollection");
  void* sdb = kc ? FindMethod(kc, "setDataBlock", 1) : nullptr;
  g_setDataBlockOrig = sdb ? (void (*)(void*, void*, void*))Detour(*(void**)sdb, (void*)&Hooked_SetDataBlock, kSetDataBlock, 15, "CustomCollection.setDataBlock") : nullptr;
  if (!g_setDataBlockOrig) Log("extra boat: the load hook failed; saved extra boats load as their donors");
  static const unsigned char kItemBoatCtor[15] = { 0x48, 0x89, 0x5C, 0x24, 0x08, 0x48, 0x89, 0x74, 0x24, 0x10, 0x57, 0x48, 0x83, 0xEC, 0x30 };
  void* kib = FindClass("Core.BoatTypeManagement", "ItemBoatType");
  void* ibc = kib ? il2cpp_class_get_method_from_name(kib, ".ctor", 1) : nullptr;
  g_itemBoatCtorOrig = ibc ? (void (*)(void*, void*, void*))Detour(*(void**)ibc, (void*)&Hooked_ItemBoatCtor, kItemBoatCtor, 15, "ItemBoatType.ctor") : nullptr;
  if (!g_itemBoatCtorOrig) Log("extra boat: roster card hook failed; the extra boats' cards show their donor's picture and label");
  { void* krm = FindClass("Core.CharacterManagement", "RosterManagerCharacters");
    void* oe = krm ? il2cpp_class_get_method_from_name(krm, "OnEnable", 0) : nullptr;
    if (!oe || !SwapMethodPointer(oe, (void*)&Hooked_RmcOnEnable, (void**)&g_rmcOnEnableOrig)) Log("crew header: hook failed; pack boats show the donor's title on the crew screen"); }
  std::string all; for (const BoatDef& d : g_boats) all += " " + d.cls + " = a copy of " + d.donor + " (" + d.source + ");";
  if (g_boats.empty()) Log("extra boat: no boat defined; the load hook is on so a saved %s boat whose pack is gone loads as a placeholder", kBoatKey);
  else Log("extra boat: on, %d boat(s):%s save key %s", (int)g_boats.size(), all.c_str(), kBoatKey);
}

// ---- boat roster: BoatTypeRosterFillMissing spawns a fresh boat for every playerCrafts class the reserve and active
// panels do not show (that is what granted the extra boat). The reserve panel (InventoryBoatType.size) is sized for the
// stock boats, so with one more boat the last reserve boat never shows and gets respawned every frame (a new crew each
// time). Grow every multi-slot panel to hold all boats but the active one, before the roster screen first opens.
static void GrowRosterPanels() {
  static void* findAll = nullptr; static void* kInv = nullptr; static int offSize = -2;
  if (offSize == -2) {
    void* res = FindClass("UnityEngine", "Resources");
    findAll = res ? FindMethod(res, "FindObjectsOfTypeAll", 1, "System.Type") : nullptr;
    kInv = FindClass("Core.BoatTypeManagement", "InventoryBoatType");
    offSize = kInv ? FieldOffset("Core.BoatTypeManagement", "InventoryBoatType", "size") : -1;
    if (!findAll || offSize < 0) Log("boat roster: lookups failed (FindObjectsOfTypeAll %p size %d); the roster screen will loop", findAll, offSize);
  }
  if (!findAll || offSize < 0) return;
  static int offList = -2;
  if (offList == -2) offList = FieldOffset("Core", "GameManager", "playerCrafts");
  void* gm = GmInstance();
  int boats = (gm && offList >= 0) ? ListCount(*(void**)((char*)gm + offList)) : 0;
  // the roster shows one card per owned boat (CampaignState.craftLoadouts): with the extra boat off, its copy is a
  // second PT-109, one boat more than there are classes
  static int offOwned = -2;
  if (offOwned == -2) offOwned = FieldOffset("Core.Campaign", "CampaignState", "craftLoadouts");
  void* cs = offOwned >= 0 ? CampaignCurrent() : nullptr;
  int owned = cs ? ListCount(*(void**)((char*)cs + offOwned)) : 0;
  if (owned > boats) boats = owned;                                   // once every owned boat fits, fill-missing has nothing to respawn
  if (boats < 2) return;
  void* a[1] = { il2cpp_type_get_object(il2cpp_class_get_type(kInv)) };
  void* arr = Invoke(findAll, nullptr, a);
  int n = (int)ArrLen(arr);
  for (int i = 0; i < n; i++) {
    void* p = ArrAt(arr, i);
    if (!p) continue;
    int* sz = (int*)((char*)p + offSize);                              // Vector2Int; Capacity = x * y
    int cap = sz[0] * sz[1];
    static std::set<std::string> seen;
    char key[96]; snprintf(key, sizeof key, "%p %dx%d %d/%d", p, sz[0], sz[1], boats, owned);
    if (seen.insert(key).second) Log("boat roster: panel '%s' %dx%d, %d owned boats, room wanted %d", NameOf(Invoke(m_getGameObject, p)).c_str(), sz[0], sz[1], owned, boats - 1);
    if (cap <= 1 || cap >= boats - 1) continue;                        // the active panel holds 1
    int wasX = sz[0], wasY = sz[1];
    int& grow = sz[0] >= sz[1] ? sz[0] : sz[1];
    int other = &grow == &sz[0] ? sz[1] : sz[0];
    grow = (boats - 1 + other - 1) / other;
    Log("boat roster: panel '%s' %dx%d -> %dx%d so %d reserve boats fit", NameOf(Invoke(m_getGameObject, p)).c_str(), wasX, wasY, sz[0], sz[1], boats - 1);
  }
}
static void SafeGrowRosterPanels() {
  static int faults = 0;
  if (faults >= 3) return;
  __try { GrowRosterPanels(); }
  __except (EXCEPTION_EXECUTE_HANDLER) { if (++faults >= 3) Log("boat roster: faults while growing the panels; off"); }
}

// ---- scaled extra boat: every crew/deck link is in the boat's local space, so scaling the copy's root keeps the shared
// nav world valid; only the crew models grow with it. Each crew member under the copy is held at 1/scale (normal size);
// one that left the boat (overboard) goes back to 1. Every frame, so new crew never show giant.
static void ScaleCrewTick(BoatDef& d) {
  static int oCrew = -2, oList = -2;
  if (oCrew == -2) { oCrew = FieldOffset("Core", "CombatEntity", "crewManager"); oList = FieldOffset("Core", "CrewManager", "crew"); }
  if (oCrew < 0 || oList < 0) return;
  void* mgr = *(void**)((char*)d.craft + oCrew);
  void* list = mgr ? *(void**)((char*)mgr + oList) : nullptr;
  int n = list ? ListCount(list) : 0;
  void* boatTr = Invoke(m_getTransform, d.craft);
  float inv = 1.0f / d.scale;
  static int shrunk = 0, freed = 0;
  for (int i = 0; i < n; i++) {
    void* cm = ListAt(list, i);
    if (!cm) continue;
    void* tr = Invoke(m_getTransform, cm);
    if (!tr) continue;
    float want = IsUnder(tr, boatTr) ? inv : 1.0f;
    void* cur = Invoke(m_getLocalScale, tr);
    float have = cur ? ((V3*)((char*)cur + 0x10))->x : want;
    if (fabsf(have - want) < 0.001f) continue;
    V3 s = { want, want, want }; void* a[1] = { &s }; Invoke(m_setLocalScale, tr, a);
    if (want == inv) shrunk++; else freed++;
    if (shrunk + freed <= 40) Log("extra boat: crew '%s' scale %.2f -> %.2f (%s)", NameOf(Invoke(m_getGameObject, cm)).c_str(), have, want, want == inv ? "on the scaled boat" : "off the boat");
  }
}
static void SafeScaleCrewTick() {
  static int faults = 0;
  BoatDef* live = LiveBoat();
  if (!live || live->scale == 1.0f || faults >= 3) return;
  static LARGE_INTEGER last = {}; if (last.QuadPart && PerfMs(last) < 8.0) return;   // OnGUI runs several times a frame, on several hosts
  QueryPerformanceCounter(&last);
  __try { ScaleCrewTick(*live); }
  __except (EXCEPTION_EXECUTE_HANDLER) { if (++faults >= 3) Log("extra boat: faults while scaling crew; off"); }
}
// ---- tougher extra boat: every hull part of the copy (HealthPart.register, combatEntity == the copy) is held at
// multiplierMAX = [boat] hp. The game resets the multiplier when the boat is reset for a battle (HealthPart.forceStart);
// the current HP is scaled by the same ratio, so a damaged part keeps its share of HP and nothing is healed. Every 0.5 s.
static void ToughenTick(BoatDef& d) {
  static void* fReg = nullptr; static int oEnt = -2, oMult = -1, oHp = -1, oPar = -1, oMulHp = -1;
  if (oEnt == -2) {
    void* hp = FindClass("Core", "HealthPart");
    fReg = hp ? il2cpp_class_get_field_from_name(hp, "register") : nullptr;
    oEnt = FieldOffset(hp, "combatEntity"); oMult = FieldOffset(hp, "multiplierMAX"); oHp = FieldOffset(hp, "_hp");
    oPar = FieldOffset("Core", "CombatEntity", "parameters"); oMulHp = FieldOffset("Core", "EntityType", "multiplierHP");
    if (!fReg || oEnt < 0 || oMult < 0 || oHp < 0) Log("extra boat: HealthPart lookups failed (register %p entity %d mult %d hp %d); the copy keeps stock HP", fReg, oEnt, oMult, oHp);
  }
  if (!fReg || oEnt < 0 || oMult < 0 || oHp < 0) return;
  // forceStart gives each part the boat type's multiplierHP: [boat] hp multiplies that, it does not replace it
  void* par = oPar >= 0 ? *(void**)((char*)d.craft + oPar) : nullptr;
  float base = par && oMulHp >= 0 ? *(float*)((char*)par + oMulHp) : 1.0f; if (!(base > 0)) base = 1.0f;
  float target = base * d.hp;
  // The copy's parts, found every 5 s: by combatEntity, or by sitting under the copy (in case a part's entity is not set).
  static std::vector<void*> parts; static DWORD findAt = 0; static int byEntity = 0, byTree = 0, inReg = 0; static void* partsOf = nullptr;
  DWORD now = GetTickCount();
  if (!findAt || (LONG)(now - findAt) >= 5000 || partsOf != d.craft) {  // and at once when another boat is live
    findAt = now; parts.clear(); byEntity = byTree = 0; partsOf = d.craft;
    void* list = nullptr; il2cpp_field_static_get_value(fReg, &list);
    inReg = list ? ListCount(list) : 0;
    void* boatTr = Invoke(m_getTransform, d.craft);
    for (int i = 0; i < inReg; i++) {
      void* part = ListAt(list, i);
      if (!part) continue;
      void* ent = *(void**)((char*)part + oEnt);
      if (ent == d.craft) { parts.push_back(part); byEntity++; continue; }
      if (ent && ent != d.stock) continue;                        // another boat's part (a copied part may still name the stock boat)
      void* tr = Invoke(m_getTransform, part);
      if (tr && boatTr && IsUnder(tr, boatTr)) { parts.push_back(part); byTree++; }
    }
  }
  int changed = 0, skipped = 0; float before = 0, after = 0, mLo = 1e9f, mHi = -1e9f, hpSum = 0;
  for (void* part : parts) {
    float& m = *(float*)((char*)part + oMult); float& h = *(float*)((char*)part + oHp);
    if (m < mLo) mLo = m; if (m > mHi) mHi = m; hpSum += h;
    if (fabsf(m - target) < 0.001f) continue;
    if (m <= 0) { skipped++; continue; }
    before += h; h *= target / m; m = target; after += h; changed++;
  }
  if (changed) Log("extra boat: %s: %d hull parts at x%.2f HP (type x%.2f, hp x%.2f; current HP %.0f -> %.0f)", d.cls.c_str(), changed, target, base, d.hp, before, after);
  static DWORD diagAt = 0;                                             // says why nothing changed, every 30 s in battle
  if (!changed && EngagementInstance() && (!diagAt || (LONG)(now - diagAt) >= 30000)) {
    diagAt = now;
    Log("extra boat: hull check: %d parts in HealthPart.register, the copy's %d (%d by entity, %d under the boat), multiplier %.2f..%.2f (target %.2f, %d at 0 skipped), HP sum %.0f",
        inReg, (int)parts.size(), byEntity, byTree, parts.empty() ? 0.0f : mLo, parts.empty() ? 0.0f : mHi, target, skipped, hpSum);
  }
}
static void SafeToughenTick() {
  static int faults = 0; static DWORD next = 0;
  BoatDef* live = LiveBoat();
  if (!live || live->hp == 1.0f || faults >= 3) return;
  DWORD now = GetTickCount(); if (next && (LONG)(now - next) < 0) return; next = now + 500;
  __try { ToughenTick(*live); }
  __except (EXCEPTION_EXECUTE_HANDLER) { if (++faults >= 3) Log("extra boat: faults while toughening the hull; off"); }
}
static void LogScaledRide() {                                          // where the scaled hull floats: root height, every 5 s in battle
  BoatDef* live = LiveBoat();
  if (!live || live->scale == 1.0f || !EngagementInstance()) return;
  void* p = Invoke(m_getLocalPos, Invoke(m_getTransform, live->craft));
  if (p) { V3 v = *(V3*)((char*)p + 0x10); Log("extra boat: %s scaled x%.2f riding at y %.2f (pos %.0f, %.0f)", live->cls.c_str(), live->scale, v.y, v.x, v.z); }
}

// Called from OnGuiTick (game thread): install, add the copies once per GameManager, then keep each donor family apart.
static void BoatCloneTick() {
  ExtraBoatInstall();
  SafeScaleCrewTick();
  SafeToughenTick();
  if (LiveBoat()) SafeGrowMinimapCircles();
  SafeExtraCameraTick();
  SafeExtraHullCheck();
  SafeSailsTick();
  SafeXtCamSync();
  DWORD now = GetTickCount();
  // a 0 start must not wait: GetTickCount passes 2^31 after 24.8 days of uptime and (LONG)(now - 0) turns negative (12-11)
  if (g_cloneNextCheck && (LONG)(now - g_cloneNextCheck) < 0) return;
  g_cloneNextCheck = now + 5000;
  LogScaledRide();
  SafeForeGunDiag();
  EnsureExtraBoat();
  bool any = false; for (const BoatDef& d : g_boats) if (d.craft) any = true;
  if (!any) return;
  SafeGrowRosterPanels();
  OwnedBoatsLog();
  void* pc = PlayerCraft();
  BoatDef* live = BoatOfCraft(pc);
  const BoatDef* fam = DonorBoatOf(pc);
  static DWORD beatAt = 0; if (now - beatAt > 60000) { beatAt = now; Log("extra boat: tick alive (player boat %p: %s)", pc, live ? live->cls.c_str() : fam ? ("stock " + fam->donor).c_str() : "not an extra boat or its donor"); }
  if (fam) { std::string donor = fam->donor; RepointNav(pc, donor); SettleCopy(pc, donor); }   // the nav world follows whichever boat is live
  if (pc == g_cloneLastPc) return;
  g_cloneLastPc = pc;
  if (live && live->nav) {                                             // rebuild the deck blockers from the copy's proxies
    static void* m_refresh = nullptr; if (!m_refresh) { void* k = FindClass("Core.MeshNav", "NavigationObject"); m_refresh = k ? FindMethod(k, "refreshDynamics", 0) : nullptr; }
    void* exc = nullptr; if (m_refresh) il2cpp_runtime_invoke(m_refresh, live->nav, nullptr, &exc);
    DLog("extra boat: NavigationObject.refreshDynamics %s", !m_refresh ? "not found" : exc ? "threw" : "done");
  }
  Log("extra boat: the player now sails %s%s", live ? (live->cls + " (an EXTRA boat" + (live->placeholder ? ", placeholder)" : ")")).c_str() : fam ? ("the stock " + fam->donor).c_str() : pc ? "another boat" : "no player boat",
      EngagementInstance() ? " (in battle)" : "");
}
// The safeguard runs with the extra boat off too: any save owning more boats than the stock reserve panel holds (such as
// one that owns the extra boat, whose copy then loads as a second PT-109) would loop the same way.
static void RosterTick() {
  static DWORD next = 0; DWORD now = GetTickCount();
  if (!g_boats.empty() || (next && (LONG)(now - next) < 0)) return;          // with extra boats on, BoatCloneTick does it
  next = now + 2000;
  SafeGrowRosterPanels();
}
static void SafeBoatCloneTick() {
  RosterTick();
  if (g_cloneFaults >= 3) return;
  if (g_boats.empty()) {                                               // the load hook still goes in, so a save from a removed pack loads as a placeholder
    __try { ExtraBoatInstall(); } __except (EXCEPTION_EXECUTE_HANDLER) { g_cloneFaults = 3; Log("extra boat: fault while installing the load hook; off for this session"); }
    return;
  }
  __try { BoatCloneTick(); }
  __except (EXCEPTION_EXECUTE_HANDLER) { if (++g_cloneFaults >= 3) Log("extra boat: repeated faults; off for this session"); else Log("extra boat: fault (%d)", g_cloneFaults); }
}
