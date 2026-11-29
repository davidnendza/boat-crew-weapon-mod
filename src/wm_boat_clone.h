// TEST: an extra player boat, off unless drops.ini has extra_boat=<donor class, e.g. PT-109> (a fragment of
// weaponmod.cpp, included in order, not standalone). Milestone 1 of new player boats: a runtime copy of the donor
// with a class of its own (donor + "B", e.g. PT-109B), listed next to the six stock boats.
//
// Every way the game picks the player's boat (campaign load, the owned-boat roster, waves, the co-op host) looks it up
// in GameManager.instance.playerCrafts (List<NavigableCraft>) by CustomCollection.collectionClass. The copy is ADDED
// to that list with its own class and GameObject name ("PT-109B Player"); the stock boat stays and stays usable.
// - Ownership: extra_boat_grant=1 runs what the boat shop runs after a purchase (selectCraft, initCraft, addCraft),
//   free, once per campaign that does not own the boat yet.
// - Loadout screen: its showroom boat is the donor's (picked by EntityType), so CraftCustomizationManager.Awake is
//   hooked and relabels it with the extra class for a visit while the copy is the selected boat.
// - Saves: wm_hull_camo.h's getParameters hook saves the extra class as the donor class plus CustomParameter_MOD_BOAT,
//   so a game without the mod loads a stock boat; the setDataBlock detour below turns a loaded owned-boat entry (a data
//   proxy, "Proxy CollectionObject ...") back into the extra class and never renames a live boat.
// The copy is made from an inactive stock boat (an active one is switched off for the copy and back on), so none of
// its Awake/OnEnable runs before the game selects it. Instantiate(original, parent) is stripped from this build, so the
// copy is moved next to the stock boat afterwards.
static void* g_cloneGm = nullptr;                                     // the GameManager the copy was added to
static void* g_cloneCraft = nullptr, *g_cloneStock = nullptr;
static int g_cloneFaults = 0, g_cloneLastSeen = -1;
static DWORD g_cloneNextCheck = 0;
static std::string g_extraClass;                                     // donor + "B"; empty while extra_boat is unset
static bool g_boatSaveOk = false;                                     // set by wm_hull_camo.h when the save swap can run
static const char* kBoatKey = "MOD_BOAT";                             // CustomParameter_MOD_BOAT = the extra class, in saves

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

// The crew walk on a separate nav-world copy of the deck (the NavigationObject, outside the boat and shared); its
// navigationProxy names the boat it serves, so RepointNavManager moves it to whichever boat is live.
static void* g_cloneNav = nullptr;
static void ExtraBoatAdd(void* gm) {
  static int offList = -1, oCraft = -1, oNav = -1, oPreset = -1, oAlt = -1;
  static void *m_activeSelf = nullptr, *m_getScene = nullptr, *m_moveToScene = nullptr;
  if (!ExtraLookups()) { g_cloneGm = gm; return; }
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
  if (n <= 0) return;                                                  // not filled yet: try again next time
  g_cloneGm = gm;                                                      // one attempt per GameManager
  if (!m_activeSelf) { Log("extra boat: GameObject.get_activeSelf missing; off"); return; }
  void* ncClass = il2cpp_object_get_class(ListAt(list, 0));
  if (oCraft < 0) {
    oCraft = FieldOffset(ncClass, "craft"); oNav = FieldOffset(ncClass, "nav");
    oPreset = FieldOffset(ncClass, "campaignLoadoutPreset"); oAlt = FieldOffset(ncClass, "nonPlayerAlternative");
  }
  if (oCraft < 0 || oNav < 0 || oPreset < 0 || oAlt < 0) { Log("extra boat: NavigableCraft fields missing (%d %d %d %d); off", oCraft, oNav, oPreset, oAlt); return; }

  int at = -1; std::string all;
  for (int i = 0; i < n; i++) {
    void* e = ListAt(list, i); void* c = e ? *(void**)((char*)e + oCraft) : nullptr;
    std::string cls = c ? CraftClass(c, g_xc.offClass) : "(empty)";
    all += (i ? ", " : "") + cls;
    if (cls == g_extraClass) { Log("extra boat: %s is already in playerCrafts (%s)", g_extraClass.c_str(), all.c_str()); return; }
    if (at < 0 && cls == g_cloneWanted) at = i;
  }
  Log("extra boat: %d player boats in GameManager.playerCrafts: %s", n, all.c_str());
  if (at < 0) { Log("extra boat: no boat of class '%s' to copy; nothing added", g_cloneWanted.c_str()); return; }

  void* entry = ListAt(list, at);
  void* stock = *(void**)((char*)entry + oCraft);
  void* stockGo = Invoke(m_getGameObject, stock); void* stockTr = Invoke(m_getTransform, stock);
  void* parent = Invoke(m_getParent, stockTr);
  void* act = Invoke(m_activeSelf, stockGo); bool stockActive = act && *(bool*)((char*)act + 0x10);

  bool off = false, on = true; void* aOff[1] = { &off }; void* aOn[1] = { &on };
  if (stockActive) Invoke(m_setActive, stockGo, aOff);                 // an inactive original gives an inactive copy
  void* clone = CloneObject(stock);
  if (stockActive) Invoke(m_setActive, stockGo, aOn);
  if (!clone) { Log("extra boat: Instantiate threw; nothing added"); return; }
  void* cloneGo = Invoke(m_getGameObject, clone); void* cloneTr = Invoke(m_getTransform, clone);
  std::string goName = g_extraClass + " Player";
  SetName(cloneGo, goName.c_str());
  void* coll = CollOf(clone);
  if (!coll) { Log("extra boat: the copy has no CustomCollection; nothing added"); return; }
  SetCollClass(coll, g_extraClass);                                    // writes collectionClass and parameters['Class']
  { bool stay = false; void* a[2] = { parent, &stay }; Invoke(m_setParent, cloneTr, a); }   // the 1-arg SetParent ignores a[1]
  if (!parent) {                                                       // a root object: put it in the stock boat's scene
    void* scene = m_getScene ? Invoke(m_getScene, stockGo) : nullptr;  // boxed Scene: its handle after the 0x10 header
    if (scene && m_moveToScene) { void* a[2] = { cloneGo, (char*)scene + 0x10 }; Invoke(m_moveToScene, nullptr, a); }
    else Log("extra boat: the stock boat is a root object and the copy could not be moved to its scene (get_scene %p MoveGameObjectToScene %p)", m_getScene, m_moveToScene);
  }

  void* nav = *(void**)((char*)entry + oNav); void* cloneNav = nav; const char* navWhere = "none";
  if (nav) {
    void* navTr = Invoke(m_getTransform, nav);
    if (IsUnder(navTr, stockTr)) { cloneNav = FindChildComponent(clone, "Core", "NavigationObject"); navWhere = cloneNav ? "inside the boat, the copy's own" : "inside the boat, but the copy has none (shared)"; if (!cloneNav) cloneNav = nav; }
    else { navWhere = "outside the boat (shared with the stock boat)"; g_cloneNav = nav; }   // RepointNavManager moves it to whichever boat sails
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
      for (size_t i = 0; i < rs.size(); i++) if (g_forcedOff.count(*(void**)((char*)rs[i] + 0x10))) { bool t = true; void* a[1] = { &t }; Invoke(g_mapi.forceOff, rc[i], a); copied++; }
    DLog("extra boat: %d hidden stock gun meshes hidden on the copy too (%d/%d renderers%s)", copied, (int)rs.size(), (int)rc.size(),
         !api ? ", the gun model API is not ready" : rs.size() != rc.size() ? ", trees differ: nothing copied" : "");
  }
  if (!ListAdd(list, nc)) { Log("extra boat: could not add to playerCrafts; the copy stays unused"); return; }
  g_cloneCraft = clone; g_cloneStock = stock; g_cloneLastSeen = -1;
  Pin(clone); Pin(stock);
  Log("extra boat: registered %s as playerCrafts[%d] (copy of '%s' entry %d, copy %p, GameObject '%s', stock was %s, parent %s, nav %s, preset %p, non-player name '%s')",
      g_extraClass.c_str(), n, NameOf(stockGo).c_str(), at, clone, goName.c_str(), stockActive ? "active" : "inactive",
      parent ? NameOf(Invoke(m_getGameObject, parent)).c_str() : "(root)", navWhere, *(void**)((char*)entry + oPreset), Str(*(void**)((char*)entry + oAlt)));
}
static void EnsureExtraBoat() {                                        // idempotent: once per GameManager
  if (g_extraClass.empty()) return;
  if (!g_boatSaveOk) {                                                 // without the save swap a save would hold a class vanilla cannot load
    static bool told = false; if (!told) { told = true; Log("extra boat: the save hook is off (hull camo save lookups); the extra boat is off"); }
    return;
  }
  void* gm = GmInstance();
  if (gm && gm != g_cloneGm) ExtraBoatAdd(gm);
}

// CrewNavigation asks MeshNavigationManager.instance.findObject(boat GameObject), which matches objects[i].navigationProxy;
// the nav world points at whichever of the two boats sails.
static void* g_cloneMnm = nullptr;
static void RepointNavManager(bool toCopy) {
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
  void* stockGo = Invoke(m_getGameObject, g_cloneStock); void* cloneGo = Invoke(m_getGameObject, g_cloneCraft);
  void* from = toCopy ? stockGo : cloneGo; void* to = toCopy ? cloneGo : stockGo;
  void* arr = *(void**)((char*)mnm + offObjects); int n = ArrLen(arr), moved = 0, there = 0;
  for (int i = 0; i < n; i++) {
    void* no = ArrAt(arr, i); if (!no) continue;
    void** p = (void**)((char*)no + offProxy);
    if (*p == to) there++;
    if (*p != from) continue;
    SetRef(no, p, to); moved++;
    void* exc = nullptr; if (m_refresh) il2cpp_runtime_invoke(m_refresh, no, nullptr, &exc);
    Log("extra boat: MeshNavigationManager %p: nav world '%s' now points at the %s (refreshDynamics %s)", mnm, NameOf(Invoke(m_getGameObject, no)).c_str(), toCopy ? "copy" : "stock boat", exc ? "threw" : "done");
  }
  if (!moved && mnm != g_cloneMnm) DLog("extra boat: MeshNavigationManager %p: %d nav worlds, %d already on the %s", mnm, n, there, toCopy ? "copy" : "stock boat");
  g_cloneMnm = mnm;
}

// Only one of the two boats may be live: an active idle one keeps its crew AI scoring tasks against the shared nav
// world, which then names the other boat ("Navigation object of ... is missing" every task). The one not sailed is
// switched off; the copy's CrewAI.navigation.craft is pointed at the copy if it still names the stock boat.
static void SettleCopy(int seen) {
  static void* m_isActive = nullptr; static int offNav = -1, offCraft = -1;
  if (!m_isActive) {
    void* go = FindClass("UnityEngine", "GameObject"); m_isActive = go ? FindMethod(go, "get_activeSelf", 0) : nullptr;
    offNav = FieldOffset(FindClass("Core", "CrewAI"), "navigation"); offCraft = FieldOffset(FindClass("Core", "CrewNavigation"), "craft");
    DLog("extra boat: settle lookups activeSelf %p CrewAI.navigation %d CrewNavigation.craft %d", m_isActive, offNav, offCraft);
  }
  if (seen == 1 || seen == 2) {
    void* idle = seen == 1 ? g_cloneStock : g_cloneCraft;
    void* idleGo = Invoke(m_getGameObject, idle);
    void* act = m_isActive ? Invoke(m_isActive, idleGo) : nullptr;
    if (act && *(bool*)((char*)act + 0x10)) {
      bool off = false; void* a[1] = { &off }; Invoke(m_setActive, idleGo, a);
      Log("extra boat: the %s was still active while the %s sails; switched it off", seen == 1 ? "stock boat" : "copy", seen == 1 ? "copy" : "stock boat");
    }
  }
  if (offNav < 0 || offCraft < 0) return;
  for (int side = 0; side < 2; side++) {                               // log both boats' crew nav craft, fix the copy's
    void* ai = FindChildComponent(side ? g_cloneStock : g_cloneCraft, "Core", "CrewAI");
    void* cn = ai ? *(void**)((char*)ai + offNav) : nullptr;
    void** pc = cn ? (void**)((char*)cn + offCraft) : nullptr;
    const char* who = !pc ? "none" : *pc == g_cloneCraft ? "the copy" : *pc == g_cloneStock ? "the stock boat" : "other";
    static void* lastCraft[2] = {}; if (pc && *pc == lastCraft[side]) continue;
    if (pc) lastCraft[side] = *pc;
    DLog("extra boat: %s boat's CrewAI %p navigation.craft = %s (%p)", side ? "stock" : "copy", ai, who, pc ? *pc : nullptr);
    if (!side && pc && *pc == g_cloneStock) { SetRef(cn, pc, g_cloneCraft); lastCraft[0] = g_cloneCraft; Log("extra boat: copy's CrewAI.navigation.craft pointed at the copy"); }
  }
}

// ---- ownership: extra_boat_grant=1 does what the boat shop's purchase does (RosterManagerBoatType.purchaseByIndex),
// without the RP: select the copy, CampaignManager.initCraft (hull name, crew, camo), CampaignState.addCraft, then put
// the previous boat back. Only on the campaign map (not in battle, not on the loadout screen), when the campaign does
// not own the extra class yet.
static void* CampaignCurrent() {
  static void* f = nullptr; if (!f) { void* k = FindClass("Core.Campaign", "CampaignState"); f = k ? il2cpp_class_get_field_from_name(k, "_current") : nullptr; }
  void* v = nullptr; if (f) il2cpp_field_static_get_value(f, &v);
  return v;
}
static std::string OwnedBoats(void* state, int offLoadouts, bool* hasExtra) {
  void* list = *(void**)((char*)state + offLoadouts); std::string s; int n = ListCount(list);
  if (hasExtra) *hasExtra = false;
  for (int i = 0; i < n; i++) {
    void* c = ListAt(list, i); std::string cls = CollClass(c);
    if (hasExtra && cls == g_extraClass) *hasExtra = true;
    s += (i ? ", " : "") + cls + ":" + CollName(c);
  }
  return s;
}
static void ExtraGrantTick() {
  static bool done = false;
  if (!g_extraGrant || done || !g_cloneCraft || !g_boatSaveOk || EngagementInstance()) return;
  static void *kState = nullptr, *m_add = nullptr, *m_init = nullptr, *m_select = nullptr, *fCcm = nullptr; static int offLoadouts = -1, offSel = -1;
  if (!kState) {
    kState = FindClass("Core.Campaign", "CampaignState");
    m_add = kState ? FindMethod(kState, "addCraft", 1) : nullptr; offLoadouts = FieldOffset(kState, "craftLoadouts");
    void* cm = FindClass("Core.Campaign", "CampaignManager"); m_init = cm ? FindMethod(cm, "initCraft", 0) : nullptr;
    void* gk = FindClass("Core", "GameManager"); m_select = gk ? FindMethod(gk, "selectCraft", 1, "Core.CombatEntity") : nullptr; offSel = FieldOffset(gk, "playerSelectedCraft");
    void* ck = FindClass("Core.Customization", "CraftCustomizationManager"); fCcm = ck ? il2cpp_class_get_field_from_name(ck, "instance") : nullptr;
    if (!m_add || offLoadouts < 0 || !m_init || !m_select || offSel < 0) {
      Log("extra boat: grant lookups failed (addCraft %p craftLoadouts +%d initCraft %p selectCraft %p playerSelectedCraft +%d); no grant", m_add, offLoadouts, m_init, m_select, offSel);
      done = true; return;
    }
  }
  void* state = CampaignCurrent(); void* gm = GmInstance();
  if (!state || !gm || gm != g_cloneGm) return;
  void* ccm = nullptr; if (fCcm) il2cpp_field_static_get_value(fCcm, &ccm);
  if (ccm && *(void**)((char*)ccm + 0x10)) return;                   // the loadout screen is open (the static is never cleared; m_CachedPtr is 0 once destroyed)
  void* prev = *(void**)((char*)gm + offSel);
  if (!prev) return;
  bool has = false; std::string before = OwnedBoats(state, offLoadouts, &has);
  done = true;                                                         // one try per session
  if (has) { Log("extra boat: the campaign already owns %s (%s); no grant", g_extraClass.c_str(), before.c_str()); return; }
  void* exc = nullptr; void* a[1] = { g_cloneCraft };
  il2cpp_runtime_invoke(m_select, gm, a, &exc);
  if (exc) { Log("extra boat: grant: selectCraft(copy) threw; nothing granted"); return; }
  il2cpp_runtime_invoke(m_init, nullptr, nullptr, &exc);
  bool initOk = !exc;
  void* coll = CollOf(g_cloneCraft);
  // initCraft's hull name is fixed per boat type (prefix-code`name), so the copy would get the stock boat's; the lost
  // check (CampaignState.isCraftLost) matches names with Contains, so one sinking would mark both lost. The extra
  // class goes before the backtick: PT-109`X -> PT-109B`X, neither name containing the other.
  if (coll && initOk) {
    std::string n = CollName(coll); size_t t = n.find('`');
    if (t != std::string::npos && (t == 0 || n[t - 1] != 'B')) SetRef(coll, (char*)coll + g_xc.offName, il2cpp_string_new((n.substr(0, t) + "B" + n.substr(t)).c_str()));
  }
  void* aa[1] = { coll }; exc = nullptr;
  if (coll && initOk) il2cpp_runtime_invoke(m_add, state, aa, &exc);
  bool has2 = false; OwnedBoats(state, offLoadouts, &has2);
  bool addOk = coll && initOk && !exc && has2;
  bool off = false; void* ao[1] = { &off };
  Invoke(m_setActive, Invoke(m_getGameObject, g_cloneCraft), ao);     // as purchaseByIndex leaves the boat it bought
  void* ap[1] = { prev }; exc = nullptr; il2cpp_runtime_invoke(m_select, gm, ap, &exc);
  bool backOk = !exc;
  if (prev != g_cloneCraft) Invoke(m_setActive, Invoke(m_getGameObject, prev), ao);
  Log("extra boat: %s %s (initCraft %s, hull name '%s', addCraft %s, previous boat '%s' selected again %s). Owned before: %s; now: %s",
      addOk ? "granted" : "NOT granted", g_extraClass.c_str(), initOk ? "ok" : "THREW", CollName(coll).c_str(), addOk ? "ok" : exc ? "THREW" : !initOk ? "skipped" : "returned without adding it (a dead boat of that name?)", NameOf(Invoke(m_getGameObject, prev)).c_str(),
      backOk ? "ok" : "THREW", before.c_str(), OwnedBoats(state, offLoadouts, nullptr).c_str());
}

// ---- loadout screen: CraftCustomizationManager.Awake picks its showroom boat by EntityType, so the donor's; while the
// copy is the selected boat, that showroom boat takes the extra class for this visit (the showroom is rebuilt each
// visit), so the screen loads and writes the extra boat's own entry.
static void (*g_ccmAwakeOrig)(void*, void*) = nullptr;
static bool SwapMethodPointer(void* mi, void* hook, void** orig);     // wm_hull_camo.h
static void CcmRelabel(void* self) {
  static int offSel = -2;
  {
    if (offSel == -2) offSel = FieldOffset("Core.Customization", "CraftCustomizationManager", "selectedCraft");
    void* sel = offSel >= 0 ? *(void**)((char*)self + offSel) : nullptr;
    void* pc = PlayerCraft();
    void* coll = CollOf(sel);
    if (pc != g_cloneCraft) { DLog("showroom: Awake, the selected boat is not %s; showroom '%s' keeps class %s", g_extraClass.c_str(), sel ? NameOf(Invoke(m_getGameObject, sel)).c_str() : "-", CollClass(coll).c_str()); return; }
    if (!coll) { Log("showroom: Awake, the showroom boat has no CustomCollection; not relabelled"); return; }
    std::string was = CollClass(coll);
    SetCollClass(coll, g_extraClass);
    Log("showroom: Awake relabelled '%s' %s -> %s (if the game's 'Attempting craft load from save' line in Player.log names %s, it ran too early)",
        NameOf(Invoke(m_getGameObject, sel)).c_str(), was.c_str(), g_extraClass.c_str(), was.c_str());
  }
}
static void Hooked_CcmAwake(void* self, void* mi) {
  g_ccmAwakeOrig(self, mi);
  static int faults = 0;
  if (g_extraClass.empty() || !g_cloneCraft || faults >= 3) return;
  __try { CcmRelabel(self); }
  __except (EXCEPTION_EXECUTE_HANDLER) { if (++faults >= 3) Log("showroom: faults while relabelling; off"); }
}

// ---- loading: CustomCollection.setDataBlock (called directly from a dozen places, so a code detour). A data proxy
// (an owned-boat entry, GameObject "Proxy CollectionObject ...") that carries MOD_BOAT takes the extra class; a live
// boat keeps the class it had. Either way the key is removed, so a stock boat never inherits it.
static void (*g_setDataBlockOrig)(void*, void*, void*) = nullptr;
static void AfterSetDataBlock(void* self, void* beforeStr) {      // beforeStr: the managed class string before the call
  std::string go = NameOf(Invoke(m_getGameObject, self));
  bool proxy = go.compare(0, 22, "Proxy CollectionObject") == 0;
  std::string before = beforeStr ? std::string(Str(beforeStr)) : std::string();
  // A live boat that had the extra class keeps it, key or not: a loadout preset saved from the donor carries the donor
  // class, and the loadout screen would then save over the donor's entry.
  if (!proxy && before == g_extraClass && CollClass(self) != g_extraClass) {
    std::string said = CollClass(self);
    SetCollClass(self, g_extraClass);
    Log("boat load: live boat '%s' kept %s (the data said %s)", go.c_str(), g_extraClass.c_str(), said.c_str());
  }
  void* ka[1] = { il2cpp_string_new(kBoatKey) };
  void* p = Invoke(g_xc.getCustom, self, ka);
  if (!p) return;
  std::string want = Str(*(void**)((char*)p + g_xc.offPValue));
  std::string now = CollClass(self);
  if (want != g_extraClass) {                                          // another donor's extra boat: an entry keeps its key for that day
    if (!proxy) Invoke(g_xc.removeCustom, self, ka);
    Log("boat load: '%s' carries %s=%s, not this game's extra boat (%s); left as %s", go.c_str(), kBoatKey, want.c_str(), g_extraClass.c_str(), now.c_str());
    return;
  }
  if (proxy) {                                                         // the game looks the class up in playerCrafts next: register first
    EnsureExtraBoat();
    if (!g_cloneCraft || g_cloneGm != GmInstance()) {
      Log("boat load: owned-boat entry '%s' carries %s=%s but the copy is not registered; left as %s, key kept", go.c_str(), kBoatKey, want.c_str(), now.c_str());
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
  if (g_extraClass.empty() || !g_xc.ok || !self || faults >= 3) return;
  __try { AfterSetDataBlock(self, before); }
  __except (EXCEPTION_EXECUTE_HANDLER) { if (++faults >= 3) Log("boat load: faults; the extra boat may load as the donor class"); }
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
  if (!g_setDataBlockOrig) Log("extra boat: the load hook failed; a saved %s loads as %s", g_extraClass.c_str(), g_cloneWanted.c_str());
  Log("extra boat: on, %s = a copy of %s (save key %s, grant %s)", g_extraClass.c_str(), g_cloneWanted.c_str(), kBoatKey, g_extraGrant ? "on" : "off");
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
  if (boats < 2) return;
  void* a[1] = { il2cpp_type_get_object(il2cpp_class_get_type(kInv)) };
  void* arr = Invoke(findAll, nullptr, a);
  int n = (int)ArrLen(arr);
  for (int i = 0; i < n; i++) {
    void* p = ArrAt(arr, i);
    if (!p) continue;
    int* sz = (int*)((char*)p + offSize);                              // Vector2Int; Capacity = x * y
    int cap = sz[0] * sz[1];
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

// Called from OnGuiTick (game thread): install, add the copy once per GameManager, then keep the two boats apart.
static void BoatCloneTick() {
  if (g_cloneWanted.empty()) return;
  if (g_extraClass.empty()) g_extraClass = g_cloneWanted + "B";
  ExtraBoatInstall();
  DWORD now = GetTickCount();
  if ((LONG)(now - g_cloneNextCheck) < 0) return;
  g_cloneNextCheck = now + 5000;
  EnsureExtraBoat();
  if (!g_cloneCraft) return;
  SafeGrowRosterPanels();
  void* pc = PlayerCraft();
  int seen = !pc ? 0 : pc == g_cloneCraft ? 1 : pc == g_cloneStock ? 2 : 3;
  if (seen == 1 || seen == 2) RepointNavManager(seen == 1);          // the nav world follows whichever boat is live
  SettleCopy(seen);
  ExtraGrantTick();
  if (seen == g_cloneLastSeen) return;
  g_cloneLastSeen = seen;
  if (seen == 1 && g_cloneNav) {                                       // rebuild the deck blockers from the copy's proxies
    static void* m_refresh = nullptr; if (!m_refresh) { void* k = FindClass("Core.MeshNav", "NavigationObject"); m_refresh = k ? FindMethod(k, "refreshDynamics", 0) : nullptr; }
    void* exc = nullptr; if (m_refresh) il2cpp_runtime_invoke(m_refresh, g_cloneNav, nullptr, &exc);
    DLog("extra boat: NavigationObject.refreshDynamics %s", !m_refresh ? "not found" : exc ? "threw" : "done");
  }
  static const char* what[] = { "no player boat", "the EXTRA boat", "the stock boat it was copied from", "another boat" };
  Log("extra boat: the player now sails %s%s", seen == 1 ? (g_extraClass + " (" + what[1] + ")").c_str() : what[seen], EngagementInstance() ? " (in battle)" : "");
}
static void SafeBoatCloneTick() {
  if (g_cloneFaults >= 3 || g_cloneWanted.empty()) return;
  __try { BoatCloneTick(); }
  __except (EXCEPTION_EXECUTE_HANDLER) { if (++g_cloneFaults >= 3) Log("extra boat: repeated faults; off for this session"); else Log("extra boat: fault (%d)", g_cloneFaults); }
}
