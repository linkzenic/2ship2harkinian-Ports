struct TVControl {
    TVSettings::Row row;
    std::vector<std::pair<int, std::string>> choices;
    int selection = 0;
    bool needsConfirmation = false;
    int stepMedium=10, stepLarge=100;
    bool movingClock=false;
    std::function<void(int)> apply;
    std::function<void()> action;
    std::function<void(int,TVSettings::Row&)> adjust;
    double number=0, minimum=0, maximum=0, increment=1, resetNumber=0;
    bool showReset=false;
    std::function<void(double)> setNumber;
    std::vector<TVSettings::Option> options;
};
#include "TVBindings.inc"

enum TVPage { TVGeneral, TVVideo, TVInput, TVGameplay, TVModes, TVCheats, TVSaves, TVAudio, TVMods, TVRando, TVTools, TVPageCount };
// Navigation order for both the mobile Modern menu and the native Apple TV menu.
struct PortMenuTab { TVPage id; const char* title; };
static constexpr PortMenuTab portMenuTabs[] = {
    {TVGeneral,"System"}, {TVVideo,"Video"}, {TVAudio,"Audio"}, {TVInput,"Input"},
    {TVGameplay,"Gameplay"}, {TVModes,"Modes"}, {TVCheats,"Cheats"}, {TVSaves,"Editor"},
    {TVRando,"Rando"}, {TVTools,"Tools"}
};
int TVTabFor(const std::string& header, const std::string& section) {
    if (header=="Rando") return TVRando;
    if (header=="Settings") {
        if (section=="Graphics" || section=="Overlay") return TVVideo;
        if (section=="Controls" || section=="Controller HUD" || section=="Input Viewer") return TVInput;
        if (section=="iCloud") return TVSaves;
        if (section=="Audio") return TVAudio;
        if (section=="Presets") return TVModes;
        if (section=="Mod Menu") return TVMods;
        return TVGeneral;
    }
    if (header=="Enhancements") {
        if (section=="Graphics" || section=="HUD Editor" || section=="Cosmetic Editor") return TVVideo;
        if (section=="Camera") return TVInput;
        if (section=="Cheats") return TVCheats;
        if (section=="Difficulty Options") return TVModes;
        if (section=="Audio Editor") return TVAudio;
        if (section=="Time Splits") return TVTools;
        return TVGameplay;
    }
    return TVTools;
}


void TVWidgetControl(WidgetInfo& item, TVControl& c) {
    const char* key = item.cVar;
    auto commit = [&item,key]() {
        if (key && *key) {
            Ship::Context::GetRawInstance()->GetWindow()->GetGui()->SaveConsoleVariablesNextFrame();
            ShipInit::Init(key);
        }
        if (item.callback) item.callback(item);
    };
    if (item.type==WIDGET_CVAR_CHECKBOX || item.type==WIDGET_CHECKBOX) {
        auto* opt=static_cast<UIWidgets::CheckboxOptions*>(item.options.get());
        auto* ptr=item.type==WIDGET_CHECKBOX?std::get<bool*>(item.valuePointer):nullptr;
        if (!ptr && item.type==WIDGET_CHECKBOX) { c.row.disabled=true; return; }
        c.row.toggle=ptr ? *ptr : CVarGetInteger(key,opt->defaultValue)!=0;
        c.row.value=c.row.toggle?"On":"Off";
        c.choices={{0,"Off"},{1,"On"}};
        c.selection=c.row.toggle;
        c.apply=[=](int value) {
            if (ptr) *ptr=value!=0;
            else CVarSetInteger(key,value);
            commit();
        };
    } else if (item.type==WIDGET_CVAR_COMBOBOX || item.type==WIDGET_COMBOBOX) {
        auto* opt=static_cast<UIWidgets::ComboboxOptions*>(item.options.get());
        auto* ptr=item.type==WIDGET_COMBOBOX?std::get<int32_t*>(item.valuePointer):nullptr;
        if (!ptr && item.type==WIDGET_COMBOBOX) { c.row.disabled=true; return; }
        const int value=ptr?*ptr:CVarGetInteger(key,opt->defaultIndex);
        if (auto opts=std::get_if<UIWidgets::ComboMap_t>(&opt->comboVariant);opts && *opts) {
            for (auto& [id,label]:**opts) if (label && *label) c.choices.emplace_back(id,label);
            std::sort(c.choices.begin(),c.choices.end());
        } else if (auto vec=std::get_if<UIWidgets::ComboVec_t>(&opt->comboVariant);vec && *vec) {
            for (int i=0;i<(int)(*vec)->size();++i) if (auto label=(*vec)->at(i);label && *label)
                c.choices.emplace_back(i,label);
        }
        for (int i=0;i<(int)c.choices.size();++i) if (c.choices[i].first==value) c.selection=i;
        if (c.choices.empty()) { c.row.disabled=true;return; }
        c.row.value=c.choices[c.selection].second;
        c.apply=[=](int selected) {
            if (ptr) *ptr=selected;
            else CVarSetInteger(key,selected);
            commit();
        };
    } else if (item.type==WIDGET_CVAR_SLIDER_INT || item.type==WIDGET_SLIDER_INT) {
        auto* opt=static_cast<UIWidgets::IntSliderOptions*>(item.options.get());
        auto* ptr=item.type==WIDGET_SLIDER_INT?std::get<int32_t*>(item.valuePointer):nullptr;
        if (!ptr && item.type==WIDGET_SLIDER_INT) { c.row.disabled=true;return; }
        const int32_t v=ptr?*ptr:CVarGetInteger(key,opt->defaultValue);
        auto display=[=](TVSettings::Row& row, int32_t value) {
            row.value=std::to_string(value);
            row.range={std::to_string(opt->min),std::to_string(opt->max),
                       (double(value)-opt->min)/std::max(1.,double(opt->max)-opt->min)};
        };
        display(c.row,v);
        c.number=v;c.minimum=opt->min;c.maximum=opt->max;c.increment=opt->step;c.resetNumber=opt->defaultValue;c.showReset=opt->showResetButton;
        c.setNumber=[=](double selected){int32_t value=std::clamp<int32_t>(std::lround(selected),opt->min,opt->max);
            if(value==v)return;if(ptr)*ptr=value;else CVarSetInteger(key,value);commit();};
        c.adjust=[=](int step,TVSettings::Row& row) {
            int32_t value=(int32_t)std::clamp<int64_t>((int64_t)v+(int64_t)step*opt->step,opt->min,opt->max);
            if (value==v) return;
            if (ptr) *ptr=value;
            else CVarSetInteger(key,value);
            commit();
            display(row,value);
        };
    } else if (item.type==WIDGET_CVAR_SLIDER_FLOAT || item.type==WIDGET_SLIDER_FLOAT) {
        auto* opt=static_cast<UIWidgets::FloatSliderOptions*>(item.options.get());
        auto* ptr=item.type==WIDGET_SLIDER_FLOAT?std::get<float*>(item.valuePointer):nullptr;
        if (!ptr && item.type==WIDGET_SLIDER_FLOAT) { c.row.disabled=true;return; }
        const float v=ptr?*ptr:CVarGetFloat(key,opt->defaultValue);
        auto format=[=](float n) {
            return opt->isPercentage?fmt::format("{:.0f}%",n*100):fmt::format("{:.2f}",n);
        };
        auto display=[=](TVSettings::Row& row,float value) {
            row.value=format(value);
            row.range={format(opt->min),format(opt->max),
                       opt->max>opt->min?(value-opt->min)/(opt->max-opt->min):0.};
        };
        display(c.row,v);
        c.number=v;c.minimum=opt->min;c.maximum=opt->max;c.increment=opt->step;c.resetNumber=opt->defaultValue;c.showReset=opt->showResetButton;
        c.setNumber=[=](double selected){float value=std::clamp<float>(selected,opt->min,opt->max);
            if(value==v)return;if(ptr)*ptr=value;else CVarSetFloat(key,value);commit();};
        c.adjust=[=](int step,TVSettings::Row& row) {
            float value=std::clamp(v+step*opt->step,opt->min,opt->max);
            if (value==v) return;
            if (ptr) *ptr=value;
            else CVarSetFloat(key,value);
            commit();
            display(row,value);
        };
    } else if (item.type==WIDGET_CVAR_BTN_SELECTOR) {
        auto* opt=static_cast<UIWidgets::BtnSelectorOptions*>(item.options.get());
        const int mask=CVarGetInteger(key,opt->defaultValue);
        for (const auto& [name,bit]:UIWidgets::buttonMap) {
            if (!bit) continue;
            if (mask & bit) {
                if (!c.row.value.empty()) c.row.value+=" + ";
                c.row.value+=name;
            }
            c.options.push_back({name, (mask & bit)!=0, {"Off","On"}, [=](int enabled) {
                const int current=CVarGetInteger(key,opt->defaultValue);
                CVarSetInteger(key,enabled ? current|bit : current&~bit);
                commit();
            }});
        }
        if (c.row.value.empty()) c.row.value="None";
    } else if (item.type==WIDGET_BUTTON && item.callback) {
        c.action=[&item]{item.callback(item);};
        c.row.value="Select";
    } else {
        c.row.disabled=true;
        c.row.value="Classic only";
        c.row.help="Use General → Menu Style → Classic for this editor.";
    }
}
