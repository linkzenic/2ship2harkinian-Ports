#include "MobileGyro.h"
#include "MobileInputRules.h"

#if defined(__ANDROID__) || defined(__IOS__) || defined(__TVOS__)
#include <SDL.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cstdio>
#include <string>
#include <utility>
#include <vector>
#include <imgui.h>
#include <libultraship/bridge/consolevariablebridge.h>
#include <ship/Context.h>
#include <ship/controller/controldeck/ControlDeck.h>

namespace MobileGyro {
namespace {
struct Source {
    SDL_JoystickID instance;
    SDL_GameController* pad;
    std::string key;
    std::string name;
};
constexpr int Automatic = 0, Device = 1, Controller = 2;
constexpr const char* SavedMappingLabel = "Use saved gyro mapping";
std::array<std::atomic<int>, 4> picked{-1, -1, -1, -1};

std::string Prefix(uint8_t port) {
    return "gSettings.Gyro.Port" + std::to_string(port + 1);
}

std::string Key(SDL_GameController* pad) {
    char guid[33]{};
    SDL_JoystickGetGUIDString(SDL_JoystickGetGUID(SDL_GameControllerGetJoystick(pad)), guid, sizeof(guid));
    const char* serial = SDL_GameControllerGetSerial(pad);
    // A stable suffix for calibration keys, without saving a raw serial number.
    uint64_t hash = 14695981039346656037ULL;
    for (const unsigned char c : std::string(serial ? serial : "")) {
        hash = (hash ^ c) * 1099511628211ULL;
    }
    char suffix[17]{};
    snprintf(suffix, sizeof(suffix), "%016llx", static_cast<unsigned long long>(hash));
    return std::string(guid) + suffix;
}

std::vector<Source> Sources(uint8_t port) {
    const auto deck = Ship::Context::GetRawInstance()->GetControlDeck();
    std::vector<Source> items;
    for (auto [id, pad] : deck->GetConnectedPhysicalDeviceManager()->GetConnectedSDLGamepadsForPort(port)) {
        if (SDL_GameControllerGetType(pad) != SDL_CONTROLLER_TYPE_VIRTUAL &&
            SDL_GameControllerHasSensor(pad, SDL_SENSOR_GYRO)) {
            const char* name = SDL_GameControllerName(pad);
            items.push_back({id, pad, Key(pad), name ? name : "Controller"});
        }
    }
    std::sort(items.begin(), items.end(), [](const Source& a, const Source& b) { return a.instance < b.instance; });
    return items;
}

const Source* Resolve(uint8_t port, const std::string& prefix, const std::vector<Source>& sources) {
    return MobileInputRules::ResolveGyro(sources, CVarGetString((prefix + ".Controller").c_str(), ""),
                                       picked[port].load(), CVarGetInteger((prefix + ".Ambiguous").c_str(), 0));
}

SDL_Sensor* BuiltIn(uint8_t port) {
#if defined(__TVOS__)
    return nullptr;
#else
    if (port != 0) return nullptr;
    static SDL_Sensor* sensor = nullptr;
    if (sensor) return sensor;
    if (!(SDL_WasInit(SDL_INIT_SENSOR) & SDL_INIT_SENSOR) && SDL_InitSubSystem(SDL_INIT_SENSOR) != 0) return nullptr;
    for (int i = 0; i < SDL_NumSensors(); ++i) {
        if (SDL_SensorGetDeviceType(i) == SDL_SENSOR_GYRO && (sensor = SDL_SensorOpen(i))) break;
    }
    return sensor;
#endif
}

bool Sample(uint8_t port, int mode, const Source* selected, float& pitch, float& yaw) {
    float data[3]{};
    if (mode == Controller) {
        if (!selected || SDL_GameControllerSetSensorEnabled(selected->pad, SDL_SENSOR_GYRO, SDL_TRUE) != 0 ||
            SDL_GameControllerGetSensorData(selected->pad, SDL_SENSOR_GYRO, data, 3) != 0) return false;
    } else {
        auto* sensor = BuiltIn(port);
        if (!sensor) return false;
        SDL_SensorUpdate();
        if (SDL_SensorGetData(sensor, data, 3) != 0) return false;
        // Preserve 2 Ship's existing landscape orientation, including on iPhone.
        using MobileInputRules::Orientation;
        auto orientation = Orientation::Normal;
        switch (SDL_GetDisplayOrientation(0)) {
            case SDL_ORIENTATION_LANDSCAPE: orientation = Orientation::Landscape; break;
            case SDL_ORIENTATION_LANDSCAPE_FLIPPED: orientation = Orientation::LandscapeFlipped; break;
            case SDL_ORIENTATION_PORTRAIT_FLIPPED: orientation = Orientation::Inverted; break;
            default: break;
        }
        const auto [x, y] = MobileInputRules::OrientGyro(data[0], data[1], orientation);
        data[0] = x;
        data[1] = y;
    }
    pitch = data[0];
    yaw = data[1];
    return true;
}

std::string Calibration(const std::string& prefix, int mode, const Source* selected) {
    return mode == Device ? prefix + ".Device" : prefix + ".Sources." + (selected ? selected->key : "");
}

void Save() {
    Ship::Context::GetRawInstance()->GetConsoleVariables()->Save();
}
}

bool Read(uint8_t port, float& pitch, float& yaw) {
    const auto prefix = Prefix(port);
    const int mode = CVarGetInteger((prefix + ".Mode").c_str(), Automatic);
    if (!CVarGetInteger((prefix + ".Enabled").c_str(), 1)) {
        pitch = yaw = 0;
        return true;
    }
    if (mode != Device && mode != Controller) return false;
    pitch = yaw = 0;
    if (Ship::Context::GetRawInstance()->GetControlDeck()->GamepadGameInputBlocked()) return true;
    const auto sources = mode == Controller ? Sources(port) : std::vector<Source>{};
    const auto* selected = Resolve(port, prefix, sources);
    if (Sample(port, mode, selected, pitch, yaw)) {
        const auto key = Calibration(prefix, mode, selected);
        pitch = (pitch - CVarGetFloat((key + ".Pitch").c_str(), 0)) *
                std::clamp(CVarGetInteger((key + ".Vertical").c_str(), 100), 0, 300) / 100.0f;
        yaw = (yaw - CVarGetFloat((key + ".Yaw").c_str(), 0)) *
              std::clamp(CVarGetInteger((key + ".Horizontal").c_str(), 100), 0, 300) / 100.0f;
    }
    // An unavailable explicit source should never fall back to another device.
    return true;
}

void SetEnabled(uint8_t port,bool enabled) {
    CVarSetInteger((Prefix(port)+".Enabled").c_str(),enabled);
    Save();
}
void Recalibrate(uint8_t port) {
    const auto prefix=Prefix(port);
    const int mode=CVarGetInteger((prefix+".Mode").c_str(),Automatic);
    if(mode!=Device && mode!=Controller)return;
    const auto sources=Sources(port);
    const auto* selected=Resolve(port,prefix,sources);
    float pitch=0,yaw=0;
    if(!Sample(port,mode,selected,pitch,yaw))return;
    auto key=Calibration(prefix,mode,selected);
    CVarSetFloat((key+".Pitch").c_str(),pitch);
    CVarSetFloat((key+".Yaw").c_str(),yaw);
    Save();
}
Picker Options(uint8_t port) {
    Picker p{};
    const auto prefix=Prefix(port);
    p.enabled=CVarGetInteger((prefix+".Enabled").c_str(),1)!=0;
    const int mode=CVarGetInteger((prefix+".Mode").c_str(),Automatic);
    const auto sources=Sources(port);
    const auto* selected=Resolve(port,prefix,sources);
    const bool builtin=BuiltIn(port)!=nullptr;
    p.current=mode==Controller?(selected?selected->name:"Controller unavailable"):mode==Device?"Built-in gyro":SavedMappingLabel;
    p.labels.push_back(SavedMappingLabel);
    if(mode==Automatic)p.selected=0;
    if(builtin){p.labels.emplace_back("Built-in gyro");if(mode==Device)p.selected=1;}
    for(const auto& src:sources){
        const bool duplicate=std::count_if(sources.begin(),sources.end(),[&](const Source& s){return s.key==src.key;})>1;
        if(mode==Controller && selected==&src)p.selected=int(p.labels.size());
        p.labels.push_back(duplicate?src.name+" #"+std::to_string(&src-sources.data()+1):src.name);
    }
    p.calibrationAvailable=(mode==Device && builtin)||(mode==Controller && selected);
    if(p.calibrationAvailable)p.calibrationKey=Calibration(prefix,mode,selected);
    p.choose=[port,prefix,builtin,sources](int i){
        int target=Automatic;
        if(i==1 && builtin)target=Device;
        else if(i!=0){
            int j=i-1-int(builtin);
            if(j<0 || j>=int(sources.size()))return;
            auto live=Sources(port);
            const auto& src=sources[j];
            if(std::none_of(live.begin(),live.end(),[&](const Source& s){return s.instance==src.instance && s.key==src.key;}))return;
            picked[port].store(src.instance);
            CVarSetString((prefix+".Controller").c_str(),src.key.c_str());
            CVarSetInteger((prefix+".Ambiguous").c_str(),std::count_if(live.begin(),live.end(),[&](const Source& s){return s.key==src.key;})>1);
            target=Controller;
        }
        CVarSetInteger((prefix+".Mode").c_str(),target);
        Save();
    };
    return p;
}
bool Draw(uint8_t port) {
    auto p=Options(port);
    if(ImGui::Checkbox("Enable Gyro",&p.enabled))SetEnabled(port,p.enabled);
    if(!p.enabled)return true;
    if(ImGui::BeginCombo("Gyro Source",p.current.c_str())){
        for(int i=0;i<int(p.labels.size());++i){ImGui::PushID(i);if(ImGui::Selectable(p.labels[i].c_str(),p.selected==i))p.choose(i);ImGui::PopID();}
        ImGui::EndCombo();
    }
    const auto prefix=Prefix(port);
    const int mode=CVarGetInteger((prefix+".Mode").c_str(),Automatic);
    const auto sources=Sources(port);
    const auto* selected=Resolve(port,prefix,sources);
    if (mode == Automatic) return false;
    float pitch = 0, yaw = 0;
    if (!Sample(port, mode, selected, pitch, yaw)) {
        ImGui::TextUnformatted("The selected gyro is unavailable.");
        return true;
    }
    const auto key = Calibration(prefix, mode, selected);
    for (const auto& [axis, title] : {std::pair{"Horizontal", "Horizontal sensitivity"},
                                     std::pair{"Vertical", "Vertical sensitivity"}}) {
        const auto cvar = key + "." + axis;
        int sensitivity = CVarGetInteger(cvar.c_str(), 100);
        if (ImGui::SliderInt(title, &sensitivity, 0, 300, "%d%%")) {
            CVarSetInteger(cvar.c_str(), sensitivity);
            Save();
        }
    }
    if (ImGui::Button("Recalibrate Gyro")) {
        CVarSetFloat((key + ".Pitch").c_str(), pitch);
        CVarSetFloat((key + ".Yaw").c_str(), yaw);
        Save();
    }
    return true;
}
}
#else
bool MobileGyro::Read(uint8_t, float&, float&) { return false; }
bool MobileGyro::Draw(uint8_t) { return false; }
#endif
