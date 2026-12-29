// SOH's mobile glyph vocabulary. Prefer the setting's purpose to its widget type.
static const char* MobilePageIcon(std::string_view section) {
    using Entry = std::pair<std::string_view, const char*>;
    static constexpr Entry icons[]{
        {"Display", ICON_FA_DESKTOP}, {"Visuals", ICON_FA_PAINT_BRUSH}, {"Bindings", ICON_FA_GAMEPAD},
        {"Volumes", ICON_FA_VOLUME_UP}, {"Mods", ICON_FA_PUZZLE_PIECE}, {"Difficulty", ICON_FA_FIRE},
        {"General", ICON_FA_COG}, {"Graphics", ICON_FA_DESKTOP}, {"Controls", ICON_FA_GAMEPAD},
        {"Controller HUD", ICON_FA_DESKTOP}, {"Touch Controls", ICON_FA_HAND_POINTER_O},
        {"Dual Screen", ICON_FA_CLONE}, {"Overlay", ICON_FA_BELL}, {"Mod Menu", ICON_FA_PUZZLE_PIECE},
        {"Audio", ICON_FA_VOLUME_UP}, {"Audio Editor", ICON_FA_VOLUME_UP}, {"iCloud", ICON_FA_CLOUD},
        {"Camera", ICON_FA_VIDEO_CAMERA}, {"HUD Editor", ICON_FA_DESKTOP}, {"Cosmetic Editor", ICON_FA_PAINT_BRUSH},
        {"Save Editor", ICON_FA_PENCIL}, {"Input Viewer", ICON_FA_GAMEPAD}, {"Presets", ICON_FA_SLIDERS},
        {"Time Splits", ICON_FA_CLOCK_O}, {"Time Savers", ICON_FA_CLOCK_O}, {"Items/Songs", ICON_FA_MUSIC},
        {"Fixes", ICON_FA_WRENCH}, {"Cheats", ICON_FA_MAGIC}, {"Gameplay", ICON_FA_STAR},
        {"Restorations", ICON_FA_HISTORY}, {"Difficulty Options", ICON_FA_FIRE},
        {"Logic/Conditions", ICON_FA_SITEMAP}, {"Check Pool", ICON_FA_LIST_UL},
        {"Play & Seed", ICON_FA_PLAY}, {"World & Logic", ICON_FA_GLOBE},
        {"Shuffles & Hints", ICON_FA_RANDOM}, {"Pools & Filters", ICON_FA_FILTER},
        {"Trackers & Tools", ICON_FA_WRENCH},
        {"Check Exclusions", ICON_FA_FILTER}, {"Item Pool", ICON_FA_CUBES},
        {"Starting Items", ICON_FA_BRIEFCASE}, {"Hints", ICON_FA_LIGHTBULB_O},
        {"Item Tracker", ICON_FA_TH}, {"Check Tracker", ICON_FA_CHECK_SQUARE_O},
        {"Collision Viewer", ICON_FA_CUBES}, {"Stats", ICON_FA_TACHOMETER}, {"Console", ICON_FA_TERMINAL},
        {"Gfx Debugger", ICON_FA_BUG}, {"Hook Debugger", ICON_FA_CODE_FORK}, {"Actor Viewer", ICON_FA_USERS},
        {"Event Log", ICON_FA_LIST_UL}, {"DL Viewer", ICON_FA_CODE}, {"Message Viewer", ICON_FA_COMMENT_O}
    };
    for(auto [name,icon]:icons)if(name==section)return icon;
    return nullptr;
}

static const char* MobileRowIcon(const MobileRow& r, std::string_view page) {
    std::string_view name=r.row.name,group=r.row.group;
    using Entry=std::pair<std::string_view,const char*>;
    // Classify opaque user filenames by their group, never by words in the filename.
    if(group=="Enabled packs" || group=="Disabled packs")return ICON_FA_PUZZLE_PIECE;
    if(group=="Available presets")return ICON_FA_SLIDERS;
    if(group=="Manage presets")return name=="Create preset"?ICON_FA_FLOPPY_O:ICON_FA_FOLDER_OPEN;
    static constexpr Entry specific[]{
        {"Mobile Touch Menu",ICON_FA_HAND_POINTER_O}, {"Menu Scale",ICON_FA_EXPAND},
        {"Move and Resize Touch Controls",ICON_FA_ARROWS}, {"Enable Dual Screen",ICON_FA_CLONE},
        {"Show live map",ICON_FA_MAP_O}, {"Navigate Lower Screen",ICON_FA_GAMEPAD},
        {"Use L3 for lower screen",ICON_FA_GAMEPAD}, {"Minimap and Rupees",ICON_FA_EXCHANGE},
        {"Show HUD on top screen",ICON_FA_DESKTOP}, {"Current Data Folder",ICON_FA_FOLDER_OPEN},
        {"Version",ICON_FA_INFO_CIRCLE}, {"about",ICON_FA_INFO_CIRCLE}, {"Back to categories",ICON_FA_ARROW_LEFT},
        {"Gyro Source",ICON_FA_GAMEPAD}, {"Recalibrate Gyro",ICON_FA_UNDO},
        {"Apple TV Sync",ICON_FA_CLOUD}, {"Enable Mods",ICON_FA_PUZZLE_PIECE},
        {"Button Size",ICON_FA_EXPAND}, {"Button Opacity",ICON_FA_ADJUST}
    };
    for(auto [key,icon]:specific)if(key==name)return icon;
    if(group=="Touch Button Assignments")return name.starts_with("Reset")?ICON_FA_UNDO:ICON_FA_GAMEPAD;
    if(group=="iCloud" || group=="Conflicts" || page=="iCloud")return ICON_FA_CLOUD;
    if(r.rename)return ICON_FA_PENCIL;
    // Match only meaningful phrases. In particular, "mode" is not a mod and
    // a saved gyro mapping is not a save file.
    static constexpr Entry terms[]{
        {"reset",ICON_FA_UNDO},{"recalibrat",ICON_FA_UNDO},{"remove binding",ICON_FA_TRASH},
        {"color",ICON_FA_PAINT_BRUSH},{"theme",ICON_FA_PAINT_BRUSH},{"opacity",ICON_FA_ADJUST},
        {"folder",ICON_FA_FOLDER_OPEN},{"language",ICON_FA_GLOBE},{"network",ICON_FA_GLOBE},
        {"transfer",ICON_FA_EXCHANGE},{"alternate assets",ICON_FA_PUZZLE_PIECE},{"alt assets",ICON_FA_PUZZLE_PIECE},
        {"free look",ICON_FA_VIDEO_CAMERA},{"camera",ICON_FA_VIDEO_CAMERA},{"gyro",ICON_FA_GAMEPAD},
        {"binding",ICON_FA_GAMEPAD},{"controller",ICON_FA_GAMEPAD},{"d-pad",ICON_FA_GAMEPAD},
        {"stick",ICON_FA_GAMEPAD},{"rumble",ICON_FA_GAMEPAD},{"touch",ICON_FA_HAND_POINTER_O},
        {"minimap",ICON_FA_MAP_O},{"hud",ICON_FA_DESKTOP},{"notification",ICON_FA_BELL},
        {"fps",ICON_FA_TACHOMETER},{"frame rate",ICON_FA_TACHOMETER},{"vsync",ICON_FA_TACHOMETER},
        {"aspect ratio",ICON_FA_EXPAND},{"resolution",ICON_FA_DESKTOP},{"renderer",ICON_FA_DESKTOP},
        {"texture",ICON_FA_DESKTOP},{"anti-alias",ICON_FA_DESKTOP},{"fullscreen",ICON_FA_EXPAND},
        {"volume",ICON_FA_VOLUME_UP},{"audio",ICON_FA_VOLUME_UP},{"music",ICON_FA_VOLUME_UP},
        {"fanfare",ICON_FA_VOLUME_UP},{"ocarina",ICON_FA_MUSIC},{"song",ICON_FA_MUSIC},
        {"heart",ICON_FA_HEART},{"health",ICON_FA_HEART},{"damage",ICON_FA_HEART},
        {"rupee",ICON_FA_MONEY},{"warp",ICON_FA_MAP_MARKER},{"clock",ICON_FA_CLOCK_O},
        {"timer",ICON_FA_CLOCK_O},{"time of day",ICON_FA_CLOCK_O},{"notebook",ICON_FA_BOOK},
        {"randomiz",ICON_FA_RANDOM},{"seed",ICON_FA_RANDOM},{"save slot",ICON_FA_FLOPPY_O}
    };
    for(auto [word,icon]:terms)if(ImStristr(name.data(),name.data()+name.size(),word.data(),word.data()+word.size()))return icon;
    if(group=="Motion" || group=="Bindings" || page=="Controls")return ICON_FA_GAMEPAD;
    if(page!="General")if(auto icon=MobilePageIcon(page))return icon;
    if(r.action)return ICON_FA_BOLT;
    if(r.row.toggle>=0)return ICON_FA_POWER_OFF;
    if(!r.widget && !r.panel && !r.apply && !r.setNumber && r.choices.empty())return ICON_FA_INFO_CIRCLE;
    return ICON_FA_SLIDERS;
}
