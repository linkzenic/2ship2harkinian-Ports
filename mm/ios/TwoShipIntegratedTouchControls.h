#pragma once
#include "TouchHudBindings.h"
#include "2s2h/Enhancements/Camera/TouchFreeLook.h"
#include <CoreGraphics/CoreGraphics.h>
#include <algorithm>

inline bool TwoShipTouchLookMove(CGPoint point, CGPoint& previous, CGSize screen, bool camera) {
    const CGFloat edge = std::max<CGFloat>(1, std::min(screen.width, screen.height));
    const CGPoint delta = CGPointMake(point.x - previous.x, point.y - previous.y);
    previous = point;
    return camera && TouchFreeLook::input.Move(delta.x / edge, delta.y / edge);
}

void TwoShipIntegratedButton(unsigned mask, bool pressed);
void TwoShipIntegratedStick(int x, int y);
void TwoShipIntegratedCamera(int x, int y);
void TwoShipIntegratedReset();
int TwoShipIntegratedState();
void TwoShipIntegratedLayout(const float* anchors, bool active);
void TwoShipIntegratedFooterTop(float y);
int TwoShipIOS_IntegratedTouchStyle();
void TwoShipIOS_ConfigureIntegratedTouch(int style, float scale, float opacity, int left, int right,
                                         int transparent, int cameraMode, TouchHud::Bindings bindings);
void TwoShipIOS_ApplyIntegratedTouch(void* window, int enabled, int menuVisible);
void TwoShipIOS_EditIntegratedTouch();
void TwoShipIOS_RefreshOverlay();
void TwoShipIOS_RequestMenuToggle();
