#pragma once
void HUD_InstallHooks();
void HUD_UpdatePanels(bool hudVisible);
void HUD_Draw();
void HUD_Portrait(void* creature, float cx, float cy, float r, float hpRing, bool big);   // portrait in a circle with an HP ring
