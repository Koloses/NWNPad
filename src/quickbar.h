// NWNPad - quickbar access (names, icons, edit radial) for the HUD and the hub
#pragma once
#include <string>
#include <cstdint>
void QB_Init();
void QB_InstallHooks();
std::string QB_Name(int bank, int slot);              // what the slot does ("" if empty)
bool QB_Empty(int bank, int slot);
uint32_t QB_Icon(int bank, int slot, bool* disabled = nullptr);   // GL texture or 0
void QB_Clear(int bank, int slot);
// put an inventory item on a slot (as dragging it there: potions are drunk, weapons / shields swapped in)
// power: the item's active property to use (a ring's spell), -1 = the item's own use (equip, drink ...)
bool QB_SetItem(int bank, int slot, uint32_t itemId, int power = -1);
// item slots: the item's icon (two for a weapon pair) with its stack count; false if the slot holds no item
bool QB_DrawItem(int bank, int slot, float x, float y, float size, float alpha, bool round = false);
void QB_Edit(int bank, int slot);
// modes (stances, detect, stealth ...) on quick slots: 0 not a mode, 1 off, 2 on, 3 switching (pressed,
// the game changes it at the next combat round)
int QB_ModeState(int bank, int slot);
void QB_NoteUsed(int bank, int slot);                  // a slot was activated (starts "switching")                     // open the game's "set button" radial menu
// pad binding that triggers this slot in gameplay (e.g. "LT + X")
void QB_Binding(int slot, int& modifier, int& button); // modifier: 0 none, 1 LT, 2 RT, 3 LT+RT; button: PadGlyph
// what a quick slot does on a tap and on a hold, chosen per slot in the hub and kept per character
// (NWNPad-quickslots.ini): default, at the target, on yourself, on a companion (when the slot's thing allows it)
enum SlotAct { SA_DEFAULT, SA_TARGET, SA_SELF, SA_COMPANION, SA_COUNT };
int QB_Act(int bank, int slot, bool hold);
void QB_CycleAct(int bank, int slot, bool hold);
const char* QB_ActName(int act);
uint32_t QB_ActColor(int act);                         // 0xRRGGBB; 0 for default (no colour)
