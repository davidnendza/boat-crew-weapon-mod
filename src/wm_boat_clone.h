// TEST ONLY, off unless drops.ini has test_clone_boat=<boat class, e.g. PT-109>: the first step towards new player boats
// (a fragment of weaponmod.cpp, included in order, not standalone).
//
// Every way the game picks the player's boat (campaign load, boat shop, waves, the co-op host) looks it up in
// GameManager.instance.playerCrafts (List<NavigableCraft>) by its CustomCollection.collectionClass, the shop by the
// GameObject name. This swaps the named boat's entry for a runtime copy with the same class and name, so saves stay
// plain stock saves. The question it answers: does a copied boat sail, fight, save and survive scene changes?
//
// The copy is made from an inactive stock boat (an active one is switched off for the copy and back on), so none of
// its Awake/OnEnable runs before the game selects it. Instantiate(original, parent) is stripped from this build, so the
// copy is moved next to the stock boat afterwards. The stock boat stays in the scene, out of the list.
static void* g_cloneGm = nullptr;                                     // the GameManager the swap was done for
static void* g_cloneCraft = nullptr, *g_cloneStock = nullptr;
static int g_cloneFaults = 0, g_cloneLastSeen = -1;
static DWORD g_cloneNextCheck = 0;

static void* GmInstance() {
  static void* f = nullptr; if (!f) { void* k = FindClass("Core", "GameManager"); f = k ? il2cpp_class_get_field_from_name(k, "instance") : nullptr; }
  void* v = nullptr; if (f) il2cpp_field_static_get_value(f, &v);
  return v;
}

static const char* CraftClass(void* craft, int offClass) {
  void* cc = craft ? FindChildComponent(craft, "Core.Customization", "CustomCollection") : nullptr;
  return cc ? Str(*(void**)((char*)cc + offClass)) : "(no CustomCollection)";
}

static bool IsUnder(void* tr, void* root) {                           // tr is root or one of its descendants
  for (int i = 0; tr && i < 64; i++, tr = Invoke(m_getParent, tr)) if (tr == root) return true;
  return false;
}

// The crew walk on a separate nav-world copy of the deck (the NavigationObject, outside the boat and shared); its
// navigationProxy names the boat it serves, so RepointNavManager moves it to whichever boat is live.
static void* g_cloneNav = nullptr;
static void BoatCloneSwap(void* gm) {
  static int offList = -1, offClass = -1, oCraft = -1, oNav = -1, oPreset = -1, oAlt = -1;
  static void *m_activeSelf = nullptr, *m_getScene = nullptr, *m_moveToScene = nullptr;
  if (offList < 0) {
    offList = FieldOffset("Core", "GameManager", "playerCrafts");
    offClass = FieldOffset("Core.Customization", "CustomCollection", "collectionClass");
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
  if (offClass < 0 || !m_activeSelf) { Log("boat clone test: a lookup failed (class %d activeSelf %p); off", offClass, m_activeSelf); return; }
  void* ncClass = il2cpp_object_get_class(ListAt(list, 0));
  if (oCraft < 0) {
    oCraft = FieldOffset(ncClass, "craft"); oNav = FieldOffset(ncClass, "nav");
    oPreset = FieldOffset(ncClass, "campaignLoadoutPreset"); oAlt = FieldOffset(ncClass, "nonPlayerAlternative");
  }
  if (oCraft < 0 || oNav < 0 || oPreset < 0 || oAlt < 0) { Log("boat clone test: NavigableCraft fields missing (%d %d %d %d); off", oCraft, oNav, oPreset, oAlt); return; }

  int at = -1; std::string all;
  for (int i = 0; i < n; i++) {
    void* e = ListAt(list, i); void* c = e ? *(void**)((char*)e + oCraft) : nullptr;
    std::string cls = c ? CraftClass(c, offClass) : "(empty)";
    all += (i ? ", " : "") + cls;
    if (at < 0 && cls == g_cloneWanted) at = i;
  }
  Log("boat clone test: %d player boats in GameManager.playerCrafts: %s", n, all.c_str());
  if (at < 0) { Log("boat clone test: no boat of class '%s'; nothing copied", g_cloneWanted.c_str()); return; }

  void* entry = ListAt(list, at);
  void* stock = *(void**)((char*)entry + oCraft);
  void* stockGo = Invoke(m_getGameObject, stock); void* stockTr = Invoke(m_getTransform, stock);
  void* parent = Invoke(m_getParent, stockTr);
  void* act = Invoke(m_activeSelf, stockGo); bool stockActive = act && *(bool*)((char*)act + 0x10);
  std::string stockName = NameOf(stockGo);

  bool off = false, on = true; void* aOff[1] = { &off }; void* aOn[1] = { &on };
  if (stockActive) Invoke(m_setActive, stockGo, aOff);                 // an inactive original gives an inactive copy
  void* clone = CloneObject(stock);
  if (stockActive) Invoke(m_setActive, stockGo, aOn);
  if (!clone) { Log("boat clone test: Instantiate threw; nothing copied"); return; }
  void* cloneGo = Invoke(m_getGameObject, clone); void* cloneTr = Invoke(m_getTransform, clone);
  SetName(cloneGo, stockName.c_str());                                 // the shop matches boats by GameObject name
  { bool stay = false; void* a[2] = { parent, &stay }; Invoke(m_setParent, cloneTr, a); }   // the 1-arg SetParent ignores a[1]
  if (!parent) {                                                       // a root object: put it in the stock boat's scene
    void* scene = m_getScene ? Invoke(m_getScene, stockGo) : nullptr;  // boxed Scene: its handle after the 0x10 header
    if (scene && m_moveToScene) { void* a[2] = { cloneGo, (char*)scene + 0x10 }; Invoke(m_moveToScene, nullptr, a); }
    else Log("boat clone test: the stock boat is a root object and the copy could not be moved to its scene (get_scene %p MoveGameObjectToScene %p)", m_getScene, m_moveToScene);
  }

  void* nav = *(void**)((char*)entry + oNav); void* cloneNav = nav; const char* navWhere = "none";
  if (nav) {
    void* navTr = Invoke(m_getTransform, nav);
    if (IsUnder(navTr, stockTr)) { cloneNav = FindChildComponent(clone, "Core", "NavigationObject"); navWhere = cloneNav ? "inside the boat, the copy's own" : "inside the boat, but the copy has none (shared)"; if (!cloneNav) cloneNav = nav; }
    else {
      navWhere = "outside the boat (shared with the stock boat)";
      int offProxy = FieldOffset("Core.MeshNav", "NavigationObject", "navigationProxy");
      void* px = offProxy >= 0 ? *(void**)((char*)nav + offProxy) : nullptr;
      Log("boat clone test: nav world '%s', its navigationProxy '%s' (%s)", NameOf(Invoke(m_getGameObject, nav)).c_str(), px ? NameOf(px).c_str() : "(none)",
          !px ? "-" : px == stockGo ? "the stock boat" : "not the stock boat");
      g_cloneNav = nav;                                                  // repointed by RepointNavManager once the copy is sailed: the title screen still runs the stock boat's crew
    }
  }

  void* nc = il2cpp_object_new(ncClass);
  { void* ctor = il2cpp_class_get_method_from_name(ncClass, ".ctor", 0); if (ctor) Invoke(ctor, nc); }
  SetRef(nc, (char*)nc + oCraft, clone);
  SetRef(nc, (char*)nc + oNav, cloneNav);
  SetRef(nc, (char*)nc + oPreset, *(void**)((char*)entry + oPreset));
  SetRef(nc, (char*)nc + oAlt, *(void**)((char*)entry + oAlt));
  // Gun models hide the stock gun meshes with Renderer.forceRenderingOff, which Instantiate does not copy: on the copy the
  // stock gun drew again over the model (the Solothurn looked like an Oerlikon). Both trees list renderers in the same order;
  // get_forceRenderingOff is stripped, so the stock side is checked against the renderers the gun models hid (g_forcedOff).
  {
    std::vector<void*> rs, rc; int kept = 0; std::vector<std::string> none;
    bool api = g_mapi.forceOff && g_mapi.getComponent && g_mapi.childCount && g_mapi.rendererType;
    if (api) { CollectRenderersExcept(stockTr, 0, none, rs, &kept); CollectRenderersExcept(cloneTr, 0, none, rc, &kept); }
    int copied = 0;
    if (rs.size() == rc.size())
      for (size_t i = 0; i < rs.size(); i++) if (g_forcedOff.count(*(void**)((char*)rs[i] + 0x10))) { bool t = true; void* a[1] = { &t }; Invoke(g_mapi.forceOff, rc[i], a); copied++; }
    Log("boat clone test: %d hidden stock gun meshes hidden on the copy too (%d/%d renderers%s)", copied, (int)rs.size(), (int)rc.size(),
        !api ? ", the gun model API is not ready" : rs.size() != rc.size() ? ", trees differ: nothing copied" : "");
  }
  if (!ListSetAt(list, at, nc)) { Log("boat clone test: could not replace list entry %d; the copy stays unused", at); return; }
  g_cloneCraft = clone; g_cloneStock = stock; g_cloneLastSeen = -1;
  Pin(clone); Pin(stock);
  int offSel = FieldOffset("Core", "GameManager", "playerSelectedCraft");
  void* sel = offSel >= 0 ? *(void**)((char*)gm + offSel) : nullptr;
  Log("boat clone test: '%s' (class %s, entry %d) swapped for a copy %p (stock %p, stock was %s, parent %s, nav %s; non-player name '%s'). Selected boat now: %s",
      stockName.c_str(), g_cloneWanted.c_str(), at, clone, stock, stockActive ? "active" : "inactive", parent ? NameOf(Invoke(m_getGameObject, parent)).c_str() : "(root)",
      navWhere, Str(*(void**)((char*)entry + oAlt)), sel == stock ? "the STOCK boat (until the game selects again)" : sel ? "another boat" : "none");
}

// CrewNavigation asks MeshNavigationManager.instance.findObject(boat GameObject), which matches objects[i].navigationProxy;
// a scene's manager may hold its own nav worlds, so every manager is checked and its stock-boat ones point at the copy.
static void* g_cloneMnm = nullptr;
static void RepointNavManager(bool toCopy) {
  static void* fInst = nullptr; static int offObjects = -1, offProxy = -1; static void* m_refresh = nullptr;
  if (!fInst) {
    void* k = FindClass("Core.MeshNav", "MeshNavigationManager");
    fInst = k ? il2cpp_class_get_field_from_name(k, "instance") : nullptr; offObjects = FieldOffset(k, "objects");
    void* nk = FindClass("Core.MeshNav", "NavigationObject");
    offProxy = FieldOffset(nk, "navigationProxy"); m_refresh = nk ? FindMethod(nk, "refreshDynamics", 0) : nullptr;
    if (!fInst || offObjects < 0 || offProxy < 0) { Log("boat clone test: MeshNavigationManager lookups failed (%p %d %d)", fInst, offObjects, offProxy); g_cloneMnm = (void*)1; }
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
    Log("boat clone test: MeshNavigationManager %p: nav world '%s' now points at the %s (refreshDynamics %s)", mnm, NameOf(Invoke(m_getGameObject, no)).c_str(), toCopy ? "copy" : "stock boat", exc ? "threw" : "done");
  }
  if (!moved && mnm != g_cloneMnm) Log("boat clone test: MeshNavigationManager %p: %d nav worlds, %d already on the %s", mnm, n, there, toCopy ? "copy" : "stock boat");
  g_cloneMnm = mnm;
}

// While the copy is sailed: the stock boat is out of playerCrafts but stays active, and its own CrewAI keeps scoring
// crew tasks against a nav world that now names the copy ("Navigation object of ... is missing" every task). Switch it
// off, and point the copy's CrewAI.navigation.craft at the copy if it still names the stock boat.
static void SettleCopy(bool sailing) {
  static void* m_isActive = nullptr; static int offNav = -1, offCraft = -1;
  if (!m_isActive) {
    void* go = FindClass("UnityEngine", "GameObject"); m_isActive = go ? FindMethod(go, "get_activeSelf", 0) : nullptr;
    offNav = FieldOffset(FindClass("Core", "CrewAI"), "navigation"); offCraft = FieldOffset(FindClass("Core", "CrewNavigation"), "craft");
    Log("boat clone test: settle lookups activeSelf %p CrewAI.navigation %d CrewNavigation.craft %d", m_isActive, offNav, offCraft);
  }
  void* stockGo = Invoke(m_getGameObject, g_cloneStock);
  void* act = m_isActive ? Invoke(m_isActive, stockGo) : nullptr;
  if (sailing && act && *(bool*)((char*)act + 0x10)) {
    bool off = false; void* a[1] = { &off }; Invoke(m_setActive, stockGo, a);
    Log("boat clone test: the stock boat was still active (its crew AI kept running); switched it off");
  }
  if (offNav < 0 || offCraft < 0) return;
  for (int side = 0; side < 2; side++) {                               // log both boats' crew nav craft, fix the copy's
    void* ai = FindChildComponent(side ? g_cloneStock : g_cloneCraft, "Core", "CrewAI");
    void* cn = ai ? *(void**)((char*)ai + offNav) : nullptr;
    void** pc = cn ? (void**)((char*)cn + offCraft) : nullptr;
    const char* who = !pc ? "none" : *pc == g_cloneCraft ? "the copy" : *pc == g_cloneStock ? "the stock boat" : "other";
    static void* lastCraft[2] = {}; if (pc && *pc == lastCraft[side]) continue;
    if (pc) lastCraft[side] = *pc;
    Log("boat clone test: %s boat's CrewAI %p navigation.craft = %s (%p)", side ? "stock" : "copy", ai, who, pc ? *pc : nullptr);
    if (!side && pc && *pc == g_cloneStock) { SetRef(cn, pc, g_cloneCraft); lastCraft[0] = g_cloneCraft; Log("boat clone test: copy's CrewAI.navigation.craft pointed at the copy"); }
  }
  // Probe: which ACTIVE CrewAI still asks the nav manager for a boat it does not know (the remaining warnings)
  static void *tCrewAi = nullptr, *m_find = nullptr, *fMnm = nullptr, *m_inHier = nullptr;
  if (!tCrewAi) {
    InitSeatIcons();                                                   // resolves Object.FindObjectsByType
    void* k = FindClass("Core", "CrewAI"); tCrewAi = k ? il2cpp_type_get_object(il2cpp_class_get_type(k)) : nullptr;
    void* mk = FindClass("Core.MeshNav", "MeshNavigationManager");
    m_find = mk ? FindMethod(mk, "findObject", 1) : nullptr; fMnm = mk ? il2cpp_class_get_field_from_name(mk, "instance") : nullptr;
    void* go = FindClass("UnityEngine", "GameObject"); m_inHier = go ? FindMethod(go, "get_activeInHierarchy", 0) : nullptr;
    Log("boat clone test: probe lookups CrewAI type %p findObject %p FindObjectsByType %p", tCrewAi, m_find, g_objFindBy);
  }
  if (!tCrewAi || !m_find || !fMnm || !g_objFindBy || !m_inHier) return;
  void* mnm = nullptr; il2cpp_field_static_get_value(fMnm, &mnm);
  if (!mnm) return;
  int inactive = 0, sort = 0; void* a3[3] = { tCrewAi, &inactive, &sort };
  void* arr = Invoke(g_objFindBy, nullptr, a3); int n = ArrLen(arr), bad = 0;
  static std::string lastReport;
  std::string report;
  for (int i = 0; i < n; i++) {
    void* ai = ArrAt(arr, i); if (!ai) continue;
    void* cn = *(void**)((char*)ai + offNav); void* craft = cn ? *(void**)((char*)cn + offCraft) : nullptr;
    void* craftGo = craft ? Invoke(m_getGameObject, craft) : nullptr;
    void* ih = craftGo ? Invoke(m_inHier, craftGo) : nullptr; bool live = ih && *(bool*)((char*)ih + 0x10);
    void* a[1] = { craftGo }; void* found = (craftGo && live) ? Invoke(m_find, mnm, a) : nullptr;
    void* aiGo = Invoke(m_getGameObject, ai); void* par = Invoke(m_getParent, Invoke(m_getTransform, ai));
    char line[400];
    snprintf(line, sizeof line, "\n  CrewAI %p on '%s' (parent '%s'): craft %s %p '%s' %s, nav world %s", ai, NameOf(aiGo).c_str(), par ? NameOf(Invoke(m_getGameObject, par)).c_str() : "(root)",
             craft == g_cloneCraft ? "COPY" : craft == g_cloneStock ? "STOCK" : "other", craft, craftGo ? NameOf(craftGo).c_str() : "-", live ? "active" : "inactive",
             !live ? "not asked" : found ? "found" : "MISSING (this one spams the warning)");
    report += line; if (live && !found) bad++;
  }
  if (report != lastReport) { Log("boat clone test: %d active CrewAI, %d with a missing nav world:%s", n, bad, report.c_str()); lastReport = report; }
}

// Called from OnGuiTick: swap once per GameManager, then report which boat the player sails (every 5 s, on a change).
static void BoatCloneTick() {
  if (g_cloneWanted.empty()) return;
  DWORD now = GetTickCount();
  if ((LONG)(now - g_cloneNextCheck) < 0) return;
  g_cloneNextCheck = now + 5000;
  void* gm = GmInstance();
  if (gm && gm != g_cloneGm) BoatCloneSwap(gm);
  if (!g_cloneCraft) return;
  void* pc = PlayerCraft();
  int seen = !pc ? 0 : pc == g_cloneCraft ? 1 : pc == g_cloneStock ? 2 : 3;
  if (seen == 1 || seen == 2) RepointNavManager(seen == 1);          // the nav world follows whichever boat is live (title screen = stock)
  SettleCopy(seen == 1);                                              // the stock boat goes off only while the copy is sailed
  if (seen == g_cloneLastSeen) return;
  g_cloneLastSeen = seen;
  if (seen == 1 && g_cloneNav) {                                       // rebuild the deck blockers from the copy's proxies
    static void* m_refresh = nullptr; if (!m_refresh) { void* k = FindClass("Core.MeshNav", "NavigationObject"); m_refresh = k ? FindMethod(k, "refreshDynamics", 0) : nullptr; }
    void* exc = nullptr; if (m_refresh) il2cpp_runtime_invoke(m_refresh, g_cloneNav, nullptr, &exc);
    Log("boat clone test: NavigationObject.refreshDynamics %s", !m_refresh ? "not found" : exc ? "threw" : "done");
  }
  static const char* what[] = { "no player boat", "the COPY (test working)", "the STOCK boat (the copy was bypassed)", "another boat" };
  Log("boat clone test: the player now sails %s%s", what[seen], EngagementInstance() ? " (in battle)" : "");
}
static void SafeBoatCloneTick() {
  if (g_cloneFaults >= 3 || g_cloneWanted.empty()) return;
  __try { BoatCloneTick(); }
  __except (EXCEPTION_EXECUTE_HANDLER) { if (++g_cloneFaults >= 3) Log("boat clone test: repeated faults; off for this session"); else Log("boat clone test: fault (%d)", g_cloneFaults); }
}
