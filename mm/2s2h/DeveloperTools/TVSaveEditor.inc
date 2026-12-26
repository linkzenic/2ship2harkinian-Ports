// Shared game-side operations are defined in SaveEditor.cpp. This file is included
// only on tvOS. Never access a save from UIKit or retain a pointer across frames.
#include "TVSaveEditor.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <type_traits>

namespace TVSave {
bool Loaded() {
    return gPlayState && gSaveContext.fileNum >= 0 && gSaveContext.fileNum < FILE_NUM_MAX &&
           gSaveContext.gameMode == GAMEMODE_NORMAL && GET_PLAYER(gPlayState) && GET_PLAYER(gPlayState)->actor.update &&
           gPlayState->state.running;
}

Session CurrentSession() {
    if (!Loaded())
        return {};
    return { uintptr_t(gPlayState), uintptr_t(GET_PLAYER(gPlayState)), gSaveContext.fileNum, gPlayState->sceneId,
             GET_PLAYER_FORM };
}

std::vector<std::string> Categories() {
    std::vector<std::string> list = { "General",       "Time & Progress", "Items & Masks", "Equipment", "Quest Status",
                                      "Dungeon Items", "Player",          "Advanced" };
    if (Loaded() && IS_RANDO) {
        list.emplace_back("Rando Items");
        list.emplace_back("Rando Checks");
    }
    return list;
}

namespace {
using Choices = std::vector<std::pair<int, std::string>>;
using Write = std::function<void(int)>;
using Rows = std::vector<Field>;
std::string itemName(int id) {
    // Indexed by the game's item IDs; keep unknown IDs legible in raw mode.
    static constexpr const char* names[] = {
        "Ocarina Of Time",
        "Bow",
        "Arrow Fire",
        "Arrow Ice",
        "Arrow Light",
        "Ocarina Fairy",
        "Bomb",
        "Bombchu",
        "Deku Stick",
        "Deku Nut",
        "Magic Beans",
        "Slingshot",
        "Powder Keg",
        "Pictograph Box",
        "Lens Of Truth",
        "Hookshot",
        "Sword Great Fairy",
        "Longshot",
        "Bottle",
        "Potion Red",
        "Potion Green",
        "Potion Blue",
        "Fairy",
        "Deku Princess",
        "Milk Bottle",
        "Milk Half",
        "Fish",
        "Bug",
        "Blue Fire",
        "Poe",
        "Big Poe",
        "Spring Water",
        "Hot Spring Water",
        "Zora Egg",
        "Gold Dust",
        "Mushroom",
        "Seahorse",
        "Chateau",
        "Hylian Loach",
        "Obaba Drink",
        "Moons Tear",
        "Deed Land",
        "Deed Swamp",
        "Deed Mountain",
        "Deed Ocean",
        "Room Key",
        "Letter Mama",
        "Letter To Kafei",
        "Pendant Of Memories",
        "Tingle Map",
        "Mask Deku",
        "Mask Goron",
        "Mask Zora",
        "Mask Fierce Deity",
        "Mask Truth",
        "Mask Kafeis Mask",
        "Mask All Night",
        "Mask Bunny",
        "Mask Keaton",
        "Mask Garo",
        "Mask Romani",
        "Mask Circus Leader",
        "Mask Postman",
        "Mask Couple",
        "Mask Great Fairy",
        "Mask Gibdo",
        "Mask Don Gero",
        "Mask Kamaro",
        "Mask Captain",
        "Mask Stone",
        "Mask Bremen",
        "Mask Blast",
        "Mask Scents",
        "Mask Giant",
        "Bow Fire",
        "Bow Ice",
        "Bow Light",
        "Sword Kokiri",
        "Sword Razor",
        "Sword Gilded",
        "Sword Deity",
        "Shield Hero",
        "Shield Mirror",
        "Quiver 30",
        "Quiver 40",
        "Quiver 50",
        "Bomb Bag 20",
        "Bomb Bag 30",
        "Bomb Bag 40",
        "Wallet Default",
        "Wallet Adult",
        "Wallet Giant",
        "Fishing Rod",
        "Remains Odolwa",
        "Remains Goht",
        "Remains Gyorg",
        "Remains Twinmold",
        "Song Sonata",
        "Song Lullaby",
        "Song Nova",
        "Song Elegy",
        "Song Oath",
        "Song Saria",
        "Song Time",
        "Song Healing",
        "Song Epona",
        "Song Soaring",
        "Song Storms",
        "Song Sun",
        "Bombers Notebook",
        "Skull Token",
        "Heart Container",
        "Heart Piece",
        "71",
        "72",
        "Song Lullaby Intro",
        "Key Boss",
        "Compass",
        "Dungeon Map",
        "Stray Fairies",
        "Key Small",
        "Magic Jar Small",
        "Magic Jar Big",
        "Heart Piece 2",
        "Invalid 1",
        "Invalid 2",
        "Invalid 3",
        "Invalid 4",
        "Invalid 5",
        "Invalid 6",
        "Invalid 7",
        "Recovery Heart",
        "Rupee Green",
        "Rupee Blue",
        "Rupee 10",
        "Rupee Red",
        "Rupee Purple",
        "Rupee Silver",
        "Rupee Huge",
        "Deku Sticks 5",
        "Deku Sticks 10",
        "Deku Nuts 5",
        "Deku Nuts 10",
        "Bombs 5",
        "Bombs 10",
        "Bombs 20",
        "Bombs 30",
        "Arrows 10",
        "Arrows 30",
        "Arrows 40",
        "Arrows 50",
        "Bombchus 20",
        "Bombchus 10",
        "Bombchus 1",
        "Bombchus 5",
        "Deku Stick Upgrade 20",
        "Deku Stick Upgrade 30",
        "Deku Nut Upgrade 30",
        "Deku Nut Upgrade 40",
        "Chateau 2",
        "Milk",
        "Gold Dust 2",
        "Hylian Loach 2",
        "Seahorse Caught",
        "Map Point Great Bay",
        "Map Point Zora Hall",
        "Map Point Romani Ranch",
        "Map Point Deku Palace",
        "Map Point Woodfall",
        "Map Point Clock Town",
        "Map Point Snowhead",
        "Map Point Ikana Graveyard",
        "Map Point Ikana Canyon",
        "Map Point Goron Village",
        "Map Point Stone Tower",
        "Map Point Great Bay Coast",
        "Map Point Southern Swamp",
        "Map Point Mountain Village",
        "Map Point Milk Road",
        "Map Point Zora Cape",
        "Ship",
        nullptr,
        nullptr,
        nullptr,
        "B8",
        "B9",
        "Ba",
        "Bb",
        "Bc",
        "Bd",
        "Be",
        "Bf",
        "C0",
        "C1",
        "C2",
        "C3",
        "C4",
        "C5",
        "C6",
        "C7",
        "C8",
        "C9",
        "Ca",
        "Cb",
        "Cc",
        nullptr,
        nullptr,
        nullptr,
        nullptr,
        nullptr,
        nullptr,
        nullptr,
        nullptr,
        nullptr,
        nullptr,
        nullptr,
        nullptr,
        nullptr,
        nullptr,
        nullptr,
        nullptr,
        nullptr,
        nullptr,
        nullptr,
        nullptr,
        nullptr,
        nullptr,
        nullptr,
        nullptr,
        nullptr,
        nullptr,
        nullptr,
        nullptr,
        nullptr,
        nullptr,
        nullptr,
        nullptr,
        nullptr,
        nullptr,
        nullptr,
        "F0",
        "F1",
        "F2",
        nullptr,
        nullptr,
        nullptr,
        nullptr,
        nullptr,
        nullptr,
        nullptr,
        nullptr,
        nullptr,
        "Fc",
        "Fd",
        "Fe",
    };
    if (id == ITEM_NONE)
        return "None";
    if (id >= 0 && size_t(id) < std::size(names) && names[id])
        return names[id];
    return fmt::format("Item 0x{:02X}", id);
}
std::string slotName(int id) {
    // Indexed by the game's slot IDs; keep unknown IDs legible in raw mode.
    static constexpr const char* names[] = {
        "Ocarina",
        "Bow",
        "Arrow Fire",
        "Arrow Ice",
        "Arrow Light",
        "Trade Deed",
        "Bomb",
        "Bombchu",
        "Deku Stick",
        "Deku Nut",
        "Magic Beans",
        "Trade Key Mama",
        "Powder Keg",
        "Pictograph Box",
        "Lens Of Truth",
        "Hookshot",
        "Sword Great Fairy",
        "Trade Couple",
        "Bottle 1",
        "Bottle 2",
        "Bottle 3",
        "Bottle 4",
        "Bottle 5",
        "Bottle 6",
        "Mask Postman",
        "Mask All Night",
        "Mask Blast",
        "Mask Stone",
        "Mask Great Fairy",
        "Mask Deku",
        "Mask Keaton",
        "Mask Bremen",
        "Mask Bunny",
        "Mask Don Gero",
        "Mask Scents",
        "Mask Goron",
        "Mask Romani",
        "Mask Circus Leader",
        "Mask Kafeis Mask",
        "Mask Couple",
        "Mask Truth",
        "Mask Zora",
        "Mask Kamaro",
        "Mask Gibdo",
        "Mask Garo",
        "Mask Captain",
        "Mask Giant",
        "Mask Fierce Deity",
    };

    if (id >= 0 && size_t(id) < std::size(names) && names[id])
        return names[id];
    return std::to_string(id);
}
std::string questName(int id) {
    // Indexed by the game's quest IDs; keep unknown IDs legible in raw mode.
    static constexpr const char* names[] = {
        "Remains Odolwa",     "Remains Goht", "Remains Gyorg",   "Remains Twinmold", "Shield",      "Sword",
        "Song Sonata",        "Song Lullaby", "Song Bossa Nova", "Song Elegy",       "Song Oath",   "Song Saria",
        "Song Time",          "Song Healing", "Song Epona",      "Song Soaring",     "Song Storms", "Song Sun",
        "Bombers Notebook",   "Quiver",       "Bomb Bag",        "Skull Token",      "Heart Piece", "17",
        "Song Lullaby Intro",
    };

    if (id >= 0 && size_t(id) < std::size(names) && names[id])
        return names[id];
    return std::to_string(id);
}

struct List {
    Rows fields;
    std::string group;
    void info(std::string name, std::string value, std::string help = {}) {
        fields.push_back({ group, std::move(name), std::move(value), std::move(help) });
    }
    void choose(std::string name, int v, Choices choices, Write write, std::string help = {}) {
        Field f{ group, std::move(name), fmt::format("Unknown ({})", v), std::move(help) };
        f.choices = std::move(choices);
        f.write = std::move(write);
        for (int i = 0; i < int(f.choices.size()); ++i)
            if (f.choices[i].first == v) {
                f.selection = i;
                f.value = f.choices[i].second;
                break;
            }
        fields.push_back(std::move(f));
    }
    void toggle(std::string name, bool v, Write fn, std::string help = {}) {
        choose(std::move(name), v, { { 0, "Off" }, { 1, "On" } }, std::move(fn), std::move(help));
        fields.back().toggle=true;
    }
    void action(std::string name, std::function<void()> fn, std::string help = {}) {
        choose(
            std::move(name), 0, { { 0, "Cancel" }, { 1, "Confirm" } },
            [fn](int yes) {
                if (yes)
                    fn();
            },
            std::move(help));
        fields.back().value = "Select";
    }
    void number(std::string name, int v, int low, int high, Write fn, int units = 1) {
        Field f{ group, std::move(name), units == 1 ? std::to_string(v) : fmt::format("{:.2f}", double(v) / units) };
        f.current = v;
        f.low = low;
        f.high = high;
        f.units = units;
        f.write = std::move(fn);
        fields.push_back(std::move(f));
    }
    template <class T> void scalar(std::string name, T& v, int lo, int hi) {
        number(std::move(name), int(v), lo, hi, [p = &v](int n) { *p = static_cast<T>(n); });
    }
    template <class T> void boolean(std::string name, T& v) {
        toggle(std::move(name), v != 0, [p = &v](int on) { *p = on; });
    }
    template <class T> void bits(std::string title, T& word, int table = -1, int offset = 0) {
        using U = std::make_unsigned_t<T>;
        const int width = int(sizeof(T) * 8);
        auto* ptr = &word;
        group = title;
        if (table < 0) {
            action("Set all • " + title, [ptr] { *ptr = std::numeric_limits<U>::max(); });
            action("Clear all • " + title, [ptr] { *ptr = 0; });
        }
        for (int i = 0; i < width; ++i) {
            auto mask = U(1u << i);
            std::string label = fmt::format("{} · {:02}", title, i), help;
            if (table >= 0 &&
                (size_t(table) >= flagTables.size() || size_t(offset + i) >= flagTables.at(table).entries.size()))
                continue;
            if (table >= 0) {
                const auto& entry = flagTables.at(table).entries[offset + i];
                if (!entry.description.empty())
                    label = entry.description;
                help = fmt::format("{} • bit {} • 0x{:X}", title, i, static_cast<unsigned>(mask));
            }
            toggle(
                label, (word & mask) != 0, [ptr, mask](int on) { *ptr = on ? (*ptr | mask) : (*ptr & ~mask); }, help);
        }
    }
};

void general(List& l) {
    auto& data = gSaveContext.save.saveInfo.playerData;
    auto& info = gSaveContext.save.saveInfo;
    l.group = "Identity";
    // Same alphabet and padding as the original file-select keyboard.
    static constexpr std::string_view alphabet = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz -.";
    std::string name;
    for (auto glyph : data.playerName) name += glyph < alphabet.size() ? alphabet[glyph] : '?';
    name.erase(name.find_last_not_of(' ') + 1);
    l.info("Player Name", name, "Press A to edit the whole name. Up to eight letters, numbers, spaces, hyphens, or periods.");
    l.fields.back().rename=[](const std::string& text) {
        if (text.size()>8 || text.find_first_not_of(' ')==std::string::npos) return;
        uint8_t encoded[8];
        std::fill_n(encoded,8,0x3E);
        for(size_t i=0;i<text.size();++i) {
            auto pos=alphabet.find(text[i]);
            if(pos==alphabet.npos) return;
            encoded[i]=uint8_t(pos);
        }
        std::copy_n(encoded,8,gSaveContext.save.saveInfo.playerData.playerName);
    };
    l.info("Bombers’ code", fmt::format("{} {} {} {} {}", info.bomberCode[0], info.bomberCode[1], info.bomberCode[2],
                                        info.bomberCode[3], info.bomberCode[4]));
    l.boolean("Has Tatl", gSaveContext.save.hasTatl);
    l.boolean("Is Owl Save", gSaveContext.save.isOwlSave);
    l.boolean("Finished Intro Sequence", gSaveContext.save.isFirstCycle);
    l.group = "Currency";
    const int walletMax = (IS_RANDO && RANDO_SAVE_OPTIONS[RO_SHUFFLE_TYCOON_WALLET] == RO_GENERIC_YES) ? 3 : 2;
    Choices wallets;
    for (int i = 0; i <= walletMax; ++i)
        wallets.emplace_back(i, WALLET_LEVEL_NAMES[i]);
    l.choose("Wallet", CUR_UPG_VALUE(UPG_WALLET), wallets, SEEditWallet);
    l.scalar("Rupees", data.rupees, 0, CUR_CAPACITY(UPG_WALLET));
    l.number("Banked Rupees", HS_GET_BANK_RUPEES(), 0, 5000, [](int n) { HS_SET_BANK_RUPEES(n); });
    l.action("Fill Wallet", [] { gSaveContext.save.saveInfo.playerData.rupees = CUR_CAPACITY(UPG_WALLET); });
    l.action("Empty Wallet", [] { gSaveContext.save.saveInfo.playerData.rupees = 0; },
             "Sets carried rupees to zero. Wallet capacity and bank balance stay unchanged.");
    l.group = "Health";
    l.number("Maximum Hearts", data.healthCapacity / 16, 3, 20, SEEditHearts);
    l.number("Current Hearts", data.health / 4, 0, data.healthCapacity / 4,
             [](int quarters) { gSaveContext.save.saveInfo.playerData.health=quarters*4; });
    auto& hp=l.fields.back();
    hp.display=[](int q){ static const char* frac[]={"","¼","½","¾"};
        return fmt::format("{}{} hearts",(q<4 && q>0)?"":std::to_string(q/4),frac[q%4]); };
    hp.medium=4; hp.large=16;
    l.toggle("Double Defense", data.doubleDefense, [](int on) {
        gSaveContext.save.saveInfo.playerData.doubleDefense = on;
        gSaveContext.save.saveInfo.inventory.defenseHearts = on ? 20 : 0;
    });
    l.action("Refill Hearts", [] { auto& p=gSaveContext.save.saveInfo.playerData; p.health=p.healthCapacity; });
    l.group = "Magic";
    l.choose("Magic Level", data.magicLevel, { { 0, "None" }, { 1, "Single" }, { 2, "Double" } }, SESetMagicLevel);
    l.scalar("Magic", data.magic, 0, gSaveContext.magicCapacity);
    l.action("Refill Magic", [] { gSaveContext.save.saveInfo.playerData.magic = gSaveContext.magicCapacity; });
    l.action("Empty Magic Meter", [] { gSaveContext.save.saveInfo.playerData.magic = 0; },
             "Empties the meter without changing its capacity.");
}

void progress(List& l) {
    l.group = "Clock";
    // Round to the nearest in-game minute so a time set here reads back identically.
    l.number("Time of Day", ((uint32_t(CURRENT_TIME)*1440+32768)/65536)%1440, 0, 1439,
             [](int minute){ UpdateGameTime((minute*65536+720)/1440); });
    auto& clock=l.fields.back();
    clock.display=[](int m){return fmt::format("{}:{:02} {}", (m/60+11)%12+1, m%60, m<720?"AM":"PM");};
    clock.medium=15; clock.large=60; clock.movingClock=true;
    for (int minutes : { -60, -15, 15, 60 })
        l.action(fmt::format("{:+} minutes", minutes),
                 [minutes] { UpdateGameTime(u16(CURRENT_TIME + (minutes * 65536) / 1440)); });
    l.number("Day", gSaveContext.save.day, 0, 4, [](int n) {
        gSaveContext.save.day = n;
        SERefreshDay();
    });
    l.number("Time Speed", gSaveContext.save.timeSpeedOffset + 3, 0, 10,
             [](int n) { gSaveContext.save.timeSpeedOffset = n - 3; });
    l.group = "Abilities";
#define TV_WEEK(name, flag)                               \
    l.toggle(name, CHECK_WEEKEVENTREG(flag), [](int on) { \
        if (on) {                                         \
            SET_WEEKEVENTREG(flag);                       \
        } else {                                          \
            CLEAR_WEEKEVENTREG(flag);                     \
        }                                                 \
    })
    TV_WEEK("Great Spin Attack", WEEKEVENTREG_RECEIVED_GREAT_SPIN_ATTACK);
    TV_WEEK("Chateau Romani", WEEKEVENTREG_DRANK_CHATEAU_ROMANI);
    l.group = "Temple clears";
    TV_WEEK("Cleared • " + std::string(dungeonNames[0]), WEEKEVENTREG_CLEARED_WOODFALL_TEMPLE);
    TV_WEEK("Cleared • " + std::string(dungeonNames[1]), WEEKEVENTREG_CLEARED_SNOWHEAD_TEMPLE);
    TV_WEEK("Cleared • " + std::string(dungeonNames[2]), WEEKEVENTREG_CLEARED_GREAT_BAY_TEMPLE);
    TV_WEEK("Cleared • " + std::string(dungeonNames[3]), WEEKEVENTREG_CLEARED_STONE_TOWER_TEMPLE);
    l.group = "Temple entrances";
    TV_WEEK("Woodfall open", WEEKEVENTREG_20_01);
    TV_WEEK("Snowhead open", WEEKEVENTREG_30_01);
    l.toggle("Great Bay open", CHECK_WEEKEVENTREG(WEEKEVENTREG_53_20), [](int on) {
        if (on) {
            SET_WEEKEVENTREG(WEEKEVENTREG_53_20);
            SET_WEEKEVENTREG(WEEKEVENTREG_93_08);
        } else {
            CLEAR_WEEKEVENTREG(WEEKEVENTREG_53_20);
            CLEAR_WEEKEVENTREG(WEEKEVENTREG_93_08);
        }
    });
#undef TV_WEEK
    if (Play_GetOriginalSceneId(gPlayState->sceneId) == SCENE_F40)
        l.toggle("Stone Tower inverted", Flags_GetSwitch(gPlayState, 20), [](int on) {
            if (on)
                Flags_SetSwitch(gPlayState, 20);
            else
                Flags_UnsetSwitch(gPlayState, 20);
        });
}

void equip(InventorySlot slot, int button) {
    auto item = gSaveContext.save.saveInfo.inventory.items[slot];
    if (item == ITEM_NONE || item > ITEM_MASK_FIERCE_DEITY)
        return;
    switch (button) {
        case EQUIP_SLOT_C_LEFT:
            SET_CUR_FORM_BTN_ITEM(EQUIP_SLOT_C_LEFT, item);
            SET_CUR_FORM_BTN_SLOT(EQUIP_SLOT_C_LEFT, slot);
            Interface_LoadItemIconImpl(gPlayState, EQUIP_SLOT_C_LEFT);
            break;
        case EQUIP_SLOT_C_DOWN:
            SET_CUR_FORM_BTN_ITEM(EQUIP_SLOT_C_DOWN, item);
            SET_CUR_FORM_BTN_SLOT(EQUIP_SLOT_C_DOWN, slot);
            Interface_LoadItemIconImpl(gPlayState, EQUIP_SLOT_C_DOWN);
            break;
        case EQUIP_SLOT_C_RIGHT:
            SET_CUR_FORM_BTN_ITEM(EQUIP_SLOT_C_RIGHT, item);
            SET_CUR_FORM_BTN_SLOT(EQUIP_SLOT_C_RIGHT, slot);
            Interface_LoadItemIconImpl(gPlayState, EQUIP_SLOT_C_RIGHT);
            break;
        case 4 + EQUIP_SLOT_D_RIGHT:
            DPAD_SET_CUR_FORM_BTN_ITEM(EQUIP_SLOT_D_RIGHT, item);
            DPAD_SET_CUR_FORM_BTN_SLOT(EQUIP_SLOT_D_RIGHT, slot);
            Interface_Dpad_LoadItemIconImpl(gPlayState, EQUIP_SLOT_D_RIGHT);
            break;
        case 4 + EQUIP_SLOT_D_LEFT:
            DPAD_SET_CUR_FORM_BTN_ITEM(EQUIP_SLOT_D_LEFT, item);
            DPAD_SET_CUR_FORM_BTN_SLOT(EQUIP_SLOT_D_LEFT, slot);
            Interface_Dpad_LoadItemIconImpl(gPlayState, EQUIP_SLOT_D_LEFT);
            break;
        case 4 + EQUIP_SLOT_D_DOWN:
            DPAD_SET_CUR_FORM_BTN_ITEM(EQUIP_SLOT_D_DOWN, item);
            DPAD_SET_CUR_FORM_BTN_SLOT(EQUIP_SLOT_D_DOWN, slot);
            Interface_Dpad_LoadItemIconImpl(gPlayState, EQUIP_SLOT_D_DOWN);
            break;
        case 4 + EQUIP_SLOT_D_UP:
            DPAD_SET_CUR_FORM_BTN_ITEM(EQUIP_SLOT_D_UP, item);
            DPAD_SET_CUR_FORM_BTN_SLOT(EQUIP_SLOT_D_UP, slot);
            Interface_Dpad_LoadItemIconImpl(gPlayState, EQUIP_SLOT_D_UP);
            break;
    }
}

void items(List& l) {
    // Default to safe choices on every launch, independently of Classic.
    static bool restrictSlots = true;
    if (safeItemsForInventorySlot[SLOT_BOW].empty())
        initSafeItemsForInventorySlot();
    auto& inv = gSaveContext.save.saveInfo.inventory;
    l.group = "Inventory";
    l.toggle(
        "Safe Mode", restrictSlots, [](int v) { restrictSlots = v; },
        "Restrict choices to the items supported by each slot. Incompatible items can crash the game.");
    l.action("Give All Items & Masks", SEGiveInventory);
    l.action("Reset Items & Masks", SEResetInventory);
    for (int i = 0; i <= SLOT_MASK_FIERCE_DEITY; ++i) {
        auto slot = static_cast<InventorySlot>(i);
        const int item = inv.items[i];
        l.group = i < SLOT_MASK_POSTMAN ? "Items" : "Masks";
        Choices list = { { ITEM_NONE, "None" } };
        if (restrictSlots) {
            for (auto id : safeItemsForInventorySlot[i])
                if (id != ITEM_NONE)
                    list.emplace_back(id, itemName(id));
        } else {
            for (int id = 0; id < ITEM_FISHING_ROD; ++id)
                list.emplace_back(id, itemName(id));
        }
        l.choose(slotName(i), item, std::move(list), [slot](int id) {
            auto& old = gSaveContext.save.saveInfo.inventory.items[slot];
            if (id == ITEM_NONE) {
                if (old != ITEM_NONE)
                    Inventory_DeleteItem(old, slot);
            } else if (old == ITEM_NONE && safeItemsForInventorySlot[slot].size() &&
                       safeItemsForInventorySlot[slot].front() == id)
                NextItemInSlot(slot);
            else
                old = id;
        });
        if (item >= 0 && item <= ITEM_BOW_LIGHT && size_t(item) < std::size(gItemSlots) &&
            gItemSlots[item] <= SLOT_BOTTLE_6 && size_t(gItemSlots[item]) < std::size(inv.ammo) &&
            (gAmmoItems[gItemSlots[item]] != ITEM_NONE || !restrictSlots)) {
            l.scalar("Ammo • " + slotName(i), AMMO(item), 0, 99);
        }
    }
    l.group = "Upgrades";
    for (auto [id, name] :
         std::vector<std::pair<int, std::string>>{ { UPG_QUIVER, "Quiver" }, { UPG_BOMB_BAG, "Bomb Bag" } })
        l.number(name, CUR_UPG_VALUE(id), 0, 3, [id](int n) { Inventory_ChangeUpgrade(id, n); });
}

void equipment(List& l) {
    l.group = "Equipment";
    if (GET_PLAYER_FORM == PLAYER_FORM_HUMAN) {
        l.choose("Sword", GET_CUR_EQUIP_VALUE(EQUIP_TYPE_SWORD), { { 1, "Kokiri" }, { 2, "Razor" }, { 3, "Gilded" } },
                 [](int i) {
                     SET_EQUIP_VALUE(EQUIP_TYPE_SWORD, i);
                     if (i == EQUIP_VALUE_SWORD_RAZOR)
                         gSaveContext.save.saveInfo.playerData.swordHealth = 100;
                     BUTTON_ITEM_EQUIP(0, EQUIP_SLOT_B) = ITEM_SWORD_KOKIRI + i - EQUIP_VALUE_SWORD_KOKIRI;
                     Interface_LoadItemIconImpl(gPlayState, EQUIP_SLOT_B);
                 });
        l.choose("Shield", GET_CUR_EQUIP_VALUE(EQUIP_TYPE_SHIELD), { { 1, "Hero" }, { 2, "Mirror" } }, [](int i) {
            SET_EQUIP_VALUE(EQUIP_TYPE_SHIELD, i);
            Player_SetEquipmentData(gPlayState, GET_PLAYER(gPlayState));
        });
    }
    l.action("Clear All Equipped Items", ClearAllEquippedItems);
    Choices slots;
    for (int i = 0; i <= SLOT_MASK_FIERCE_DEITY; ++i) {
        int id = gSaveContext.save.saveInfo.inventory.items[i];
        if (id >= 0 && id != ITEM_NONE && id <= ITEM_MASK_FIERCE_DEITY)
            slots.emplace_back(i, slotName(i) + " • " + itemName(id));
    }
    l.group = "Assign inventory slots";
    for (auto [btn, name] : std::vector<std::pair<int, std::string>>{ { EQUIP_SLOT_C_LEFT, "C-Left" },
                                                                      { EQUIP_SLOT_C_DOWN, "C-Down" },
                                                                      { EQUIP_SLOT_C_RIGHT, "C-Right" },
                                                                      { 4 + EQUIP_SLOT_D_RIGHT, "D-Right" },
                                                                      { 4 + EQUIP_SLOT_D_LEFT, "D-Left" },
                                                                      { 4 + EQUIP_SLOT_D_DOWN, "D-Down" },
                                                                      { 4 + EQUIP_SLOT_D_UP, "D-Up" } }) {
        const bool d = btn >= 4;
        if (d && !ControllerHud_DpadEquipsEnabled())
            continue;
        int slot = d ? DPAD_GET_CUR_FORM_BTN_SLOT(btn - 4) : GET_CUR_FORM_BTN_SLOT(btn);
        if (!slots.empty())
            l.choose(name, slot, slots, [btn](int s) { equip(static_cast<InventorySlot>(s), btn); });
    }
    l.group = "Raw button IDs";
    for (int i = 0; i < 4; ++i) {
        const char* names[] = { "B Button", "C Left", "C Down", "C Right" };
        l.scalar(names[i], CUR_FORM_EQUIP(i), 0, 255);
    }
    l.scalar("D-Pad Right", DPAD_GET_CUR_FORM_BTN_ITEM(EQUIP_SLOT_D_RIGHT), 0, 255);
    l.scalar("D-Pad Left", DPAD_GET_CUR_FORM_BTN_ITEM(EQUIP_SLOT_D_LEFT), 0, 255);
    l.scalar("D-Pad Down", DPAD_GET_CUR_FORM_BTN_ITEM(EQUIP_SLOT_D_DOWN), 0, 255);
    l.scalar("D-Pad Up", DPAD_GET_CUR_FORM_BTN_ITEM(EQUIP_SLOT_D_UP), 0, 255);
}

void quests(List& l) {
    l.group = "Quest Status";
    l.action("Give All Quests", SEGiveQuests);
    l.action("Reset Quests", SEResetQuests);
    for (int i = QUEST_REMAINS_ODOLWA; i <= QUEST_BOMBERS_NOTEBOOK; ++i) {
        if (i == QUEST_SHIELD || i == QUEST_SWORD)
            continue;
        l.group = i <= QUEST_REMAINS_TWINMOLD ? "Boss Remains" : "Songs & Notebook";
        if (i == QUEST_SONG_LULLABY) {
            int v = CHECK_QUEST_ITEM(QUEST_SONG_LULLABY) ? 2 : CHECK_QUEST_ITEM(QUEST_SONG_LULLABY_INTRO) ? 1 : 0;
            l.choose("Goron Lullaby", v, { { 0, "None" }, { 1, "Intro" }, { 2, "Full" } }, [](int n) {
                REMOVE_QUEST_ITEM(QUEST_SONG_LULLABY);
                REMOVE_QUEST_ITEM(QUEST_SONG_LULLABY_INTRO);
                if (n >= 1)
                    SET_QUEST_ITEM(QUEST_SONG_LULLABY_INTRO);
                if (n == 2)
                    SET_QUEST_ITEM(QUEST_SONG_LULLABY);
            });
        } else
            l.toggle(questName(i), CHECK_QUEST_ITEM(i), [i](int on) {
                if (on) {
                    SET_QUEST_ITEM(i);
                } else {
                    REMOVE_QUEST_ITEM(i);
                }
            });
    }
    l.group = "Equipment";
    l.action("Cycle Sword", [] { NextQuestInSlot(QUEST_SWORD); });
    l.action("Cycle Shield", [] { NextQuestInSlot(QUEST_SHIELD); });
    l.group = "Collectibles";
    l.number("Heart Pieces", gSaveContext.save.saveInfo.inventory.questItems >> 28, 0, 3, [](int n) {
        auto& bits = gSaveContext.save.saveInfo.inventory.questItems;
        bits = (bits & 0x0FFFFFFFu) | (uint32_t(n) << 28);
    });
    l.number("Swamp Tokens", Inventory_GetSkullTokenCount(SCENE_KINSTA1), 0, 30, [](int n) {
        auto& t = gSaveContext.save.saveInfo.skullTokenCount;
        t = (t & 65535u) | (uint32_t(n) << 16);
    });
    l.number("Ocean Tokens", Inventory_GetSkullTokenCount(SCENE_KINDAN2), 0, 30, [](int n) {
        auto& t = gSaveContext.save.saveInfo.skullTokenCount;
        t = (t & 0xFFFF0000u) | n;
    });
}
void dungeons(List& l) {
    for (int d = DUNGEON_SCENE_INDEX_WOODFALL_TEMPLE; d <= DUNGEON_SCENE_INDEX_STONE_TOWER_TEMPLE; ++d) {
        l.group = dungeonNames[d];
        for (auto [id, label] : std::vector<std::pair<int, std::string>>{
                 { DUNGEON_MAP, "Map" }, { DUNGEON_COMPASS, "Compass" }, { DUNGEON_BOSS_KEY, "Boss Key" } }) {
            l.toggle(label, (CHECK_DUNGEON_ITEM_ALT(id, d)) != 0, [id, d](int on) {
                if (bool(CHECK_DUNGEON_ITEM_ALT(id, d)) != bool(on))
                    SetDungeonItems(id, d);
            });
        }
        l.scalar("Stray Fairies", gSaveContext.save.saveInfo.inventory.strayFairies[d], 0, 15);
        l.scalar("Small Keys", gSaveContext.save.saveInfo.inventory.dungeonKeys[d], -1, smallKeyCounts[d]);
    }
}

void playerFields(List& l, bool advanced) {
    auto& p = *GET_PLAYER(gPlayState);
    if (!advanced) {
    l.group = "Transformation";
    l.choose(
        "Link’s form", GET_PLAYER_FORM,
        { { 0, "Fierce Deity" }, { 1, "Goron" }, { 2, "Zora" }, { 3, "Deku" }, { 4, "Human" } },
        [](int form) {
            if (form != GET_PLAYER_FORM)
                SEChangeForm(GET_PLAYER(gPlayState), form);
        },
        "Resume immediately after changing form so the transformation can finish.");
    return;
    }
    auto real = [&](const char* label, float& n) {
        if (!std::isfinite(n) || std::fabs(n) > 2000000) {
            l.info(label, "Out of range");
            return;
        }
        l.number(
            label, int(std::round(n * 100)), -200000000, 200000000, [ptr = &n](int value) { *ptr = value / 100.f; },
            100);
    };
    l.group = "Movement";
    real("XZ Speed", p.speedXZ);
    real("Y Velocity", p.actor.velocity.y);
    real("Ledge Height", p.yDistToLedge);
    real("Gravity", p.actor.gravity);
    l.scalar("Invincibility Timer", p.invincibilityTimer, -32768, 32767);
    l.group = "World position";
    real("X Pos", p.actor.world.pos.x);
    real("Y Pos", p.actor.world.pos.y);
    real("Z Pos", p.actor.world.pos.z);
    l.group = "Rotation";
    l.scalar("X Rot", p.actor.world.rot.x, -32768, 32767);
    l.scalar("Y Rot", p.actor.world.rot.y, -32768, 32767);
    l.scalar("Z Rot", p.actor.world.rot.z, -32768, 32767);
    l.group = "Player States";
    l.info("State 1", fmt::format("{:08X}", p.stateFlags1));
    l.info("State 2", fmt::format("{:08X}", p.stateFlags2));
    l.info("State 3", fmt::format("{:08X}", p.stateFlags3));
    l.info("Sword State", std::to_string(p.meleeWeaponState));
}

void registers(List& l) {
    if (!gRegEditor) {
        l.info("Registers", "Not initialized");
        return;
    }
    l.group = "Debug registers";
    static int selectedBank = 0;
    l.choose(
        "Register Group", selectedBank,
        [&] {
            Choices names;
            for (int i = 0; i < REG_GROUPS && size_t(i) < std::size(regGroupNames); ++i)
                names.emplace_back(i, regGroupNames[i]);
            return names;
        }(),
        [](int n) { selectedBank = n; });
    // Editing a page must not activate the game's debug registers or index page six.
    static int currentPage = 0;
    l.number("Page", currentPage + 1, 1, REG_PAGES, [](int page) { currentPage = page - 1; });
    int page = currentPage, bank = selectedBank;
    if (page < 0 || page >= REG_PAGES || bank < 0 || bank >= REG_GROUPS || size_t(bank) >= std::size(regGroupNames))
        return;
    for (int i = 0; i < REG_PER_PAGE; ++i) {
        int idx = i + page * REG_PER_PAGE;
        l.scalar(fmt::format("{} · {:02X} ({})", regGroupNames[bank], idx, idx),
                 gRegEditor->data[idx + bank * REG_PER_GROUP], -32768, 32767);
    }
}

void flags(List& l) {
    static int section = CURRENT_SCENE_FLAGS;
    static int scene = 0;
    static int page = 0;
    l.group = "Flag Editor";
    Choices kinds = { { CURRENT_SCENE_FLAGS, "Current Scene" },
                      { WEEK_EVENT_REG, "Week Events" },
                      { EVENT_INF, "Events" },
                      { SCENES_VISIBLE, "Visible Scenes" },
                      { OWL_ACTIVATION, "Owl Statues" },
                      { PERMANENT_SCENE_FLAGS, "Permanent Scene" },
                      { CYCLE_SCENE_FLAGS, "Cycle Scene" },
                      { RANDO_INF, "Randomizer" } };
    l.choose("Flag Type", section, kinds, [](int n) {
        section = n;
        page = 0;
    });
    if (section == CYCLE_SCENE_FLAGS || section == PERMANENT_SCENE_FLAGS) {
        Choices names;
        for (auto [id, title] : sceneList)
            if (id >= 0 && size_t(id) < std::size(gSaveContext.cycleSceneFlags) &&
                size_t(id) < std::size(gSaveContext.save.saveInfo.permanentSceneFlags))
                names.emplace_back(id, title);
        std::sort(names.begin(), names.end());
        if (names.empty())
            return;
        if (!sceneList.contains(scene) || size_t(scene) >= std::size(gSaveContext.cycleSceneFlags) ||
            size_t(scene) >= std::size(gSaveContext.save.saveInfo.permanentSceneFlags))
            scene = names.front().first;
        l.choose("Scene", scene, std::move(names), [](int n) { scene = n; });
        l.action("Use current scene", [] { scene = gPlayState->sceneId; });
    }
    auto& a = gSaveContext.save.saveInfo;
    switch (section) {
        case CURRENT_SCENE_FLAGS: {
            auto& live = gPlayState->actorCtx.sceneFlags;
            for (int i = 0; i < 4; ++i)
                l.bits(fmt::format("Switches {}", i), live.switches[i]);
            l.bits("Chest", live.chest);
            l.bits("Cleared Rooms", live.clearedRoom);
            l.bits("Temporary Cleared Rooms", live.clearedRoomTemp);
            for (int i = 0; i < 4; ++i)
                l.bits(fmt::format("Collectible {}", i), live.collectible[i]);
            break;
        }
        case WEEK_EVENT_REG: {
            constexpr int block = 8;
            Choices blocks;
            const int n = int(std::size(a.weekEventReg));
            for (int i = 0; i < n; i += block)
                blocks.emplace_back(i / block, fmt::format("Bytes {} – {}", i, std::min(i + block - 1, n - 1)));
            l.choose("Week Event Page", page, std::move(blocks), [](int n) { page = n; });
            for (int i = page * block; i < std::min(n, (page + 1) * block); ++i)
                l.bits(fmt::format("Week {:02}", i), a.weekEventReg[i], WEEK_EVENT_REG, i * 8);
            break;
        }
        case EVENT_INF:
            for (int i = 0; i < int(std::size(gSaveContext.eventInf)); ++i)
                l.bits(fmt::format("Event {}", i), gSaveContext.eventInf[i], EVENT_INF, i * 8);
            break;
        case SCENES_VISIBLE:
            l.action("Reveal every scene", [] {
                for (auto& word : gSaveContext.save.saveInfo.scenesVisible)
                    word = UINT32_MAX;
            });
            l.action("Clear visible scenes", [] {
                for (auto& word : gSaveContext.save.saveInfo.scenesVisible)
                    word = 0;
            });
            for (int i = 0; i < int(std::size(a.scenesVisible)); ++i)
                l.bits(fmt::format("Visible {}", i), a.scenesVisible[i]);
            break;
        case OWL_ACTIVATION:
            l.action("Activate all owls",
                     [] { gSaveContext.save.saveInfo.playerData.owlActivationFlags = UINT16_MAX; });
            l.action("Clear all owls", [] { gSaveContext.save.saveInfo.playerData.owlActivationFlags = 0; });
            l.bits("Owl statues", a.playerData.owlActivationFlags, OWL_ACTIVATION);
            break;
        case PERMANENT_SCENE_FLAGS: {
            auto& stored = a.permanentSceneFlags[scene];
            l.bits("chest", stored.chest);
            l.bits("switch0", stored.switch0);
            l.bits("collectible", stored.collectible);
            l.bits("switch1", stored.switch1);
            l.bits("clearedRoom", stored.clearedRoom);
            l.bits("unk_14", stored.unk_14);
            l.bits("rooms", stored.rooms);
            break;
        }
        case CYCLE_SCENE_FLAGS: {
            auto& cycle = gSaveContext.cycleSceneFlags[scene];
            l.bits("chest", cycle.chest);
            l.bits("switch0", cycle.switch0);
            l.bits("collectible", cycle.collectible);
            l.bits("switch1", cycle.switch1);
            l.bits("clearedRoom", cycle.clearedRoom);
            break;
        }
        case RANDO_INF:
            for (int i = 0; i < int(std::size(gSaveContext.save.shipSaveInfo.rando.randoInf)); ++i)
                l.bits(fmt::format("Randomizer {}", i), gSaveContext.save.shipSaveInfo.rando.randoInf[i], RANDO_INF,
                       i * 16);
            break;
    }
}

void hearts(List& l) {
    if (IS_RANDO) {
        l.info("Heart Flags", "Not used in Randomizer");
        return;
    }
    for (const auto& heartFlag : heartFlags) {
        bool collected = false;
        uint16_t flag = heartFlag.flag;
        std::string label;
        if (heartFlag.scene < 0 || size_t(heartFlag.scene) >= std::size(gSaveContext.cycleSceneFlags) ||
            !sceneList.contains(heartFlag.scene))
            continue;
        if (gPlayState->sceneId == heartFlag.scene) {
            switch (int(heartFlag.flagType)) {
                default:
                    continue;
                case WEEK_EVENT_REG:
                    collected = CHECK_WEEKEVENTREG(flag);
                    label = fmt::format("weekEventReg | {:02}_{:02X}", flag >> 8, flag & 0xFF);
                    break;
                case FLAG_CYCL_SCENE_COLLECTIBLE:
                    collected = Flags_GetCollectible(gPlayState, flag);
                    label = fmt::format("currentSceneFlags | Collectible[0] | 0x{:02X}", flag);
                    break;
                case FLAG_CYCL_SCENE_SWITCH:
                    collected = Flags_GetSwitch(gPlayState, flag);
                    label = fmt::format("currentSceneFlags | Switch[0] | 0x{:02X}", flag);
                    break;
            }
        } else {
            switch (int(heartFlag.flagType)) {
                default:
                    continue;
                case WEEK_EVENT_REG:
                    collected = CHECK_WEEKEVENTREG(flag);
                    label = fmt::format("weekEventReg | {:02}_{:02X}", flag >> 8, flag & 0xFF);
                    break;
                case FLAG_CYCL_SCENE_COLLECTIBLE:
                    collected =
                        gSaveContext.cycleSceneFlags[heartFlag.scene].collectible & (uint32_t(1) << (flag & 31));
                    label = fmt::format("cycleSceneFlags | {} | Collectible | 0x{:02X}", sceneList.at(heartFlag.scene),
                                        flag);
                    break;
                case FLAG_CYCL_SCENE_SWITCH:
                    collected = gSaveContext.cycleSceneFlags[heartFlag.scene].switch0 & (uint32_t(1) << (flag & 31));
                    label =
                        fmt::format("cycleSceneFlags | {} | Switch0 | 0x{:02X}", sceneList.at(heartFlag.scene), flag);
                    break;
            }
        }

        if (label.empty())
            continue;
        l.group = sceneList.at(heartFlag.scene);
        l.info(heartFlag.description, collected ? "Collected" : "Not collected", label);
    }
}

void randoItems(List& l) {
    if (!IS_RANDO)
        return;
    if (RANDO_SAVE_OPTIONS[RO_CLOCK_SHUFFLE]) {
        l.group = "Time Items";
        const RandoItemId clocks[] = { RI_TIME_DAY_1,   RI_TIME_DAY_2,   RI_TIME_DAY_3,
                                       RI_TIME_NIGHT_1, RI_TIME_NIGHT_2, RI_TIME_NIGHT_3 };
        for (int i = 0; i < 6; ++i) {
            auto id = clocks[i];
            int h = Rando::ClockItems::GetHalfDayIndexFromClockItem(id);
            if (h < 0 || h >= 6)
                continue;
            bool owned = Flags_GetRandoInf(static_cast<RandoInf>(RANDO_INF_OBTAINED_CLOCK_DAY_1 + h));
            std::string label = fmt::format("{} {}", i < 3 ? "Day" : "Night", 1 + i % 3);
            if (owned)
                l.action("Remove " + label, [id] { Rando::RemoveItem(id); });
            else
                l.info(label, "Not owned");
        }
    }
    l.group = "Item queue";
    static int current = -1;
    Choices items;
    for (auto& [id, item] : Rando::StaticData::Items)
        if (id != RI_TRIFORCE_PIECE_PREVIOUS && item.name && *item.name)
            items.emplace_back(int(id), item.name);
    std::sort(items.begin(), items.end(), [](auto& a, auto& b) { return a.second < b.second; });
    if (items.empty())
        return;
    if (current < 0 || !Rando::StaticData::Items.contains(RandoItemId(current)))
        current = items.front().first;
    l.choose("Item to give", current, std::move(items), [](int n) { current = n; });
    const auto id = RandoItemId(current);
    l.action("Give selected item", [id] { SEQueueItem(id); }, Rando::StaticData::Items.at(id).name);
}
void randoChecks(List& l) {
    if (!IS_RANDO)
        return;
    l.group = "Randomizer";
    l.action("Generate Spoiler from Save", SEWriteSpoiler, "Write a spoiler JSON file for this seed.");
    static int selected = -1;
    Choices checks;
    for (auto& [_, check] : Rando::StaticData::Checks) {
        if (check.randoCheckId == RC_UNKNOWN || size_t(check.randoCheckId) >= std::size(RANDO_SAVE_CHECKS) ||
            !check.name)
            continue;
        checks.emplace_back(int(check.randoCheckId), check.name);
    }
    if (checks.empty())
        return;
    std::sort(checks.begin(), checks.end(), [](const auto& a, const auto& b) { return a.second < b.second; });
    if (std::none_of(checks.begin(), checks.end(), [](const auto& c) { return c.first == selected; }))
        selected = checks.front().first;
    l.choose("Check", selected, std::move(checks), [](int id) { selected = id; });
    auto& check = RANDO_SAVE_CHECKS[selected];
    l.group = "Check status";
    l.boolean("Shuffled", check.shuffled);
    l.boolean("Eligible", check.eligible);
    l.boolean("Obtained", check.obtained);
    Choices rewards;
    for (const auto& [id, item] : Rando::StaticData::Items)
        if (item.spoilerName && *item.spoilerName)
            rewards.emplace_back(int(id), item.spoilerName);
    std::sort(rewards.begin(), rewards.end(), [](const auto& a, const auto& b) { return a.second < b.second; });
    if (!rewards.empty())
        l.choose("Reward", check.randoItemId, std::move(rewards),
                 [n = selected](int id) { RANDO_SAVE_CHECKS[n].randoItemId = static_cast<RandoItemId>(id); });
}
} // namespace

std::vector<Field> Fields(const std::string& category) {
    if (!Loaded())
        return {};
    List l;
    if (category == "General")
        general(l);
    else if (category == "Time & Progress")
        progress(l);
    else if (category == "Items & Masks")
        items(l);
    else if (category == "Equipment")
        equipment(l);
    else if (category == "Quest Status")
        quests(l);
    else if (category == "Dungeon Items")
        dungeons(l);
    else if (category == "Player")
        playerFields(l,false);
    else if (category=="Player Diagnostics") playerFields(l,true);
    else if (category == "Reg Editor")
        registers(l);
    else if (category == "Flags")
        flags(l);
    else if (category == "Heart Flags")
        hearts(l);
    else if (category == "Rando Items")
        randoItems(l);
    else if (category == "Rando Checks")
        randoChecks(l);
    return std::move(l.fields);
}
} // namespace TVSave
