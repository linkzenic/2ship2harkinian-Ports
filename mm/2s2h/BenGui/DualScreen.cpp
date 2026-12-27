#include "DualScreen.h"
#include "DashboardRenderer.h"
#ifdef __ANDROID__
#include "2s2h/BenPort.h"
#include "ship/Context.h"
#include "ship/window/gui/Gui.h"
#include "ship/window/gui/GuiWindow.h"
#include "fast/Fast3dWindow.h"
#include "fast/interpreter.h"
#include "fast/resource/type/Texture.h"
#include "ship/resource/ResourceManager.h"
#include "fast/backends/gfx_rendering_api.h"
#include "libultraship/bridge/consolevariablebridge.h"
#include <imgui.h>
#include <jni.h>
#include <android/log.h>
#include <sys/system_properties.h>
#include <array>
#include <vector>
#include <atomic>
#include <mutex>
#include <chrono>
#include <tuple>
#include <optional>
#include <algorithm>
extern "C" {
#include "global.h"
#include "message_data_static.h"
extern u16 sBombersNotebookTextIds[];
#include "z64ocarina.h"
#include "z64bombers_notebook.h"
Gfx* BombersNotebook_DrawDashboard(BombersNotebook*, Gfx*);
int BombersNotebook_NavigateDashboard(BombersNotebook*, int, int);
#include "interface/parameter_static/parameter_static.h"
#include "interface/icon_item_dungeon_static/icon_item_dungeon_static.h"
#include "archives/icon_item_static/icon_item_static_yar.h"
#include "archives/icon_item_24_static/icon_item_24_static_yar.h"
void Interface_DrawClock(PlayState*);
void DualScreen_TargetRects(s32* rects);
extern TexturePtr sItemPageBgTextures[], sMaskPageBgTextures[], sQuestPageBgTextures[];
extern TexturePtr sMapPageBgTextures[], sDungeonTitleTextures[];
extern s16 sQuestVtxRectLeft[], sQuestVtxRectTop[];
extern u16 sMasksGivenOnMoonBits[];
int MapDisp_DashboardFloors(PlayState*, int*);
int MapDisp_DashboardDraw(PlayState*, int);
TexturePtr MapDisp_GetDungeonMapFloorTexture(s32 floorNumber);
}
#include "2s2h/GameInteractor/GameInteractor.h"
#include "HudEditor.h"

extern bool IsBombArrowButton(s32 slot, bool isDpad);
extern void SetBombArrowButton(s32 slot, bool state, bool isDpad);

namespace Fast {
void SetAlphaCaptureTarget(int slot, int id);
bool QueueDashboard(GfxRenderingAPI*, DashboardRenderer::Frame&);
void SetDashboardTarget(GfxRenderingAPI*, int, int);
}
namespace {
constexpr int Width = 320, Height = 240;
constexpr int Scale = DashboardRenderer::Scale;
std::atomic<bool> enabled{false}, surface{false};
std::atomic<bool> focusRequested{false}, focused{false};
std::atomic<int> page{0}, floorRequest{-1};
std::atomic<int> dollYaw{0};
std::atomic<unsigned> portraitGeneration{0};
std::atomic<bool> controller{false}, drain{false}, ready{false};
std::mutex lock;
struct Assignment { int slot = -1, target = -1, scene = -1, item = -1; };
Assignment request;
// The navigation view only needs the learned slots; native rendering reads the live ocarina table.
constexpr int QuestFlags = 98, HeartPieces = 99, Songs = 100;
std::atomic<int> songCursor{-1};
constexpr int InDungeon=114, SmallKeys=115, Fairies=116;
std::array<jint, Fairies+1> inventory{};
BombersNotebook dashboardBook{};
// The eight notebook rows normally have the opaque arena to themselves.
static Gfx bookLists[2][8192];
static unsigned bookBufferIndex;
int bookX=-1, bookY=-1, bookFramebuffer=-1;
int framebuffer = -1, mapFramebuffer = -1, dollFramebuffer = -1, clockFramebuffer = -1, sequence = 0;
// Reserve one command before each secondary-only range. Earlier interpolation
// passes branch over the range, leaving the mirrored clock call on the main display intact.
struct CaptureRange { Gfx* first = nullptr; Gfx* end = nullptr; };
CaptureRange dashboardRange, clockRange;
bool clockCaptured = false, pending = false, hudTarget = false;
int capturedPage = 0, renderedPage = 0;
bool drawMap = false, drawDoll = false, dungeonMap = false;

auto Interpreter() {
    auto window = std::dynamic_pointer_cast<Fast::Fast3dWindow>(Ship::Context::GetRawInstance()->GetWindow());
    return window ? window->GetInterpreterWeak().lock() : nullptr;
}
}


// Read the same descriptions as the pause Notebook without opening a dialogue
// or changing the message state of the running game.
static int descriptionSlot=-1;
static std::string description;
static void NotebookDescription(PlayState* play,int id) {
    if (descriptionSlot==id) return;
    descriptionSlot=id;
    description.clear();
    if (id<0 || id>=BOMBERS_NOTEBOOK_EVENT_MAX || !play->msgCtx.messageTableNES) return;
    const u16 textId=sBombersNotebookTextIds[id];
    auto* message=play->msgCtx.messageTableNES;
    while (message->textId!=0xffff && message->textId!=textId) ++message;
    if (message->textId==0xffff || !message->segment || message->msgSize<=11) return;
    // Skip the MM textbox header, colors and timing codes. Android wraps the
    // text to the pane width rather than the original dialogue line length.
    const auto* data=reinterpret_cast<const uint8_t*>(message->segment);
    for (size_t i=11;i<message->msgSize;++i) {
        uint8_t ch=data[i];
        if (ch==0xbf) break;
        if (ch==0x10 || ch==0x11 || ch==0x12 || ch==0x20) {
            if (!description.empty() && description.back()!=' ') description+=' ';
        } else if (ch==0x16) {
            static constexpr char alphabet[]="0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz -.";
            for (auto code:gSaveContext.save.saveInfo.playerData.playerName)
                if (code<sizeof(alphabet)-1) description+=alphabet[code];
            while (!description.empty() && description.back()==' ') description.pop_back();
        } else if (ch==0x14) ++i;
        else if (ch==0x1b || ch==0x1c || ch==0x1d || ch==0x1e || ch==0x1f) i+=2;
        else if (ch>0x20 && ch<0x7f) description+=static_cast<char>(ch);
    }
}

extern "C" void DualScreen_Update(PlayState* play) {
    enabled = CVarGetInteger("gSettings.DualScreen.Enabled", 0) != 0;
    if (!surface || !enabled) { focused = false; focusRequested = false; ready = false; return; }
    bool safe = GET_PLAYER(play) && !IS_PAUSED(&play->pauseCtx) && !Play_InCsMode(play) &&
                play->transitionTrigger == TRANS_TRIGGER_OFF && play->transitionMode == TRANS_MODE_OFF &&
                play->msgCtx.msgLength == 0 && !GET_PLAYER(play)->actor.parent &&
                !Ship::Context::GetRawInstance()->GetWindow()->GetGui()->GetMenuOrMenubarVisible();
    if (!safe) { focusRequested = false; if (controller.exchange(false)) drain = true; }
    std::lock_guard guard(lock);
    // Focus authorizes assignments. Only controller navigation needs to suspend gameplay.
    focused = safe && focusRequested && inventory[97] == page.load();
    if (inventory[0] != play->sceneId) { floorRequest = -1; request = {}; }
    inventory[83] = safe;
    inventory[84] = CVarGetInteger("gSettings.DualScreen.ControllerShortcut", 0);
    inventory[85] = CVarGetInteger("gSettings.DualScreen.LiveMap", 1);
    int currentFloor = MapDisp_DashboardFloors(play, &inventory[88]);
    if (currentFloor != inventory[86] || floorRequest == currentFloor) floorRequest = -1;
    inventory[86] = currentFloor;
    inventory[87] = floorRequest;
    const int di=gSaveContext.dungeonSceneSharedIndex;
    inventory[InDungeon]=Map_IsInDungeonOrBossScene(play) && di>=0 && di<=DUNGEON_SCENE_INDEX_STONE_TOWER_TEMPLE_INVERTED;
    inventory[SmallKeys]=inventory[InDungeon] ? std::max<int>(0,DUNGEON_KEY_COUNT(di)) : 0;
    inventory[Fairies]=inventory[InDungeon] ? gSaveContext.save.saveInfo.inventory.strayFairies[di] : 0;
    inventory[94] = focused && controller;
    inventory[0] = play->sceneId;
    inventory[1] = ControllerHud_DpadEquipsEnabled() ? 7 : 3;
    for (int i = 0; i < 48; ++i) inventory[i+2] = gSaveContext.save.saveInfo.inventory.items[i];
    for (int i = 0; i < 24; ++i) {
        const auto bit = sMasksGivenOnMoonBits[i];
        if (gSaveContext.masksGivenOnMoon[bit >> 8] & (bit & 255)) inventory[26+i] = ITEM_NONE;
    }
    inventory[50] = gSaveContext.save.saveInfo.playerData.health;
    inventory[51] = gSaveContext.save.saveInfo.playerData.healthCapacity;
    inventory[52] = gSaveContext.save.saveInfo.playerData.rupees;
    inventory[53] = gSaveContext.save.saveInfo.playerData.isMagicAcquired;
    if (page == 4 && safe && CHECK_QUEST_ITEM(QUEST_BOMBERS_NOTEBOOK)) {
        inventory[112]=BombersNotebook_NavigateDashboard(&dashboardBook,bookX,bookY);
        inventory[113]=dashboardBook.cursorPage;
        NotebookDescription(play,inventory[112]);
    } else inventory[112]=-1;
    bookX=bookY=-1;
    if (page == 3 || page == 4) {
        inventory[QuestFlags] = GET_SAVE_INVENTORY_QUEST_ITEMS;
        inventory[HeartPieces] = (GET_SAVE_INVENTORY_QUEST_ITEMS >> QUEST_HEART_PIECE_COUNT) & 15;
        for (int i=0; i<12; ++i) {
            bool intro = i == OCARINA_SONG_GORON_LULLABY && !CHECK_QUEST_ITEM(QUEST_SONG_LULLABY) &&
                         CHECK_QUEST_ITEM(QUEST_SONG_LULLABY_INTRO);
            inventory[Songs+i] = intro ? OCARINA_SONG_GORON_LULLABY_INTRO :
                                 CHECK_QUEST_ITEM(QUEST_SONG_SONATA+i) ? i : -1;
        }
    }
    auto r = request;
    request = {};
    if (r.slot >= 0) inventory[54] = -1;
    if (!enabled || !surface || r.slot < 0 || r.slot >= 48 || r.target < 0 || r.target >= inventory[1] ||
        inventory[97] != (r.slot < 24 ? 1 : 2) || r.scene != play->sceneId || r.item != inventory[r.slot+2] || r.item == ITEM_NONE || !safe || !focused ||
        IS_PAUSED(&play->pauseCtx) || Play_InCsMode(play) || play->transitionTrigger != TRANS_TRIGGER_OFF ||
        play->transitionMode != TRANS_MODE_OFF || play->msgCtx.msgLength != 0 ||
        GET_PLAYER(play)->actor.parent || Ship::Context::GetRawInstance()->GetWindow()->GetGui()->GetMenuOrMenubarVisible())
        return;
    ItemId itemId = static_cast<ItemId>(r.item);
    if (r.item >= 114 || GET_PLAYER_FORM >= PLAYER_FORM_MAX || GameInteractor_Should(VB_ITEM_BE_RESTRICTED,
            !gPlayerFormItemRestrictions[GET_PLAYER_FORM][r.item], &itemId)) return;
    if (r.target >= 3) {
        constexpr unsigned buttons[] = { BTN_DRIGHT, BTN_DLEFT, BTN_DDOWN, BTN_DUP };
        if (!(BTN_DPAD_EQUIP & buttons[r.target-3])) return;
    }
    if (r.item == ITEM_ARROW_FIRE || r.item == ITEM_ARROW_ICE || r.item == ITEM_ARROW_LIGHT) {
        if (inventory[SLOT_BOW+2] != ITEM_BOW) return;
        r.item = ITEM_BOW_FIRE + (r.item == ITEM_ARROW_FIRE ? 0 : r.item == ITEM_ARROW_ICE ? 1 : 2);
        r.slot = SLOT_BOW;
    }
    auto item = [](int b) -> u8& {
        if (b < 3) return BUTTON_ITEM_EQUIP(0, b+1);
        return DPAD_BUTTON_ITEM_EQUIP(0, b-3);
    };
    auto slot = [](int b) -> u8& {
        if (b < 3) return C_SLOT_EQUIP(0, b+1);
        return DPAD_SLOT_EQUIP(0, b-3);
    };
    auto refresh = [&](int b) {
        if (item(b) == ITEM_NONE) return;
        if (b < 3) Interface_LoadItemIconImpl(play, b+1);
        else Interface_Dpad_LoadItemIconImpl(play, b-3);
    };
    const int worn = Player_GetCurMaskItemId(play);
    constexpr int forms[] = { ITEM_MASK_FIERCE_DEITY, ITEM_MASK_GORON, ITEM_MASK_ZORA, ITEM_MASK_DEKU, ITEM_NONE };
    const int transformation = forms[GET_PLAYER_FORM];
    auto protectedItem = [&](int id) {
        return id != ITEM_NONE && (id == worn || id == transformation);
    };
    if (protectedItem(item(r.target)) || protectedItem(r.item)) return;
    // The dashboard selects inventory items, not the pause menu's alternate
    // bomb-arrow mode. Move the displaced button's modifier along with its item.
    auto buttonIndex = [](int b) { return b < 3 ? b+1 : b-3; };
    const bool displacedBombArrow = IsBombArrowButton(buttonIndex(r.target), r.target >= 3);
    for (int b = 0; b < inventory[1]; ++b) {
        if (b != r.target && slot(b) == r.slot) {
            item(b) = item(r.target);
            slot(b) = slot(r.target);
            SetBombArrowButton(buttonIndex(b), displacedBombArrow, b >= 3);
            refresh(b);
        }
    }
    item(r.target) = r.item;
    slot(r.target) = r.slot;
    SetBombArrowButton(buttonIndex(r.target), false, r.target >= 3);
    refresh(r.target);
    inventory[54] = 1;
}
extern "C" int DualScreen_Paused() {
    return enabled && surface && focused && controller;
}
extern "C" int DualScreen_HudTarget() { return hudTarget; }

extern "C" int DualScreen_HideTop() {
    return surface && ready && enabled && gPlayState && !IS_PAUSED(&gPlayState->pauseCtx) && !Play_InCsMode(gPlayState) && !CVarGetInteger("gSettings.DualScreen.ShowTopHud", 0);
}
extern "C" int DualScreen_BlockInput(int neutral) {
    if (controller && focusRequested && surface && enabled) return 1;
    if (!drain) return 0;
    if (neutral) drain = false;
    return 1;
}
extern "C" void DualScreen_ResetSession() {
    ++portraitGeneration;
    focused = false;
    focusRequested = false;
    if (controller.exchange(false)) drain = true;
    ready = false;
    floorRequest = -1;
    BombersNotebook_Init(&dashboardBook);
    bookX=bookY=-1;
    page = 0;
    descriptionSlot=-1;
    dollYaw = 0;
    songCursor = -1;
    std::lock_guard guard(lock);
    request = {};
    int session = inventory[95]+1;
    inventory.fill(0);
    inventory[95] = session;
    inventory[97] = -1;
    inventory[0] = -1;
    sequence = 0;
}
extern "C" int Player_DrawDashboardDoll(PlayState*, int);
extern "C" JNIEXPORT void JNICALL Java_com_twoshipfork_mm_DualScreen_rotate(JNIEnv*, jclass, jint delta) {
    dollYaw.fetch_add(delta);
}
// Route the existing clock draw once, including the 3DS enhancement and final hours.
extern "C" void DualScreen_DrawClock(PlayState* play) {
    const bool mirror = !DualScreen_HideTop();
    if ((!pending && mirror) || clockFramebuffer < 0) {
        Interface_DrawClock(play);
        return;
    }
    Gfx* branch;
    OPEN_DISPS(play->state.gfxCtx);
    clockRange.first = OVERLAY_DISP++;
    gSPNoOp(clockRange.first);
    gsSPSetFB(OVERLAY_DISP++, clockFramebuffer);
    branch = OVERLAY_DISP++;
    CLOSE_DISPS(play->state.gfxCtx);
    hudTarget = true;
    DualScreen_ResetView(play);
    // Reuse the emitted commands when mirroring. Calling the clock twice would
    // advance its animation and final-hours state twice in one game frame.
    Interface_DrawClock(play);
    {
        OPEN_DISPS(play->state.gfxCtx);
        gSPEndDisplayList(OVERLAY_DISP++);
        Graph_BranchDlist(branch, OVERLAY_DISP);
        gSPDisplayList(OVERLAY_DISP++, branch + 1);
        gsSPResetFB(OVERLAY_DISP++);
        clockRange.end=OVERLAY_DISP;
        CLOSE_DISPS(play->state.gfxCtx);
    }
    hudTarget = false;
    DualScreen_ResetView(play);
    if (mirror) {
        OPEN_DISPS(play->state.gfxCtx);
        gSPDisplayList(OVERLAY_DISP++, branch + 1);
        CLOSE_DISPS(play->state.gfxCtx);
    }
    clockCaptured = pending;
}

// The native pause menu uses a centered coordinate system. Draw its learned
// notes and ocarina prompts without starting playback or opening the pause overlay.
static void DashboardSongs(PlayState* play) {
    static const u8 colors[][3] = {
        {150,255,100}, {255,80,40}, {100,150,255}, {255,160,0}, {255,100,255}, {255,240,100},
        {255,255,255}, {255,255,255}, {255,255,255}, {255,255,255}, {255,255,255}, {255,255,255}
    };
    static const char* buttons[] = {gOcarinaATex,gOcarinaCDownTex,gOcarinaCRightTex,gOcarinaCLeftTex,gOcarinaCUpTex};
    static const int pitchY[] = {62,56,49,46,41};
    int cursor = songCursor.load();
    if (cursor<0 || cursor>=12 || inventory[Songs+cursor]<0) {
        cursor = -1;
        for (int i=0;i<12;i++) if (inventory[Songs+i]>=0) { cursor=i; break; }
    }
    OPEN_DISPS(play->state.gfxCtx);
    gDPPipeSync(OVERLAY_DISP++);
    gDPSetCombineMode(OVERLAY_DISP++, G_CC_MODULATEIA_PRIM, G_CC_MODULATEIA_PRIM);
    gDPSetEnvColor(OVERLAY_DISP++,0,0,0,255);
    if (inventory[HeartPieces] > 0 && inventory[HeartPieces] < 4) {
        const int x=192+sQuestVtxRectLeft[QUEST_HEART_PIECE], y=162-sQuestVtxRectTop[QUEST_HEART_PIECE];
        gDPSetPrimColor(OVERLAY_DISP++,0,0,255,80,80,255);
        gDPLoadTextureBlock(OVERLAY_DISP++,gItemIcons[0x7A+inventory[HeartPieces]],G_IM_FMT_IA,G_IM_SIZ_8b,48,48,0,
                            G_TX_CLAMP,G_TX_CLAMP,0,0,0,0);
        gSPWideTextureRectangle(OVERLAY_DISP++,x*4,y*4,(x+44)*4,(y+44)*4,G_TX_RENDERTILE,
                                0,0,(48<<10)/44,(48<<10)/44);
        gDPPipeSync(OVERLAY_DISP++);
    }
    gDPLoadTextureBlock(OVERLAY_DISP++,gItemIconSongNoteTex,G_IM_FMT_IA,G_IM_SIZ_8b,16,24,0,
                        G_TX_CLAMP,G_TX_CLAMP,0,0,0,0);
    for (int i=0;i<12;i++) {
        if (inventory[Songs+i]<0) continue;
        int slot=QUEST_SONG_SONATA+i, margin=cursor==i?0:2;
        int x=190+sQuestVtxRectLeft[slot]+margin, y=160-sQuestVtxRectTop[slot]+margin;
        int w=16-2*margin, h=24-2*margin;
        gDPPipeSync(OVERLAY_DISP++);
        gDPSetPrimColor(OVERLAY_DISP++,0,0,colors[i][0],colors[i][1],colors[i][2],255);
        gSPWideTextureRectangle(OVERLAY_DISP++,x*4,y*4,(x+w)*4,(y+h)*4,G_TX_RENDERTILE,0,0,(16<<10)/w,(24<<10)/h);
    }
    if (cursor>=0) {
        const auto& song = gOcarinaSongButtons[inventory[Songs+cursor]];
        for (int i=0;i<std::min<int>(8,song.numButtons);++i) {
            const int button=song.buttonIndex[i];
            if (button<0 || button>=5) continue;
            int x=92+i*12, y=160+pitchY[button];
            gDPPipeSync(OVERLAY_DISP++);
            if (button==OCARINA_BTN_A) {
                gDPSetPrimColor(OVERLAY_DISP++,0,0,80,150,255,200);
            } else {
                gDPSetPrimColor(OVERLAY_DISP++,0,0,255,255,50,200);
            }
            gDPLoadTextureBlock(OVERLAY_DISP++,buttons[button],G_IM_FMT_IA,G_IM_SIZ_8b,16,16,0,
                                G_TX_CLAMP,G_TX_CLAMP,0,0,0,0);
            gSPWideTextureRectangle(OVERLAY_DISP++,x*4,y*4,(x+12)*4,(y+12)*4,G_TX_RENDERTILE,
                                    0,0,(16<<10)/12,(16<<10)/12);
        }
    }
    CLOSE_DISPS(play->state.gfxCtx);
}

extern "C" void DualScreen_Draw(PlayState* play) {
    clockCaptured = false;
    pending = false;
    enabled = CVarGetInteger("gSettings.DualScreen.Enabled", 0) != 0;
    if (!enabled || !surface || IS_PAUSED(&play->pauseCtx) || Play_InCsMode(play)) return;
    static auto nextCapture = std::chrono::steady_clock::time_point{};
    static int capturedYaw;
    const int yaw = (s16)dollYaw.load();
    const auto now = std::chrono::steady_clock::now();
    if (now < nextCapture && page == capturedPage && ready && !(page == 0 && yaw != capturedYaw)) return;
    capturedYaw = yaw;
    nextCapture = now + std::chrono::milliseconds(66);
    auto renderer = Interpreter();
    if (!renderer) return;
    if (framebuffer < 0) {
        framebuffer = renderer->CreateFixedScaledFrameBuffer(Width*Scale, Height*Scale, Width, Height);
        mapFramebuffer = renderer->CreateFixedScaledFrameBuffer(Width*2, Height*2, Width, Height);
        clockFramebuffer = renderer->CreateFixedScaledFrameBuffer(Width*2, Height*2, Width, Height);
        dollFramebuffer = renderer->CreateFixedScaledFrameBuffer(Width*2, Height*2, Width, Height);
        auto api = renderer->GetCurrentRenderingAPI();
        const int targets[] = { mapFramebuffer, clockFramebuffer, dollFramebuffer };
        for (int i = 0; i < 3; ++i) {
            if (std::string_view(api->GetName()) == "Vulkan") Fast::SetDashboardTarget(api, i, targets[i]);
            else Fast::SetAlphaCaptureTarget(i, targets[i]);
        }
    }
    hudTarget = true;
    const int selected = page.load();
    renderedPage = selected;
    capturedPage = selected;
    drawMap = selected == 0 && CVarGetInteger("gSettings.DualScreen.LiveMap", 1);
    dungeonMap = selected == 0 && inventory[InDungeon];
    drawDoll = selected == 0 && !dungeonMap && GET_PLAYER(play) && inventory[83];
    {
        OPEN_DISPS(play->state.gfxCtx);
        dashboardRange.first=OVERLAY_DISP++;
        gSPNoOp(dashboardRange.first);
        CLOSE_DISPS(play->state.gfxCtx);
    }
    if (drawMap) {
        OPEN_DISPS(play->state.gfxCtx);
        gsSPSetFB(OVERLAY_DISP++, mapFramebuffer);
        gSPViewport(OVERLAY_DISP++, &play->interfaceCtx.view.vp);
        gDPSetScissor(OVERLAY_DISP++, G_SC_NON_INTERLACE, 0, 0, Width, Height);
        gDPPipeSync(OVERLAY_DISP++);
        Gfx_SetupDL39_Overlay(play->state.gfxCtx);
        CLOSE_DISPS(play->state.gfxCtx);
        if (!MapDisp_DashboardDraw(play, floorRequest)) Map_DrawMinimap(play);
    }
    if (drawDoll) {
        Player* p = GET_PLAYER(play);
        const auto key = std::make_tuple(portraitGeneration.load(), play->sceneId, p->skelAnime.skeleton,
            p->transformation, GET_CUR_EQUIP_VALUE(EQUIP_TYPE_SWORD), GET_CUR_EQUIP_VALUE(EQUIP_TYPE_SHIELD),
            Ship::Context::GetRawInstance()->GetResourceManager()->IsAltAssetsEnabled(), yaw);
        static std::optional<std::decay_t<decltype(key)>> cached;
        if (!cached || *cached != key) {
            OPEN_DISPS(play->state.gfxCtx);
            gsSPSetFB(OVERLAY_DISP++, dollFramebuffer);
            CLOSE_DISPS(play->state.gfxCtx);
            if (Player_DrawDashboardDoll(play, yaw)) {
                cached = key;
                char trace[PROP_VALUE_MAX] = {};
                if (__system_property_get("log.tag.2ShipPortrait", trace) && trace[0] == 'D') {
                    __android_log_print(ANDROID_LOG_DEBUG, "2ShipPortrait", "Rendered form %d, yaw %d",
                                        p->transformation, yaw);
                }
            } else {
                cached.reset();
                drawDoll = false;
            }
        }
    }
    OPEN_DISPS(play->state.gfxCtx);
    gsSPSetFB(OVERLAY_DISP++, framebuffer);
    gSPViewport(OVERLAY_DISP++, &play->interfaceCtx.view.vp);
    gDPSetScissor(OVERLAY_DISP++, G_SC_NON_INTERLACE, 0, 0, Width, Height);
    gDPPipeSync(OVERLAY_DISP++);
    gDPSetCycleType(OVERLAY_DISP++, G_CYC_FILL);
    gDPSetFillColor(OVERLAY_DISP++, 0x10851085);
    gDPFillRectangle(OVERLAY_DISP++, 0, 0, Width-1, Height-1);
    gDPPipeSync(OVERLAY_DISP++);
    Gfx_SetupDL39_Overlay(play->state.gfxCtx);
    CLOSE_DISPS(play->state.gfxCtx);

    DualScreen_DrawHud(play);
    if (selected == 4 && CHECK_QUEST_ITEM(QUEST_BOMBERS_NOTEBOOK)) {
        if (bookFramebuffer < 0)
            bookFramebuffer=renderer->CreateFixedScaledFrameBuffer(Width*Scale,Height*Scale,640,480);
        OPEN_DISPS(play->state.gfxCtx);
        gsSPSetFB(OVERLAY_DISP++,bookFramebuffer);
        gDPSetScissor(OVERLAY_DISP++,G_SC_NON_INTERLACE,0,0,640,480);
        Gfx* list=bookLists[bookBufferIndex++ & 1];
        Gfx* end=BombersNotebook_DrawDashboard(&dashboardBook,list);
        gSPEndDisplayList(end++);
        gSPDisplayList(OVERLAY_DISP++,list);
        CLOSE_DISPS(play->state.gfxCtx);
    }
    if (selected == 3) DashboardSongs(play);
    DualScreen_ResetView(play);
    {
        std::lock_guard guard(lock);
        DualScreen_TargetRects(inventory.data()+55);
        inventory[96] = ControllerHud_GetStyle();
    }
    {
        OPEN_DISPS(play->state.gfxCtx);
        gDPSetCombineMode(OVERLAY_DISP++, G_CC_MODULATEIA_PRIM, G_CC_MODULATEIA_PRIM);
        gDPSetPrimColor(OVERLAY_DISP++, 0, 0, 255, 255, 255, 255);
        const int sword = GET_CUR_EQUIP_VALUE(EQUIP_TYPE_SWORD);
        const int shield = GET_CUR_EQUIP_VALUE(EQUIP_TYPE_SHIELD);
        const int quiver = GET_CUR_UPG_VALUE(UPG_QUIVER), bag = GET_CUR_UPG_VALUE(UPG_BOMB_BAG);
        if (dungeonMap) {
            const int temple=std::min<int>(3,gSaveContext.dungeonSceneSharedIndex);
            OVERLAY_DISP=Gfx_DrawTexRectIA8(OVERLAY_DISP,sDungeonTitleTextures[temple],128,16,
                                           184,108,106,13,128*1024/106,16*1024/13);
            if (drawMap && inventory[86]>=0) {
                const int current=inventory[86], selectedFloor=inventory[87];
                const int boss=CHECK_DUNGEON_ITEM(DUNGEON_COMPASS,gSaveContext.dungeonSceneSharedIndex)
                    ? MapDisp_GetBossRoomStorey() : -1;
                int entries=0;
                for(int i=0;i<5;++i) entries+=inventory[88+i]!=0;
                int index=0;
                // Match the touch cells in DualScreen.java; leave gutters for both markers.
                for(int i=4;i>=0;--i) {
                    int label=inventory[88+i];
                    if(!label) continue;
                    int cx=30+(entries<=3?94:74+40*(index/3)), y=106+17*(index%3);
                    ++index;
                    bool lit=i==selectedFloor || (selectedFloor<0 && i==current);
                    gDPPipeSync(OVERLAY_DISP++);
                    gDPSetPrimColor(OVERLAY_DISP++,0,0,lit?150:255,lit?150:255,lit?255:200,255);
                    OVERLAY_DISP=Gfx_DrawTexRectIA8(OVERLAY_DISP,
                        MapDisp_GetDungeonMapFloorTexture(label>0?label-1:label),24,16,
                        cx-11,y,22,15,24*1024/22,16*1024/15);
                    gDPPipeSync(OVERLAY_DISP++);
                    gDPSetPrimColor(OVERLAY_DISP++,0,0,255,255,255,255);
                    int sz=entries<=3?14:9, my=y+(15-sz)/2;
                    auto marker=[&](const char* texture,int x) {
                        gDPPipeSync(OVERLAY_DISP++);
                        gDPLoadTextureBlock(OVERLAY_DISP++,texture,G_IM_FMT_RGBA,G_IM_SIZ_16b,16,16,
                                            0,G_TX_CLAMP,G_TX_CLAMP,0,0,0,0);
                        gSPWideTextureRectangle(OVERLAY_DISP++,x*4,my*4,(x+sz)*4,(my+sz)*4,
                                                G_TX_RENDERTILE,0,0,16*1024/sz,16*1024/sz);
                    };
                    if(i==current) marker(gQuestIconLinkHumanFaceTex,cx-11-sz);
                    if(i==boss) marker(gDungeonMapSkullTex,cx+11);
                }
            }
            static const char* const fairyIcons[]={gStrayFairyWoodfallIconTex,gStrayFairySnowheadIconTex,
                                                  gStrayFairyGreatBayIconTex,gStrayFairyStoneTowerIconTex};
            gDPPipeSync(OVERLAY_DISP++);
            gDPLoadTextureBlock(OVERLAY_DISP++,fairyIcons[temple],G_IM_FMT_RGBA,G_IM_SIZ_32b,32,24,
                                0,G_TX_CLAMP,G_TX_CLAMP,0,0,0,0);
            gSPWideTextureRectangle(OVERLAY_DISP++,94*4,184*4,118*4,202*4,G_TX_RENDERTILE,
                                    0,0,32*1024/24,24*1024/18);
        }
        for (int i = 0; selected != 4 && i < ((selected == 0 || selected == 3) ? 5 : 24); ++i) {
            int item = selected == 0 ? (i == 0 ? (sword > 0 && sword < EQUIP_VALUE_SWORD_DIETY ? ITEM_SWORD_KOKIRI + sword - 1 : ITEM_NONE)
                                               : (shield > 0 && shield < EQUIP_VALUE_SHIELD_MAX ? ITEM_SHIELD_HERO + shield - 1 : ITEM_NONE))
                                     : inventory[2 + i + (selected == 2 ? 24 : 0)];
            // Match the native 6x4 grid: 32-unit cells, two units of inset per edge.
            int x = 66 + i % 6 * 32, y = 104 + i / 6 * 32;
            int size = selected == 0 ? 22 : 28;
            if (selected == 0) {
                x = 63;
                y = 109 + i*23;
                if (i == 2) item = quiver && quiver <= 3 ? ITEM_QUIVER_30 + quiver - 1 : ITEM_NONE;
                if (i == 3) item = bag && bag <= 3 ? ITEM_BOMB_BAG_20 + bag - 1 : ITEM_NONE;
                if (i == 4) item = ITEM_WALLET_DEFAULT + std::min<int>(2,GET_CUR_UPG_VALUE(UPG_WALLET));
            } else if (selected == 3) {
                // Use the actual quest icons; the last slot is the Bombers' Notebook.
                item = i < 4 ? (CHECK_QUEST_ITEM(QUEST_REMAINS_ODOLWA+i) ? ITEM_REMAINS_ODOLWA+i : ITEM_NONE)
                             : (CHECK_QUEST_ITEM(QUEST_BOMBERS_NOTEBOOK) ? ITEM_BOMBERS_NOTEBOOK : ITEM_NONE);
                int slot = i < 4 ? i : QUEST_BOMBERS_NOTEBOOK;
                size = i < 4 ? 32 : 28;
                x = 160+sQuestVtxRectLeft[slot]+(i<4?0:2);
                y = 160-sQuestVtxRectTop[slot]+(i<4?0:2);
            }
            const void* icon=nullptr;
            int texSize=32;
            if (dungeonMap) {
                // Native pause-page artwork is 24x24, not the normal inventory atlas.
                static const char* const icons[]={gQuestIconBossKeyTex,gQuestIconCompassTex,gQuestIconDungeonMapTex,gQuestIconSmallKeyTex};
                if (i>=4 || (i<3 && !CHECK_DUNGEON_ITEM(i,gSaveContext.dungeonSceneSharedIndex))) continue;
                icon=icons[i]; texSize=24; size=17;
                x=i==3 ? 67 : 56+i*28; y=i==3 ? 160 : 204;
            } else {
                if (item < 0 || item >= 131 || !gItemIcons[item]) continue;
                icon=gItemIcons[item];
            }
            gDPPipeSync(OVERLAY_DISP++);
            x += 30;
            gDPLoadTextureBlock(OVERLAY_DISP++, icon, G_IM_FMT_RGBA, G_IM_SIZ_32b, texSize, texSize,
                                0, G_TX_CLAMP, G_TX_CLAMP, 0, 0, 0, 0);
            gSPWideTextureRectangle(OVERLAY_DISP++, x*4, y*4, (x+size)*4, (y+size)*4, G_TX_RENDERTILE,
                                    0, 0, (texSize<<10)/size, (texSize<<10)/size);
        }
        CLOSE_DISPS(play->state.gfxCtx);
    }
    {
        OPEN_DISPS(play->state.gfxCtx);
        gsSPResetFB(OVERLAY_DISP++);
        dashboardRange.end=OVERLAY_DISP;
        CLOSE_DISPS(play->state.gfxCtx);
    }
    hudTarget = false;
    DualScreen_ResetView(play);
    pending = true;
}

// Decode the pause frame outside the pause overlay's display lists. HD packs can
// retain the IA8 texture ID while supplying raw RGBA pixels at a larger size.
static const uint16_t* DashboardPaper(int selected, int& key) {
    constexpr int width = 240 * Scale, height = 160 * Scale;
    static std::array<uint16_t, width * height> sheet{};
    static int last = -1;
    key = selected + (Ship::Context::GetRawInstance()->GetResourceManager()->IsAltAssetsEnabled() ? 4 : 0);
    if(dungeonMap) key+=8;
    if (key != last) {
        auto* tiles = dungeonMap ? sMapPageBgTextures : selected == 3 ? sQuestPageBgTextures :
                      selected == 2 ? sMaskPageBgTextures : sItemPageBgTextures;
        auto manager = Ship::Context::GetRawInstance()->GetResourceManager();
        sheet.fill(0x0001);
        for (int i = 0; i < 15; ++i) {
            if (!tiles[i]) continue;
            const char* path = static_cast<const char*>(tiles[i]);
            if (std::string_view(path).starts_with("__OTR__")) path += 7;
            std::shared_ptr<Fast::Texture> tex;
            bool rgba = false;
            for (bool exact : {false, true}) {
                tex = std::dynamic_pointer_cast<Fast::Texture>(manager->LoadResource(std::string(path), exact));
                if (!tex || !tex->ImageData || !tex->Width || !tex->Height) continue;
                size_t count = size_t(tex->Width) * tex->Height;
                rgba = tex->Type == Fast::TextureType::RGBA32bpp ||
                       (tex->Flags & (TEX_FLAG_LOAD_AS_RAW | TEX_FLAG_LOAD_AS_IMG));
                if (rgba ? tex->ImageDataSize == count * 4 :
                           tex->Type == Fast::TextureType::GrayscaleAlpha8bpp && tex->ImageDataSize == count) break;
                tex.reset();
            }
            if (!tex || !tex->ImageData || !tex->Width || !tex->Height) continue;
            constexpr int tw = 80 * Scale, th = 32 * Scale;
            for (int y = 0; y < th; ++y) for (int x = 0; x < tw; ++x) {
                int px = i/5*tw+x, py = i%5*th+y;
                size_t index = ((2*y+1)*tex->Height/(2*th))*tex->Width + (2*x+1)*tex->Width/(2*tw);
                const auto* src = tex->ImageData + index*(rgba ? 4 : 1);
                int alpha = rgba ? src[3] : (src[0]&15)*17;
                auto channel = [&](int c, int tint, int bg) {
                    int value = (rgba ? src[c] : (src[0] >> 4)*17)*tint/255;
                    return (value*alpha + bg*(255-alpha))/255 >> 3;
                };
                sheet[py*width+px] = (channel(0,235,61)<<11) | (channel(1,210,53)<<6) |
                                     (channel(2,154,35)<<1) | 1;
            }
        }
        if (selected == 0 && !dungeonMap) {
            // Reuse the Items rail at native width, extending only its middle so
            // both end caps stay intact. Sample the empty interior before clearing it.
            constexpr int railWidth = 20*Scale, railHeight = 86*Scale;
            std::vector<uint16_t> rail(railWidth*railHeight);
            for (int y=0; y<railHeight; ++y)
                std::copy_n(sheet.data()+(25*Scale+y)*width+190*Scale,railWidth,rail.data()+y*railWidth);
            const auto background = sheet[80*Scale*width+120*Scale];
            for (int y=20*Scale; y<148*Scale; ++y) {
                auto* row = sheet.data()+y*width;
                std::fill(row+12*Scale,row+228*Scale,background);
                if (!dungeonMap) {
                    constexpr int top = 28*Scale, heightPx = 116*Scale;
                    const int dy = y-top;
                    if (dy<0 || dy>=heightPx) continue;
                    const int cap = 10*Scale;
                    const int sy = dy<cap ? dy : dy>=heightPx-cap ? railHeight-(heightPx-dy) :
                                   cap+(dy-cap)*(railHeight-2*cap)/(heightPx-2*cap);
                    std::copy_n(rail.data()+sy*railWidth,railWidth,row+24*Scale);
                }
            }
            // The title spans three archive sections. Mirror an unlettered stretch
            // of the top rail across the opening rather than masking the middle tile.
            for (int y=0; y<20*Scale; ++y) {
                auto* row=sheet.data()+y*width;
                for (int x=52*Scale; x<188*Scale; ++x) {
                    int phase=(x-52*Scale)%(48*Scale);
                    row[x]=row[28*Scale+(phase<24*Scale ? 24*Scale-1-phase : phase-24*Scale)];
                }
            }
        }
        last = key;
    }
    return sheet.data();
}

extern "C" void DualScreen_PreparePass(int finalPass) {
    for (auto* range : { &dashboardRange, &clockRange }) {
        if (!range->first || !range->end) continue;
        if (finalPass && pending) {
            gSPNoOp(range->first);
        } else {
            gSPBranchList(range->first,range->end);
        }
        if (finalPass) *range={};
    }
}

extern "C" void DualScreen_Publish() {
    if (!enabled || !surface) {
        DashboardRenderer::Reset();
        return;
    }
    if (!pending) return;
    pending=false;
    auto renderer=Interpreter();
    if (!renderer) return;
    auto api=renderer->GetCurrentRenderingAPI();
    DashboardRenderer::Frame frame{};
    const bool vk = std::string_view(api->GetName()) == "Vulkan";
    auto texture=[&](int id) { if (vk) return static_cast<unsigned>(id); return static_cast<unsigned>(reinterpret_cast<uintptr_t>(api->GetFramebufferTextureId(id))); };
    frame.page=renderedPage;
    frame.dungeon=dungeonMap;
    if (renderedPage==4 && bookFramebuffer>=0) {
        frame.textures[DashboardRenderer::Frame::Book]=texture(bookFramebuffer);
    } else {
        frame.textures[DashboardRenderer::Frame::Hud]=texture(framebuffer);
        if (drawMap) frame.textures[DashboardRenderer::Frame::Map]=texture(mapFramebuffer);
        if (drawDoll) frame.textures[DashboardRenderer::Frame::Doll]=texture(dollFramebuffer);
        if (clockCaptured) frame.textures[DashboardRenderer::Frame::Clock]=texture(clockFramebuffer);
        frame.paper=DashboardPaper(renderedPage,frame.paperKey);
    }
    {
        std::lock_guard guard(lock);
        frame.session=inventory[95];
    }
    if (!vk || Fast::QueueDashboard(api, frame)) DashboardRenderer::Submit(frame);
}

extern "C" JNIEXPORT jboolean JNICALL Java_com_twoshipfork_mm_DualScreen_enabled(JNIEnv*, jclass) {
    return enabled.load();
}
extern "C" JNIEXPORT void JNICALL Java_com_twoshipfork_mm_DualScreen_surface(JNIEnv*, jclass, jboolean ready) {
    surface = ready;
    if (!ready) DualScreen_ResetSession();
}
extern "C" JNIEXPORT jboolean JNICALL Java_com_twoshipfork_mm_DualScreen_focused(JNIEnv*, jclass) {
    return focused.load();
}
extern "C" JNIEXPORT void JNICALL Java_com_twoshipfork_mm_DualScreen_focus(JNIEnv*, jclass, jboolean value, jboolean pad) {
    if (controller.exchange(value && pad) && (!value || !pad)) drain = true;
    focusRequested = value;
    if (!value) focused = false;
}
extern "C" JNIEXPORT void JNICALL Java_com_twoshipfork_mm_DualScreen_floor(JNIEnv*, jclass, jint slot) {
    if (slot >= -1 && slot < 6) floorRequest = slot;
}
extern "C" JNIEXPORT void JNICALL Java_com_twoshipfork_mm_DualScreen_state(JNIEnv* env, jclass, jintArray out) {
    std::lock_guard guard(lock);
    if (env->GetArrayLength(out) == inventory.size()) env->SetIntArrayRegion(out, 0, inventory.size(), inventory.data());
}
extern "C" JNIEXPORT void JNICALL Java_com_twoshipfork_mm_DualScreen_assign(JNIEnv*, jclass, jint slot, jint target,
                                                                         jint scene, jint item) {
    std::lock_guard guard(lock);
    request = {slot, target, scene, item};
    inventory[54] = 0;
}
extern "C" JNIEXPORT void JNICALL Java_com_twoshipfork_mm_DualScreen_bookInput(JNIEnv*, jclass, jint x, jint y) {
    std::lock_guard guard(lock);
    if (page==4 && inventory[97]==4 && inventory[83]) { bookX=x; bookY=y; }
}
extern "C" JNIEXPORT void JNICALL Java_com_twoshipfork_mm_DualScreen_songSlot(JNIEnv*, jclass, jint index) {
    if (index >= -1 && index < 12) songCursor = index;
}
extern "C" JNIEXPORT void JNICALL Java_com_twoshipfork_mm_DualScreen_page(JNIEnv*, jclass, jint selected) {
    if (selected >= 0 && selected < 5) page = selected;
}
extern "C" JNIEXPORT jstring JNICALL Java_com_twoshipfork_mm_DualScreen_description(JNIEnv* env,jclass,jint id) {
    std::lock_guard guard(lock);
    return env->NewStringUTF(id>=0 && descriptionSlot==id ? description.c_str() : "");
}
extern "C" JNIEXPORT jint JNICALL Java_com_twoshipfork_mm_DualScreen_frame(JNIEnv*, jclass) {
    int selected, session;
    int result=DashboardRenderer::Latest(selected,session);
    std::lock_guard guard(lock);
    if (!result || session!=inventory[95]) return 0;
    inventory[97]=selected;
    ready=true;
    return result;
}

#include "MobileSettingsFields.h"
std::vector<MobileSettingField> MobileDualScreenFields(){
    std::vector<MobileSettingField> out;
    auto toggle=[&](const char* key,const char* name,const char* help,int fallback,bool master=false){
        MobileSettingField f{name,help,"Display"};
        f.selected=CVarGetInteger(key,fallback)!=0;f.toggle=true;
        f.write=[key,master](int on){
            CVarSetInteger(key,on!=0);
            if(master)enabled=on!=0;
            Ship::Context::GetRawInstance()->GetWindow()->GetGui()->SaveConsoleVariablesNextFrame();
        };
        out.push_back(std::move(f));
    };
    toggle("gSettings.DualScreen.Enabled","Enable Dual Screen","Show the dashboard on a connected secondary display.",0,true);
    toggle("gSettings.DualScreen.ShowTopHud","Show HUD on top screen","Keep the HUD visible on the gameplay screen.",0);
    toggle("gSettings.DualScreen.LiveMap","Show live map","Show the live map on the lower screen.",1);
    toggle("gSettings.DualScreen.ControllerShortcut","Use L3 for lower screen","Press the left stick to navigate the lower screen.",0);
    MobileSettingField nav{"Navigate Lower Screen","Use L/R for tabs, the D-pad to choose, A to assign, and B to return.","Controller"};
    nav.disabled=!surface || !enabled;
    if(nav.disabled)nav.help="Enable Dual Screen with a secondary display connected first.";
    nav.run=[] {if(!surface || !enabled)return;if(auto menu=Ship::Context::GetRawInstance()->GetWindow()->GetGui()->GetMenu())menu->Hide();controller=focusRequested=true;};
    out.push_back(std::move(nav));return out;
}
void DrawDualScreenOptions() {
    bool value = CVarGetInteger("gSettings.DualScreen.Enabled", 0);
    if (ImGui::Checkbox("Enable Dual Screen", &value)) {
        CVarSetInteger("gSettings.DualScreen.Enabled", value);
        enabled = value;
        Ship::Context::GetRawInstance()->GetWindow()->GetGui()->SaveConsoleVariablesNextFrame();
    }
    ImGui::TextWrapped("Show Map, Items, Masks and Quest on a connected secondary display.");
    for (auto [key, label, fallback] : { std::tuple{"gSettings.DualScreen.ShowTopHud", "Show HUD on top screen", 0},
                                         std::tuple{"gSettings.DualScreen.LiveMap", "Show live map", 1},
                                         std::tuple{"gSettings.DualScreen.ControllerShortcut", "Use L3 for lower screen", 0} }) {
        bool checked = CVarGetInteger(key, fallback);
        if (ImGui::Checkbox(label, &checked)) {
            CVarSetInteger(key, checked);
            Ship::Context::GetRawInstance()->GetWindow()->GetGui()->SaveConsoleVariablesNextFrame();
        }
    }
    ImGui::BeginDisabled(!surface || !enabled);
    if (ImGui::Button("Navigate Lower Screen")) {
        if (auto menu = Ship::Context::GetRawInstance()->GetWindow()->GetGui()->GetMenu()) menu->Hide();
        controller = focusRequested = true;
    }
    ImGui::EndDisabled();
    ImGui::TextWrapped("Use L/R to select a tab, D-pad to choose an item, A to assign, and B to return to gameplay.");
}
#endif
