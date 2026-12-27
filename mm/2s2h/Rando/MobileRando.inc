// Modern presentation uses the same randomizer data and mutation routines as Classic.
std::vector<MobileSettingField> MobileRandoFields(const std::string& page, const std::string& group) {
    if (page == "Item Tracker")
        return MobileItemTrackerFields(group);
    if (page == "Check Tracker")
        return MobileCheckTrackerFields();
    MobileRandoPage p;
    p.section = page;
    auto key = [](RandoOptionId id) { return Rando::StaticData::Options[id].cvar; };
    auto get = [&](RandoOptionId id, int d = 0) { return CVarGetInteger(key(id), d); };
    auto opt = [&](const char* name, RandoOptionId id, const char* help = "") {
        auto& f = p.toggle(name, key(id), Rando::StaticData::Options[id].defaultValue, help);
        f.disabled = IncompatibleWithLogicSetting(id) ||
                     (id == RO_SHUFFLE_SKELETON_KEY && get(RO_PLACEMENT_SMALL_KEYS) == RO_DUNGEON_ITEM_START_WITH);
    };
    auto health = [&] {
        auto& f = p.field("Seed Health");
        f.value = balanceStatus == 0 ? "Balanced" : balanceStatus == 1 ? "Unlikely to balance" : "Unable to balance";
        f.help = std::to_string(checksInPool) + " checks, " + std::to_string(itemsInPool - junkInPool) +
                 " important items, " + std::to_string(junkInPool) + " junk fill, " +
                 std::to_string(checkExclusionList.size()) + " excluded.";
    };
    if (page == "General") {
        p.section = "Seed generation";
        p.toggle("Enable Rando", "gRando.Enabled", 0, "Randomize new files when they are created.");
        auto& f = p.field("Seed");
        f.choices = Rando::Spoiler::spoilerOptions;
        f.selected = CVarGetInteger("gRando.SpoilerFileIndex", 0);
        f.write = [](int v) {
            Rando::Spoiler::SelectSpoiler(v);
            MobileRandoPage::persist("gRando.SpoilerFileIndex");
        };
        if (f.selected == 0) {
            auto& seed = p.field("Seed text", "Leave blank for a random seed.");
            seed.value = CVarGetString("gRando.InputSeed", "");
            seed.setText = [](const std::string& s) {
                CVarSetString("gRando.InputSeed", s.c_str());
                MobileRandoPage::persist("gRando.InputSeed");
            };
            p.toggle("Generate Spoiler File", "gRando.GenerateSpoiler", 1);
        }
        health();
        p.section = "Live options";
        p.toggle("Container Style Matches Contents", "gRando.CSMC");
        p.choice("Junk Items", "gRando.JunkItems", junkItemsOptions);
    } else if (page == "Logic/Conditions") {
        auto& f = p.choice("Logic", key(RO_LOGIC), logicOptions);
        f.help = "Glitchless keeps the seed beatable without glitches. Nearly No Logic keeps a few progression "
                 "safeguards; No Logic removes them. Vanilla leaves items in their original locations.";
        auto write = f.write;
        f.write = [write](int i) {
            write(i);
            ClearIncompatibleSetting();
        };
        p.choice("Dungeon Access", key(RO_ACCESS_DUNGEONS), accessDungeonOptions);
        p.choice("Trials Access", key(RO_ACCESS_TRIALS), accessTrialsOptions);
        p.section = "Access requirements";
        p.number("Majora Access Remains Required", key(RO_ACCESS_MAJORA_REMAINS_COUNT), 0, 4, 0);
        p.number("Majora Access Masks Required", key(RO_ACCESS_MAJORA_MASKS_COUNT), 0, 20, 0);
        p.number("Moon Access Remains Required", key(RO_ACCESS_MOON_REMAINS_COUNT), 0, 4, 4);
        p.number("Moon Access Masks Required", key(RO_ACCESS_MOON_MASKS_COUNT), 0, 20, 0);
    } else if (page == "Check Pool") {
        health();
        p.section = "World and collectibles";
        p.field("Songs", "Songs are always shuffled.").value = "Always on";
        opt("Owl Statues", RO_SHUFFLE_OWL_STATUES,
            "Activating an owl statue is a check. Song of Soaring destinations are unaffected.");
        opt("Shops", RO_SHUFFLE_SHOPS,
            "Items sold in shops are checks, with randomized prices. The Curiosity Shop special item and the Bomb "
            "Shop's bomb bags are always shuffled, even with this off.");
        opt("Tingle Maps", RO_SHUFFLE_TINGLE_SHOPS, "Maps sold by Tingle are checks, with randomized prices.");
        opt("Boss Remains", RO_SHUFFLE_BOSS_REMAINS,
            "Defeating each temple boss rewards a shuffled item instead of that boss's remains.");
        opt("Cows", RO_SHUFFLE_COWS, "Playing Epona's Song to a cow is a check.");
        opt("Enemy Drops", RO_SHUFFLE_ENEMY_DROPS, "The first drop from each non-boss enemy is a check.");
        opt("Frogs", RO_SHUFFLE_FROGS,
            "Talking to each of the four scattered choir frogs while wearing Don Gero's Mask is a check.");
        opt("Butterflies", RO_SHUFFLE_BUTTERFLIES, "Butterfly swarms in the overworld are checks.");
        opt("Freestanding Items", RO_SHUFFLE_FREESTANDING_ITEMS,
            "Items sitting out in the world (hearts, rupees, arrows, etc.) are checks.");
        opt("Wonder Items", RO_SHUFFLE_WONDER_ITEMS,
            "Invisible touch/shoot triggers scattered around the world are checks.");
        opt("Gold Skulltulas", RO_SHUFFLE_GOLD_SKULLTULAS, "Gold Skulltulas in the two Spider Houses are checks.");
        if (get(RO_SHUFFLE_GOLD_SKULLTULAS)) {
            p.number("Required Gold Skulltula Tokens", key(RO_SKULLTULA_TOKENS_REQUIRED), 1, 30, 30);
            p.number("Shuffled Gold Skulltulas", key(RO_SKULLTULA_SHUFFLED), 1, 30, 30);
        }
        p.section = "Scenery drops";
        for (auto& g : SCENERY_DROP_GROUPS)
            p.toggle(g.label, key(g.optionId), 0, g.tooltip);
        p.action("Enable all scenery drops", "Enable all", [] { SetSceneryDropOptions(1); }, true);
        p.action("Disable all scenery drops", "Disable all", [] { SetSceneryDropOptions(0); }, true);
    } else if (page == "Item Pool" && group.empty()) {
        health();
        p.section = "Shuffle options";
        opt("Swim", RO_SHUFFLE_SWIM,
            "Shuffles the ability to Swim, entering the Swim state or submerging into deep water will respawn Link.");
        opt("Ocarina Buttons", RO_SHUFFLE_OCARINA_BUTTONS,
            "Shuffles the Buttons used to play Ocarina Notes. You will be unable to play a song until you find all "
            "notes for the given melody.");
        opt("Skeleton Key", RO_SHUFFLE_SKELETON_KEY,
            "Adds the Skeleton Key to the item pool. Collecting it immediately grants the maximum number of Small Keys "
            "for every dungeon.");
        opt("Tycoon's Wallet", RO_SHUFFLE_TYCOON_WALLET,
            "Adds the Tycoon's Wallet (5,000 rupees) to the item pool as a third progressive wallet upgrade.");
        opt("Sun's Song", RO_SHUFFLE_SONG_SUN,
            "Adds the Sun's Song to the item pool. Playing it sets the time of day to 06:00 or 18:00, whichever comes "
            "first.");
        opt("Song of Double Time", RO_SHUFFLE_SONG_DOUBLE_TIME, "Adds the Song of Double Time to the item pool.");
        opt("Inverted Song of Time", RO_SHUFFLE_SONG_INVERTED_TIME, "Adds the Inverted Song of Time to the item pool.");
        opt("Saria's Song", RO_SHUFFLE_SONG_SARIA,
            "Adds Saria's Song to the item pool, playing it will give you a hint to a reachable item, preferring items "
            "from your Priority Items list in order, and falling back to a random reachable major item or mask if none "
            "of your priority items are currently available. The song is one time use, you will lose it after using "
            "it.");
        opt("Boss Souls", RO_SHUFFLE_BOSS_SOULS,
            "Adds the \"souls\" of the five bosses to the item pool. Boss Souls are items that must be found in order "
            "for their corresponding boss to spawn.");
        opt("Enemy Souls", RO_SHUFFLE_ENEMY_SOULS,
            "Adds the \"souls\" of regular enemies to the item pool. An enemy will be immune to damage until its "
            "corresponding soul has been obtained.");
        opt("Shuffle Time", RO_CLOCK_SHUFFLE,
            "Breaks the 3-day cycle into 6 separate half-days (Day 1 Day/Night, Day 2 Day/Night, Day 3 Day/Night) that "
            "must be unlocked as items. Players can only access time periods they've obtained. Attempting to access "
            "unowned time redirects to the next owned half-day.");
        opt("Plentiful Items", RO_PLENTIFUL_ITEMS,
            "Major items, masks, and keys will have an extra copy added to the item pool. Lesser items, stray fairies, "
            "and skulltula tokens will have a chance for an extra copy to be added to the item pool.");
        opt("Repeatable Rupee Purchases", RO_PURCHASE_INFINITE_RUPEES);
        if (get(RO_SHUFFLE_SONG_SARIA))
            p.go("Saria's Song priority items", "priority");
        if (get(RO_CLOCK_SHUFFLE)) {
            static const std::map<int, std::string> modes = { { RO_CLOCK_SHUFFLE_RANDOM, "Random" },
                                                              { RO_CLOCK_SHUFFLE_ASCENDING, "Progressive: Ascending" },
                                                              { RO_CLOCK_SHUFFLE_DESCENDING,
                                                                "Progressive: Descending" } };
            p.choice("Time Progression Mode", key(RO_CLOCK_SHUFFLE_PROGRESSIVE), modes);
            p.number("Final Hours Start Time (minutes)", key(RO_CLOCK_TERMINAL_TIME), 0, 359, 350);
        }
        opt("Triforce Hunt", RO_SHUFFLE_TRIFORCE_PIECES);
        auto limits = [&](const char* required, const char* total, RandoOptionId req, RandoOptionId max, int cap,
                          int def) {
            p.number(required, key(req), 1, get(max, def), def);
            auto& f = p.number(total, key(max), 1, cap, def);
            auto write = f.setNumber;
            f.setNumber = [=](double v) {
                write(v);
                ClampRequiredToMax(req, max, def);
            };
        };
        if (get(RO_SHUFFLE_TRIFORCE_PIECES))
            limits("Required Triforce Pieces", "Shuffled Triforce Pieces", RO_TRIFORCE_PIECES_REQUIRED,
                   RO_TRIFORCE_PIECES_MAX, 1000, DEFAULT_TRIFORCE_PIECES_MAX);
        p.section = "Dungeon items";
        p.choice("Small Keys", key(RO_PLACEMENT_SMALL_KEYS), dungeonItemPlacementOptions);
        p.choice("Boss Keys", key(RO_PLACEMENT_BOSS_KEYS), dungeonItemPlacementOptions);
        p.choice("Stray Fairies", key(RO_PLACEMENT_STRAY_FAIRIES), dungeonItemPlacementOptions);
        if (get(RO_PLACEMENT_STRAY_FAIRIES) != RO_DUNGEON_ITEM_START_WITH)
            limits("Required Stray Fairies", "Stray Fairies in Pool", RO_STRAY_FAIRIES_REQUIRED, RO_STRAY_FAIRIES_MAX,
                   STRAY_FAIRY_SCATTERED_TOTAL, STRAY_FAIRY_SCATTERED_TOTAL);
        p.section = "Traps";
        opt("Traps", RO_SHUFFLE_TRAPS);
        if (get(RO_SHUFFLE_TRAPS)) {
            p.number("Trap count", key(RO_TRAP_AMOUNT), 1, 100, 5);
            p.choice("Trap Behavior", "gRando.TrapItems", trapItemsOptions);
            p.toggle("Freeze", "gRando.Traps.Freeze", 0, "Freezes Link in place.");
            p.toggle("Blast", "gRando.Traps.Blast", 0, "Link explodes with Powder Keg force.");
            p.toggle("Shock", "gRando.Traps.Shock", 0, "Shocks Link for a few seconds.");
            p.toggle("Jinx", "gRando.Traps.Jinx", 0, "Afflicts Link with Jinx.");
            p.toggle("Wallet", "gRando.Traps.Wallet", 0, "Links rupees scatter around him.");
            p.toggle("Like Like", "gRando.Traps.Enemy", 0, "Spawns a Like Like on top of Link.");
            p.toggle("Time", "gRando.Traps.Time", 0, "Advances Time 90 Minutes (Game Time).");
            p.toggle("Fire", "gRando.Traps.Fire", 0, "Deals Fire to Link.");
            p.toggle("Knockback", "gRando.Traps.Knockback", 0, "Knocks Link back.");
        }
    } else if (page == "Item Pool") {
        auto list = Rando::GetSariaPriorityItemsFromConfig();
        p.section = "Hint order";
        for (size_t i = 0; i < list.size(); ++i) {
            auto& f = p.field(Rando::StaticData::Items[list[i]].name);
            f.value = std::to_string(i + 1);
            if (i)
                f.choices.push_back("Move earlier");
            if (i + 1 < list.size())
                f.choices.push_back("Move later");
            f.choices.push_back("Remove item");
            f.write = [list, i, labels = f.choices](int n) mutable {
                if (labels[n] == "Move earlier")
                    std::swap(list[i], list[i - 1]);
                else if (labels[n] == "Move later")
                    std::swap(list[i], list[i + 1]);
                else
                    list.erase(list.begin() + i);
                Rando::SetSariaPriorityItemsInConfig(list);
            };
        }
        p.action(
            "Restore default priority", "Restore defaults",
            [] {
                auto defaults = Rando::GetDefaultSariaPriorityItems();
                Rando::SetSariaPriorityItemsInConfig(defaults);
            },
            true);
        if (list.size() < SARIA_MAX_PRIORITY_ITEMS) {
            auto& f = p.field("Add priority item");
            std::vector<RandoItemId> ids;
            for (auto id : Rando::GetSariaPriorityItemCandidates())
                if (setOfItemsInPool.contains(id) && std::find(list.begin(), list.end(), id) == list.end()) {
                    ids.push_back(id);
                    f.choices.emplace_back(Rando::StaticData::Items[id].name);
                }
            f.write = [ids, list](int i) mutable {
                list.push_back(ids.at(i));
                Rando::SetSariaPriorityItemsInConfig(list);
            };
        }
    } else if (page == "Starting Items") {
        opt("Wallet Full", RO_STARTING_RUPEES);
        opt("Consumables Full", RO_STARTING_CONSUMABLES);
        opt("Maps and Compasses", RO_STARTING_MAPS_AND_COMPASSES);
        p.number("Starting hearts", key(RO_STARTING_HEALTH), 1, 20, 3);
        auto list = Rando::GetStartingItemsFromConfig();
        std::set<RandoItemId> seen(list.begin(), list.end());
        for (auto& [_, ids] : Rando::StaticData::StartingItemsMap)
            for (auto id : ids)
                if (setOfItemsInPool.contains(id))
                    seen.insert(id);
        p.section = "Starting inventory";
        for (auto id : seen) {
            int count = std::count(list.begin(), list.end(), id);
            int cap =
                Rando::StaticData::MaxStartingItemsMap.contains(id) ? Rando::StaticData::MaxStartingItemsMap[id] : 1;
            if (id == RI_PROGRESSIVE_WALLET && get(RO_SHUFFLE_TYCOON_WALLET))
                cap = 3;
            if (!setOfItemsInPool.contains(id))
                cap = count;
            auto& f = p.field(Rando::StaticData::Items[id].name);
            for (int i = 0; i <= std::max(cap, count); ++i)
                f.choices.push_back(std::to_string(i));
            f.selected = count;
            f.write = [id](int n) {
                auto v = Rando::GetStartingItemsFromConfig();
                std::erase(v, id);
                v.insert(v.end(), n, id);
                Rando::SetStartingItemsInConfig(v);
                RefreshMetrics();
            };
        }
    } else if (page == "Hints") {
        opt("Spider House", RO_HINTS_SPIDER_HOUSES,
            "Swamp Spider House: Hinted at his normal location within the Swamp Spider House Ocean Spider House: "
            "Hinted in South Clock Town day 1, by the main standing on the scaffolding.");
        opt("Gossip Stone Static Hint", RO_HINTS_GOSSIP_STONES,
            "Each gossip stone will give a static hint about the contents of a random location.");
        opt("Gossip Stone Purchaseable", RO_HINTS_PURCHASEABLE,
            "Gossip stones will offer a hint for a scaling rupee cost. This cost ranges from 10-250 rupees depending "
            "on how many checks are remaining in your seed. The hint will guaranteed be a check you have not obtained "
            "yet.");
        opt("Boss Remains", RO_HINTS_BOSS_REMAINS,
            "Lists the location of the Boss remains on the guard recruitment posters around Clock Town");
        opt("Oath to Order", RO_HINTS_OATH_TO_ORDER,
            "Once you have the Moon Access Requirements, talking to Skull Kid on the Clock Tower Rooftop will hint the "
            "location of Oath to Order");
        opt("Transformation Masks", RO_HINTS_TRANSFORMATIONS,
            "Checking the sign near the Business Scrub in South Clock Town will reveal the location of Transformation "
            "Masks. Note: This excludes Fierce Deity.");
        opt("Song of Soaring", RO_HINTS_SONG_OF_SOARING,
            "Hints the location of the Song of Soaring at it's vanilla location");
        opt("Hookshot Location", RO_HINTS_HOOKSHOT,
            "The Zora in Great Bay Coast, near Pirates Fortress, will hint the location of the Hookshot.");
        opt("Bank Reward", RO_HINTS_BANK_SIGN,
            "The sign next to the Bank in West Clock Town will describe a promotion for the Piece of Heart Check.");
        p.number("Gossip Stone Hint Strength", key(RO_HINTS_GOSSIP_STONE_STRENGTH), 0, 100, 50);
        p.field("General Actor Hints", "These hints are always enabled.").value = "Always on";
    } else if (page == "Check Exclusions") {
        if (get(RO_LOGIC) >= RO_LOGIC_VANILLA) {
            p.field("Vanilla logic", "Checks are not shuffled with Vanilla logic.");
            return p.rows;
        }
        health();
        static int filter = 0, offset = 0;
        static std::string query;
        auto& f = p.field("Check group");
        f.choices = GetCheckFilterGroupLabels();
        f.selected = filter;
        f.write = [](int i) {
            filter = i;
            offset = 0;
        };
        auto& search = p.field("Find checks", "Filter by part of a check name.");
        search.value = query;
        search.setText = [](const std::string& v) {
            query = v;
            offset = 0;
        };
        static std::vector<RandoCheckId> shuffled, excluded;
        static int oldFilter = -1;
        static uint32_t generation;
        static std::string lastQuery;
        if (oldFilter != filter || generation != checkPoolGeneration || lastQuery != query) {
            shuffled.clear();
            excluded.clear();
            auto& groups = GetCheckFilterGroups();
            auto matches = [&](RandoCheckId id) {
                auto& group = groups.at(filter);
                return (group.checks.empty() ||
                        std::find(group.checks.begin(), group.checks.end(), id) != group.checks.end()) &&
                       (query.empty() ||
                        ImStristr(Rando::StaticData::CheckNames[id].c_str(), nullptr, query.c_str(), nullptr));
            };
            for (auto id : setOfChecksInPool)
                if (id != RC_UNKNOWN && matches(id))
                    shuffled.push_back(id);
            for (auto id : checkExclusionList)
                if (matches(id))
                    excluded.push_back(id);
            oldFilter = filter;
            generation = checkPoolGeneration;
            lastQuery = query;
        }
        if (group.empty()) {
            p.go("Shuffled checks", "shuffled").value = std::to_string(shuffled.size());
            p.go("Excluded checks", "excluded").value = std::to_string(excluded.size());
        } else {
            bool add = group == "shuffled";
            auto& ids = add ? shuffled : excluded;
            auto change = add ? BulkExcludeChecks : BulkRestoreChecks;
            p.action(
                 add ? "Exclude all matching checks" : "Restore all matching checks",
                 add ? "Exclude matching" : "Restore matching", [change, add] { change(add ? shuffled : excluded); },
                 true)
                .disabled = ids.empty();
            constexpr int per = 24;
            int pages = std::max(1, (int(ids.size()) + per - 1) / per);
            offset = std::clamp(offset, 0, pages - 1);
            if (pages > 1) {
                auto& pg = p.field("Page");
                for (int i = 0; i < pages; ++i)
                    pg.choices.push_back(std::to_string(i + 1));
                pg.selected = offset;
                pg.write = [](int i) { offset = i; };
            }
            for (int i = offset * per; i < std::min(int(ids.size()), (offset + 1) * per); ++i) {
                auto id = ids[i];
                p.action(Rando::StaticData::CheckNames[id], add ? "Exclude" : "Restore",
                         [change, id] { change({ id }); });
            }
        }
    }
    return std::move(p.rows);
}
