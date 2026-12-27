// NWNPad - quickbar access (names, icons, edit radial) for the HUD and the hub
#include "quickbar.h"
#include "control.h"
#include "uikit.h"
#include "game.h"
#include "hooks.h"
#include "text.h"
#include "res.h"
#include "log.h"
#include "pad.h"
#include "inv.h"
#include "render.h"
#include <cstdio>
#include <windows.h>
#include <cstring>
#include <map>
#include "gamedata.h"

using namespace G;

namespace {
const uintptr_t VA_QuickButton_HandleRightButton = 0x14085e810;   // opens the set-button / item radial
const uintptr_t VA_QuickButton_HandleTriggerTooltip = 0x14085e9b0;
const size_t QB_Type = 0x140, QB_IconRef = 0x11c, QB_Flags = 8;

typedef void (*ShowTooltip_t)(void* gm, void* exoStr, int p);
ShowTooltip_t o_ShowTooltip = nullptr;
bool g_capture = false;
std::string g_captured;

void hk_ShowTooltip(void* gm, void* s, int p) {
    if (g_capture) { g_captured = s ? ExoStr(s) : std::string(); return; }
    o_ShowTooltip(gm, s, p);
}

struct Key { uint8_t type; char ref[17]; bool operator<(const Key& o) const { return type != o.type ? type < o.type : strcmp(ref, o.ref) < 0; } };
struct Entry { Key key; std::string name; };
std::map<int, Entry> g_names;
}  // namespace

// ---- modes ----
// mode toggle buttons (type 10) carry the action mode (ACTION_MODE_*: 0 detect, 1 stealth, 2 parry,
// 3 power attack, 4 improved power attack, 5 counterspell, 6 flurry, 7 expertise, 8 improved expertise,
// 9 rapid shot, 10 defensive casting, 11 dirty fighting, 12 defensive stance); feat buttons (type 4) of
// the feats that toggle a mode count too (CNWSCreature::ToggleMode). The client creature keeps one flag
// per mode, set from the server's player state (CNWCMessage::HandleServerToPlayerUpdate_PlayerInfo).
namespace {
const size_t QB_Id = 0x118;
int ModeOfButton(void* b) {
    uint8_t t = F<uint8_t>(b, QB_Type);
    int id = F<int>(b, QB_Id);
    if (t == 10) return id >= 0 && id <= 12 ? id : -1;
    if (t == 4) {
        switch (id) {
        case 28: return 3; case 19: return 4; case 204: case 899: case 866: return 6;
        case 30: return 7; case 389: return 8; case 390: return 9; case 425: return 11; case 947: return 12;
        }
    }
    return -1;
}
int ModeFlag(void* cre, int mode) {          // -1 unknown (counterspell has no flag on the client)
    static const int ofs[13] = {0x234, 0x238, 0x240, 0x244, 0x248, -1, 0x258, 0x254, 0x25c, 0x260, 0x250, 0x264, 0x268};
    if (!cre || mode < 0 || mode > 12 || ofs[mode] < 0) return -1;
    return F<int>(cre, ofs[mode]) != 0;
}
struct Pending { int mode = -1; int want = 0; double t = 0; } g_pending[13];
}  // namespace

int QB_ModeState(int bank, int slot) {
    void* b = Control_QuickButton(bank, slot);
    void* pl = Player();
    if (!b || !pl) return 0;
    int m = ModeOfButton(b);
    if (m < 0 || m > 12) return 0;
    int on = ModeFlag(pl, m);
    Pending& p = g_pending[m];
    if (p.mode == m) {
        if (on == p.want || g_pad.now - p.t > 15.0) p.mode = -1;      // done (or never happened)
        else return 3;
    }
    return on == 1 ? 2 : 1;
}

void QB_NoteUsed(int bank, int slot) {
    void* b = Control_QuickButton(bank, slot);
    void* pl = Player();
    if (!b || !pl) return;
    int m = ModeOfButton(b);
    if (m < 0 || m > 12) return;
    int on = ModeFlag(pl, m);
    if (on < 0) return;
    g_pending[m] = {m, !on, g_pad.now};
    // one combat mode at a time: switching to another stance ends the current one
    Log("quickslot: mode %d %s", m, on ? "off" : "on");
}

void QB_Init() {}

void QB_InstallHooks() {
    void* p = (void*)GetProcAddress(GetModuleHandleA(nullptr), "?ShowTooltipText@CGuiMan@@QEAAXAEBVCExoString@@H@Z");
    if (p) o_ShowTooltip = (ShowTooltip_t)Hook_Create((uintptr_t)p - G::base + 0x140000000ULL, (void*)hk_ShowTooltip, "ShowTooltipText");
}

bool QB_Empty(int bank, int slot) {
    void* b = Control_QuickButton(bank, slot);
    return !b || F<uint8_t>(b, QB_Type) == 0;
}

uint32_t QB_Icon(int bank, int slot, bool* disabled) {
    void* b = Control_QuickButton(bank, slot);
    if (disabled) *disabled = b ? (F<uint32_t>(b, QB_Flags) & 1) != 0 : true;
    if (!b || !F<uint8_t>(b, QB_Type)) return 0;
    char ref[17] = {};
    memcpy(ref, (char*)b + QB_IconRef, 16);
    return ref[0] ? Res_Texture(ref) : 0;
}

std::string QB_Name(int bank, int slot) {
    void* b = Control_QuickButton(bank, slot);
    if (!b || !F<uint8_t>(b, QB_Type) || !o_ShowTooltip) return std::string();
    Key k{}; k.type = F<uint8_t>(b, QB_Type); memcpy(k.ref, (char*)b + QB_IconRef, 16);
    int idx = bank * 12 + slot;
    auto it = g_names.find(idx);
    if (it != g_names.end() && !(it->second.key < k) && !(k < it->second.key)) return it->second.name;
    // ask the button for its tooltip and catch the text instead of showing it
    g_capture = true; g_captured.clear();
    typedef void (*fn)(void*);
    ((fn)A(VA_QuickButton_HandleTriggerTooltip))(b);
    g_capture = false;
    std::string s = g_captured;
    size_t p = s.find(" : ");
    if (p != std::string::npos && p < 24) s = s.substr(p + 3);      // drop the key label ("F1 : ")
    while (!s.empty() && (s.back() == ' ' || s.back() == '\n')) s.pop_back();
    for (auto& c : s) if (c == '\n') c = ' ';
    g_names[idx] = {k, s};
    return s;
}

void QB_Edit(int bank, int slot) {
    void* b = Control_QuickButton(bank, slot);
    if (!b) return;
    int w, h; Control_GuiSize(w, h);
    Control_SetMouse(w / 2, h / 2);
    Log("quickbar edit bank %d slot %d", bank, slot);
    // always the full "assign" menu (attack, special attacks, abilities, cast, commands, actions, emotes):
    // a filled slot would show only its own options; the slot keeps its content if nothing is chosen
    uint8_t type = F<uint8_t>(b, 0x140);
    F<uint8_t>(b, 0x140) = 0;
    typedef void (*fn)(void*);
    ((fn)A(VA_QuickButton_HandleRightButton))(b);
    if (F<uint8_t>(b, 0x140) == 0) F<uint8_t>(b, 0x140) = type;
}

void QB_Clear(int bank, int slot) {
    void* b = Control_QuickButton(bank, slot);
    if (!b) return;
    Log("quickbar clear bank %d slot %d", bank, slot);
    typedef void (*fn)(void*);
    ((fn)A(0x14085fc60))(b);              // CGuiQuickButton::RadialMenuItemClearSlot
}

static const InvItem* CachedItem(uint32_t id) {
    struct E { InvItem it; double t; bool ok; };
    static std::map<uint32_t, E> cache;
    auto& e = cache[id];
    if (g_pad.now - e.t > 1.0) { e.t = g_pad.now; e.ok = Inv::Fill(id, e.it); }
    return e.ok ? &e.it : nullptr;
}

bool QB_DrawItem(int bank, int slot, float x, float y, float size, float a, bool round) {
    void* b = Control_QuickButton(bank, slot);
    if (!b || F<uint8_t>(b, QB_Type) != 1) return false;
    uint32_t id = F<uint32_t>(b, 0xec), id2 = F<uint32_t>(b, 0xf0);     // Linux 0x10c / 0x110
    const InvItem* it = CachedItem(id);
    const InvItem* it2 = id2 != 0x7f000000 && id2 != id ? CachedItem(id2) : nullptr;
    if (!it) return false;
    float s = round ? size * 0.72f : size;
    float ox = x + (size - s) * 0.5f, oy = y + (size - s) * 0.5f;
    if (it2) {                                          // weapon + off-hand pair: side by side
        Inv::DrawIcon(*it, ox, oy + s * 0.12f, s * 0.6f, a);
        Inv::DrawIcon(*it2, ox + s * 0.4f, oy + s * 0.28f, s * 0.6f, a);
    } else Inv::DrawIcon(*it, ox, oy, s, a);
    if (it->stack > 1) {
        char n[16]; snprintf(n, sizeof n, "%d", it->stack);
        R::TextRight(FONT_BODY_BOLD, size * 0.24f, x + size * (round ? 0.86f : 0.95f), y + size * (round ? 0.58f : 0.68f), n, Col(255, 255, 255).alpha(a));
    }
    return true;
}

bool QB_SetItem(int bank, int slot, uint32_t itemId, int power) {
    void* b = Control_QuickButton(bank, slot);
    if (!b) return false;
    typedef void (*fn)(void*, uint32_t, int, int);
    // CGuiQuickButton::SetButtonItem: low byte the active property (0xff: the item's own use), byte 2 its sub-entry
    ((fn)A(0x140867760))(b, itemId, 0xff0000 | (power >= 0 && power < 0xff ? power : 0xff), 0);
    Log("quickbar bank %d slot %d item %08x power %d -> type %d", bank, slot, itemId, power, F<uint8_t>(b, QB_Type));
    return F<uint8_t>(b, QB_Type) != 0;
}

void QB_Binding(int slot, int& mod, int& btn) {
    static const int m[12] = {0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3};
    static const int g[12] = {GL_X, GL_Y, GL_B, GL_X, GL_Y, GL_B, GL_A, GL_X, GL_Y, GL_B, GL_A, GL_A};
    mod = m[slot % 12]; btn = g[slot % 12];
}

// ---- tap / hold actions per slot ----
namespace {
struct Acts { uint8_t tap = 0, hold = 0; };
Acts g_acts[36];
std::string g_actChar;            // character the table belongs to ("" = not loaded)
double g_actCheck = -10;
std::string ActsIni() {
    char p[MAX_PATH] = {};
    GetModuleFileNameA(nullptr, p, MAX_PATH);
    if (char* e = strrchr(p, '\\')) *e = 0;
    return std::string(p) + "\\NWNPad-quickslots.ini";
}
std::string ActsSection() {
    void* pl = Player();
    std::string n = pl ? GD::ObjName(Id(pl)) : std::string();
    for (auto& c : n) if (c == '[' || c == ']' || c == '=' || c == ';') c = '_';
    return n;
}
void ActsSync() {
    if (g_pad.now - g_actCheck < 2.0 && !g_actChar.empty()) return;
    g_actCheck = g_pad.now;
    std::string sec = ActsSection();
    if (sec == g_actChar) return;
    g_actChar = sec;
    for (auto& a : g_acts) a = Acts();
    if (sec.empty()) return;
    std::string ini = ActsIni();
    for (int i = 0; i < 36; i++) {
        char k[8], v[8] = {};
        snprintf(k, sizeof k, "%d", i + 1);
        GetPrivateProfileStringA(sec.c_str(), k, "", v, sizeof v, ini.c_str());
        if (v[0] >= '0' && v[0] < '0' + SA_COUNT) g_acts[i].tap = v[0] - '0';
        if (v[0] && v[1] >= '0' && v[1] < '0' + SA_COUNT) g_acts[i].hold = v[1] - '0';
    }
}
}  // namespace

int QB_Act(int bank, int slot, bool hold) {
    int i = bank * 12 + slot;
    if (i < 0 || i >= 36) return SA_DEFAULT;
    ActsSync();
    return hold ? g_acts[i].hold : g_acts[i].tap;
}

void QB_CycleAct(int bank, int slot, bool hold) {
    int i = bank * 12 + slot;
    if (i < 0 || i >= 36) return;
    ActsSync();
    if (g_actChar.empty()) return;
    uint8_t& a = hold ? g_acts[i].hold : g_acts[i].tap;
    a = (a + 1) % SA_COUNT;
    char k[8], v[8];
    snprintf(k, sizeof k, "%d", i + 1);
    snprintf(v, sizeof v, "%d%d", g_acts[i].tap, g_acts[i].hold);
    WritePrivateProfileStringA(g_actChar.c_str(), k, g_acts[i].tap || g_acts[i].hold ? v : nullptr, ActsIni().c_str());
}

const char* QB_ActName(int act) {
    static const char* n[SA_COUNT] = {"Default", "Target", "Self", "Companion"};
    return act >= 0 && act < SA_COUNT ? n[act] : n[0];
}

uint32_t QB_ActColor(int act) {
    switch (act) {
    case SA_TARGET: return 0xe2463c;
    case SA_SELF: return 0x4cd35a;
    case SA_COMPANION: return 0xfff01e;       // lemon, apart from the UI's gold and the mode ring's amber
    }
    return 0;
}
