// NWNPad - party command wheel (left stick click) and the party picker for helpful spells from quick slots
#pragma once
bool Party_Open();
bool Party_Input();      // true while the wheel has the input (also on the opening press)
void Party_Draw();
// choose who the quick slot's spell (spells.2da row, -1 other) goes on: you and your associates, or only them
void Party_PickCast(int bank, int slot, int spell, bool companionsOnly);
