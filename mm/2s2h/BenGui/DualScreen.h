#pragma once
#ifdef __ANDROID__
#ifdef __cplusplus
extern "C" {
#endif
struct PlayState;
void DualScreen_Draw(struct PlayState* play);
void DualScreen_DrawClock(struct PlayState* play);
void DualScreen_Update(struct PlayState* play);
int DualScreen_Paused(void);
int DualScreen_HudTarget(void);
void DualScreen_DrawHud(struct PlayState* play);
void DualScreen_Publish(void);
void DualScreen_PreparePass(int finalPass);
void DualScreen_ResetSession(void);
int DualScreen_HideTop(void);
int DualScreen_BlockInput(int neutral);
void DualScreen_ResetView(struct PlayState* play);
#ifdef __cplusplus
}
void DrawDualScreenOptions();
#endif
#endif
