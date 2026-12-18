#include "linux_settings.h"

#include "../aspect_mode.h"
#include "../frame_stats.h"
#include "../native_renderer/guest_render_scheduler_policy.h"

#include <SDL3/SDL.h>
#include <imgui.h>
#include <rex/cvar.h>
#include <rex/logging.h>
#include <rex/ui/imgui_dialog.h>

#include <algorithm>
#include <array>
#include <atomic>
#include <cctype>
#include <fstream>
#include <iterator>
#include <mutex>
#include <string_view>
#include <system_error>
#include <unistd.h>
#include <vector>

// The runtime defines "vsync" in its GPU module, which the Linux build does not link. Without this definition
// the Vulkan presenter and the frame pacing read VSync as off whatever the command line asks for.
REXCVAR_DEFINE_BOOL(vsync, true, "Superman Returns Native",
                    "VSync: present at the screen's refresh (true) or at once (false)");

namespace superman_returns::graphics::vulkan {
void SetFxaaActive(bool active);
enum class Upscaler : uint32_t;
void SetRenderScalePercent(uint32_t percent);
void SetUpscaler(Upscaler mode);
void SetFsrSharpness(uint32_t percent);
}

namespace superman_returns::graphics::linux_settings {
namespace {

enum Row {
  kResolution, kDisplayMode, kAspect, kHud, kFpsLimit, kVsync, kFxaa, kTextureFilter, kShadowQuality, kFpsCounter,
  kRenderScale, kUpscaler, kFsrSharpness, kMsaa
};
struct RowInfo {
  const char* label;
  const char* key;      // key in settings.ini (the Windows launcher's name where it has one)
  const char* option;   // the program option it sets at start ("" = none)
  bool restart;         // applies at the next start only
  bool soon;            // shown, not changeable yet
};
constexpr std::array<RowInfo, kRowCount> kRows{{
    {"RESOLUTION", "resolution", "window_width", true, false},
    {"DISPLAY MODE", "display_mode", "fullscreen", true, false},
    {"ASPECT RATIO", "aspect", "sr_aspect", true, false},
    {"HUD", "hud", "sr_hud_edges", false, false},
    {"FPS LIMIT", "fps_limit", "sr_native_fps_limit", false, false},
    {"VSYNC", "vsync", "vsync", false, false},
    {"FXAA", "antialiasing", "sr_native_fxaa", false, false},
    {"TEXTURE FILTER", "texture_filter", "sr_native_anisotropic_filtering", true, false},
    {"SHADOW QUALITY", "shadow_quality", "sr_native_shadow_quality", true, false},
    {"FPS COUNTER", "fps_counter", "", false, false},
    {"RENDER SCALE", "render_scale", "sr_native_render_scale", false, false},
    {"UPSCALER", "upscaler", "sr_native_upscaler", false, false},
    {"FSR 1 SHARPNESS", "fsr_sharpness", "sr_native_fsr_sharpness", false, false},
    {"MSAA", "msaa", "sr_native_scene_msaa", true, false},
}};
constexpr std::array<int, 6> kFpsValues{30, 45, 60, 90, 120, 0};
constexpr std::array<int, 5> kFilterValues{1, 2, 4, 8, 16};
// Shadow map size per cascade: LOW = the game's own 640x640, MEDIUM = 2x (1280x1280), HIGH = 4x (2560x2560).
constexpr std::array<int, 3> kShadowValues{1, 2, 4};
// Render scale in percent of the output picture (below 100 = upscaled, above 100 = supersampling), the upscaler
// below 100 (AMD FidelityFX FSR 1 or bilinear) and the FSR 1 sharpening (RCAS) in percent of AMD's maximum.
constexpr std::array<int, 8> kScaleValues{50, 67, 75, 85, 100, 125, 150, 200};
constexpr std::array<int, 6> kSharpnessValues{0, 20, 40, 60, 80, 100};
// MSAA of the 3D scene: samples per pixel (1 = off).
constexpr std::array<int, 3> kMsaaValues{1, 2, 4};
// Defaults = the Steam Deck: 1280x800 fullscreen, 16:10, the HUD at the screen edges, 30 FPS, VSync on, FXAA on,
// 16x anisotropic filtering, MEDIUM shadows, render scale 100 % (FSR 1 as the upscaler when it is lowered, sharpness
// 80 %), MSAA off.
constexpr std::array<int, kRowCount> kDefaults{0, 0, 0, 0, 0, 1, 1, 4, 1, 0, 4, 0, 4, 0};

struct State {
  std::mutex mutex;
  std::filesystem::path file;
  std::vector<std::string> resolutions{"1280x800", "1280x720", "1920x1080", "1920x1200", "2560x1440", "3840x2160"};
  std::array<int, kRowCount> chosen = kDefaults, running = kDefaults;
  std::array<bool, kRowCount> from_command_line{}, changed{};
  std::vector<std::string> notes;
  std::atomic<uint32_t> output_width{0};
  std::atomic<bool> fps_counter{false}, screen_open{false};
  std::atomic<int> page{0};  // the page the settings screen shows (it asks for the labels of a page's rows in order)
};
State& S() {
  static State state;
  return state;
}

std::string Lower(std::string_view text) {
  std::string out(text);
  for (auto& c : out) c = char(std::tolower(static_cast<unsigned char>(c)));
  return out;
}
std::string Upper(std::string_view text) {
  std::string out(text);
  for (auto& c : out) c = char(std::toupper(static_cast<unsigned char>(c)));
  return out;
}
std::string_view Trim(std::string_view s) {
  const auto first = s.find_first_not_of(" \t\r");
  if (first == s.npos) return {};
  return s.substr(first, s.find_last_not_of(" \t\r") - first + 1);
}
bool ParseSize(std::string_view text, int& width, int& height) {
  const auto x = Lower(text).find('x');
  if (x == std::string::npos) return false;
  try {
    width = std::stoi(std::string(text.substr(0, x)));
    height = std::stoi(std::string(text.substr(x + 1)));
  } catch (...) {
    return false;
  }
  return width >= 640 && width <= 7680 && height >= 360 && height <= 4320;
}
// Index of a resolution, added to the list when new.
int ResolutionIndex(State& s, int width, int height) {
  const std::string name = std::to_string(width) + "x" + std::to_string(height);
  for (size_t i = 0; i < s.resolutions.size(); ++i)
    if (s.resolutions[i] == name) return int(i);
  s.resolutions.push_back(name);
  return int(s.resolutions.size() - 1);
}

// The menu's value names; the INI keeps the launcher's spelling where it has one.
std::vector<std::string> Options(const State& s, int row) {
  switch (row) {
    case kResolution: {
      std::vector<std::string> out;
      for (const auto& r : s.resolutions) out.push_back(Upper(r));
      return out;
    }
    case kDisplayMode: return {"FULLSCREEN", "WINDOWED"};
    case kAspect: return {"16:10", "16:9"};
    case kHud: return {"SCREEN EDGES", "16:9 AREA"};
    case kFpsLimit: return {"30", "45", "60", "90", "120", "UNLIMITED"};
    case kShadowQuality: return {"LOW", "MEDIUM", "HIGH"};
    case kTextureFilter: return {"TRILINEAR", "2X", "4X", "8X", "16X"};
    case kVsync: case kFxaa: case kFpsCounter: return {"OFF", "ON"};
    case kRenderScale: {
      std::vector<std::string> out;
      for (int v : kScaleValues) out.push_back(std::to_string(v) + "%");
      return out;
    }
    case kUpscaler: return {"AMD FSR 1", "BILINEAR"};
    case kMsaa: return {"OFF", "2X", "4X"};
    case kFsrSharpness: {
      std::vector<std::string> out;
      for (int v : kSharpnessValues) out.push_back(v ? std::to_string(v) + "%" : "OFF");
      return out;
    }
    default: return {"COMING SOON"};
  }
}
std::string IniValue(const State& s, int row, int value) {
  switch (row) {
    case kResolution: return s.resolutions[size_t(value)];
    case kDisplayMode: return value ? "Windowed" : "Fullscreen";
    case kAspect: return value ? "16:9" : "16:10";
    case kHud: return value ? "16:9area" : "edges";
    case kFpsLimit: return std::to_string(kFpsValues[size_t(value)]);
    case kVsync: case kFpsCounter: return value ? "true" : "false";
    case kFxaa: return value ? "FXAA" : "Off";
    case kTextureFilter: return value ? "Anisotropic" + std::to_string(kFilterValues[size_t(value)]) + "x" : "Trilinear";
    case kShadowQuality: return std::to_string(kShadowValues[size_t(value)]);
    case kRenderScale: return std::to_string(kScaleValues[size_t(value)]);
    case kUpscaler: return value ? "bilinear" : "fsr1";
    case kFsrSharpness: return std::to_string(kSharpnessValues[size_t(value)]);
    case kMsaa: return std::to_string(kMsaaValues[size_t(value)]);
    default: return {};
  }
}
bool ParseIniValue(State& s, int row, std::string_view raw, int& value) {
  const std::string v = Lower(raw);
  switch (row) {
    case kResolution: {
      int w = 0, h = 0;
      if (!ParseSize(v, w, h)) return false;
      value = ResolutionIndex(s, w, h);
      return true;
    }
    case kDisplayMode:
      if (v == "fullscreen") value = 0;
      else if (v == "windowed") value = 1;
      else return false;
      return true;
    case kAspect:
      if (v == "16:10") value = 0;
      else if (v == "16:9") value = 1;
      else return false;
      return true;
    case kHud:
      if (v == "edges") value = 0;
      else if (v == "16:9area") value = 1;
      else return false;
      return true;
    case kFpsLimit:
      for (size_t i = 0; i < kFpsValues.size(); ++i)
        if (v == std::to_string(kFpsValues[i])) {value = int(i); return true;}
      return false;
    case kVsync: case kFpsCounter:
      if (v == "true") value = 1;
      else if (v == "false") value = 0;
      else return false;
      return true;
    case kFxaa:
      if (v == "fxaa") value = 1;
      else if (v == "off") value = 0;
      else return false;
      return true;
    case kTextureFilter:
      if (v == "trilinear") {value = 0; return true;}
      for (size_t i = 1; i < kFilterValues.size(); ++i)
        if (v == "anisotropic" + std::to_string(kFilterValues[i]) + "x") {value = int(i); return true;}
      return false;
    case kShadowQuality:
      for (size_t i = 0; i < kShadowValues.size(); ++i)
        if (v == std::to_string(kShadowValues[i])) {value = int(i); return true;}
      return false;
    case kRenderScale:
      for (size_t i = 0; i < kScaleValues.size(); ++i)
        if (v == std::to_string(kScaleValues[i])) {value = int(i); return true;}
      return false;
    case kUpscaler:
      if (v == "fsr1") value = 0;
      else if (v == "bilinear") value = 1;
      else return false;
      return true;
    case kFsrSharpness:
      for (size_t i = 0; i < kSharpnessValues.size(); ++i)
        if (v == std::to_string(kSharpnessValues[i])) {value = int(i); return true;}
      return false;
    case kMsaa:
      for (size_t i = 0; i < kMsaaValues.size(); ++i)
        if (v == std::to_string(kMsaaValues[i])) {value = int(i); return true;}
      return false;
    default: return false;
  }
}
// The value the program option holds now, as a row index (false when the option has a value the menu does
// not offer).
bool OptionIndex(State& s, int row, int& value) {
  switch (row) {
    case kResolution:
      value = ResolutionIndex(s, rex::cvar::Query<int32_t>("window_width"), rex::cvar::Query<int32_t>("window_height"));
      return true;
    case kDisplayMode: value = rex::cvar::Query<bool>("fullscreen") ? 0 : 1; return true;
    case kAspect: value = rex::cvar::Query<std::string>("sr_aspect") == "16:9" ? 1 : 0; return true;
    case kHud: value = rex::cvar::Query<bool>("sr_hud_edges") ? 0 : 1; return true;
    case kFpsLimit: {
      const int fps = rex::cvar::Query<int32_t>("sr_native_fps_limit");
      for (size_t i = 0; i < kFpsValues.size(); ++i) if (fps == kFpsValues[i]) {value = int(i); return true;}
      return false;
    }
    case kVsync: value = rex::cvar::Query<bool>("vsync"); return true;
    case kFxaa: value = rex::cvar::Query<bool>("sr_native_fxaa"); return true;
    case kTextureFilter: {
      const int af = rex::cvar::Query<int32_t>("sr_native_anisotropic_filtering");
      for (size_t i = 0; i < kFilterValues.size(); ++i) if (af == kFilterValues[i]) {value = int(i); return true;}
      return false;
    }
    case kShadowQuality: {
      const int quality = rex::cvar::Query<int32_t>("sr_native_shadow_quality");
      for (size_t i = 0; i < kShadowValues.size(); ++i) if (quality == kShadowValues[i]) {value = int(i); return true;}
      return false;
    }
    case kRenderScale: {
      const int percent = int(rex::cvar::Query<double>("sr_native_render_scale") * 100.0 + 0.5);
      for (size_t i = 0; i < kScaleValues.size(); ++i) if (percent == kScaleValues[i]) {value = int(i); return true;}
      return false;
    }
    case kUpscaler: {
      const auto mode = Lower(rex::cvar::Query<std::string>("sr_native_upscaler"));
      if (mode != "fsr1" && mode != "bilinear") return false;
      value = mode == "bilinear";
      return true;
    }
    case kFsrSharpness: {
      const int sharpness = rex::cvar::Query<int32_t>("sr_native_fsr_sharpness");
      for (size_t i = 0; i < kSharpnessValues.size(); ++i) if (sharpness == kSharpnessValues[i]) {value = int(i); return true;}
      return false;
    }
    case kMsaa: {
      const int samples = rex::cvar::Query<int32_t>("sr_native_scene_msaa");
      for (size_t i = 0; i < kMsaaValues.size(); ++i) if (samples == kMsaaValues[i]) {value = int(i); return true;}
      return false;
    }
    default: return false;
  }
}
void SetOption(State& s, int row, int value) {
  switch (row) {
    case kResolution: {
      int w = 1280, h = 800;
      ParseSize(s.resolutions[size_t(value)], w, h);
      rex::cvar::SetFlagByName("window_width", std::to_string(w));
      rex::cvar::SetFlagByName("window_height", std::to_string(h));
      break;
    }
    case kDisplayMode: rex::cvar::SetFlagByName("fullscreen", value ? "false" : "true"); break;
    case kAspect: rex::cvar::SetFlagByName("sr_aspect", value ? "16:9" : "16:10"); break;
    case kHud: rex::cvar::SetFlagByName("sr_hud_edges", value ? "false" : "true"); break;
    case kFpsLimit: rex::cvar::SetFlagByName("sr_native_fps_limit", std::to_string(kFpsValues[size_t(value)])); break;
    case kVsync: rex::cvar::SetFlagByName("vsync", value ? "true" : "false"); break;
    case kFxaa: rex::cvar::SetFlagByName("sr_native_fxaa", value ? "true" : "false"); break;
    case kTextureFilter:
      rex::cvar::SetFlagByName("sr_native_anisotropic_filtering", std::to_string(kFilterValues[size_t(value)]));
      break;
    case kShadowQuality:
      rex::cvar::SetFlagByName("sr_native_shadow_quality", std::to_string(kShadowValues[size_t(value)]));
      break;
    case kFpsCounter: s.fps_counter.store(value != 0); break;
    case kRenderScale: {
      const int percent = kScaleValues[size_t(value)];
      rex::cvar::SetFlagByName("sr_native_render_scale", std::to_string(percent / 100) + "." +
                                                          (percent % 100 < 10 ? "0" : "") + std::to_string(percent % 100));
      break;
    }
    case kUpscaler: rex::cvar::SetFlagByName("sr_native_upscaler", value ? "bilinear" : "fsr1"); break;
    case kFsrSharpness:
      rex::cvar::SetFlagByName("sr_native_fsr_sharpness", std::to_string(kSharpnessValues[size_t(value)]));
      break;
    case kMsaa: rex::cvar::SetFlagByName("sr_native_scene_msaa", std::to_string(kMsaaValues[size_t(value)])); break;
    default: break;
  }
}
// Given on the command line or as a REX_* environment variable: wins over the settings file for this start. A value
// from the runtime's .toml does not (its "Save to config" also stores values this file set, which would then
// freeze them).
bool GivenElsewhere(int row) {
  const auto given = [](const char* name) {
    const auto source = rex::cvar::GetFlagSource(name);
    return source == rex::cvar::Source::kEnvironment || source == rex::cvar::Source::kCommandLine;
  };
  if (row == kResolution) return given("window_width") || given("window_height");
  return *kRows[size_t(row)].option && given(kRows[size_t(row)].option);
}

std::string ReadFile(const std::filesystem::path& path) {
  std::error_code error;
  if (path.empty() || !std::filesystem::is_regular_file(path, error)) return {};
  if (std::filesystem::file_size(path, error) > 1024 * 1024 || error) return {};
  std::ifstream in(path, std::ios::binary);
  return in ? std::string(std::istreambuf_iterator<char>(in), {}) : std::string{};
}
// Rewrites the file: the menu's keys get their values, every other line stays as it was (the Windows
// launcher's keys, comments). A key given on the command line and not changed in the menu keeps its line.
bool Save(State& s) {
  if (s.file.empty()) return false;
  const std::string old = ReadFile(s.file);
  std::array<bool, kRowCount> wanted{}, written{};
  for (int row = 0; row < kRowCount; ++row)
    wanted[size_t(row)] = *kRows[size_t(row)].key && (!s.from_command_line[size_t(row)] || s.changed[size_t(row)]);
  std::string out;
  if (old.empty()) out = "# Superman Returns settings (written by the in-game GRAPHICS OPTIONS screen)\n";
  std::string_view rest = old;
  while (!rest.empty()) {
    const auto end = rest.find('\n');
    const std::string_view raw = rest.substr(0, end);
    rest = end == rest.npos ? std::string_view{} : rest.substr(end + 1);
    const auto line = Trim(raw);
    const auto equal = line.find('=');
    const std::string key = equal == line.npos ? std::string{} : Lower(Trim(line.substr(0, equal)));
    int row = 0;
    while (row < kRowCount && (key.empty() || key != kRows[size_t(row)].key)) ++row;
    if (row < kRowCount && wanted[size_t(row)]) {
      if (!written[size_t(row)])
        out += std::string(kRows[size_t(row)].key) + "=" + IniValue(s, row, s.chosen[size_t(row)]) + "\n";
      written[size_t(row)] = true;
      continue;
    }
    out.append(raw.data(), raw.size());
    out += '\n';
  }
  for (int row = 0; row < kRowCount; ++row)
    if (wanted[size_t(row)] && !written[size_t(row)])
      out += std::string(kRows[size_t(row)].key) + "=" + IniValue(s, row, s.chosen[size_t(row)]) + "\n";
  std::error_code error;
  std::filesystem::create_directories(s.file.parent_path(), error);
  auto temporary = s.file;
  temporary += ".tmp." + std::to_string(getpid());
  {
    std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
    file.write(out.data(), std::streamsize(out.size()));
    if (!file) {std::filesystem::remove(temporary, error); return false;}
  }
  std::filesystem::rename(temporary, s.file, error);
  if (error) {std::filesystem::remove(temporary, error); return false;}
  return true;
}

void UpdateOutputWidth(State& s) {
  int w = 1280, h = 800;
  if (ParseSize(s.resolutions[size_t(s.running[kResolution])], w, h)) s.output_width.store(uint32_t(w));
}

}  // namespace

void Configure(const std::filesystem::path& user_data_root) {
  auto& s = S();
  std::lock_guard lock(s.mutex);
  auto root = user_data_root;
  if (root.empty()) root = rex::cvar::Query<std::string>("user_data_root");
  if (!root.empty()) s.file = root / "settings.ini";
  const std::string text = ReadFile(s.file);
  std::array<bool, kRowCount> in_file{};
  std::string_view rest = text;
  while (!rest.empty()) {
    const auto end = rest.find('\n');
    const auto line = Trim(rest.substr(0, end));
    rest = end == rest.npos ? std::string_view{} : rest.substr(end + 1);
    if (line.empty() || line.front() == '#' || line.front() == ';') continue;
    const auto equal = line.find('=');
    if (equal == line.npos) continue;
    const std::string key = Lower(Trim(line.substr(0, equal)));
    for (int row = 0; row < kRowCount; ++row) {
      if (!*kRows[size_t(row)].key || key != kRows[size_t(row)].key || in_file[size_t(row)]) continue;
      int value = 0;
      if (ParseIniValue(s, row, Trim(line.substr(equal + 1)), value)) {
        s.chosen[size_t(row)] = value;
        in_file[size_t(row)] = true;
      } else {
        s.notes.push_back("settings: ignored " + key + "=" + std::string(Trim(line.substr(equal + 1))) +
                          " (not a value the menu offers)");
      }
    }
  }
  for (int row = 0; row < kRowCount; ++row) {
    if (kRows[size_t(row)].soon) continue;
    int value = s.chosen[size_t(row)];
    if (GivenElsewhere(row)) {
      s.from_command_line[size_t(row)] = true;
      if (OptionIndex(s, row, value)) {
        s.chosen[size_t(row)] = value;
        s.notes.push_back(std::string("settings: ") + kRows[size_t(row)].key + "=" + IniValue(s, row, value) +
                          " from the command line (overrides the settings file for this start)");
      } else {
        s.notes.push_back(std::string("settings: ") + kRows[size_t(row)].key +
                          " from the command line, a value the menu does not offer: kept");
      }
      continue;
    }
    SetOption(s, row, value);
  }
  s.running = s.chosen;
  UpdateOutputWidth(s);
  std::string summary = "settings: " + (s.file.empty() ? std::string("no user data folder, defaults") :
                                        s.file.string() + (text.empty() ? " (not there yet: defaults)" : ""));
  for (int row = 0; row < kRowCount; ++row)
    if (*kRows[size_t(row)].key) summary += std::string(" ") + kRows[size_t(row)].key + "=" + IniValue(s, row, s.chosen[size_t(row)]);
  s.notes.insert(s.notes.begin(), summary);
}

void LogStartup() {
  auto& s = S();
  std::lock_guard lock(s.mutex);
  for (const auto& note : s.notes) REXLOG_INFO("{}", note);
  s.notes.clear();
}

uint32_t OutputWidth() { return S().output_width.load(); }

bool Query(int row, int field, int& number, std::string& text, bool& is_text) {
  if (row < 0 || row >= kRowCount) return false;
  auto& s = S();
  std::lock_guard lock(s.mutex);
  const auto& info = kRows[size_t(row)];
  is_text = field >= 3;
  switch (field) {
    case 0: number = info.soon ? 0 : s.chosen[size_t(row)]; return true;
    case 1: number = info.soon ? 0 : s.running[size_t(row)]; return true;
    case 2: number = !info.soon; return true;
    case 3:
      if (row % 5 == 0) s.page.store(row / 5);
      text = std::string(info.label) + (info.restart ? " *" : "");
      return true;
    case 4: {
      text.clear();
      for (const auto& option : Options(s, row)) text += (text.empty() ? "" : "|") + option;
      return true;
    }
    case 5:
      text = info.soon ? "Coming soon" : row == kHud ? "16:10 only: the HUD at the real top and bottom of the screen or "
                                                      "inside the 16:9 area like the menus; applies at once"
             : row == kShadowQuality ? "Size of the sun's shadow maps: LOW = the game's own 640x640, MEDIUM = 1280x1280, "
                                       "HIGH = 2560x2560 (finer shadow edges); applies after a restart"
             : row == kRenderScale ? "Size of the 3D picture: below 100% it is drawn smaller and upscaled (faster), above "
                                     "100% larger and scaled down (supersampling); the HUD stays sharp; applies at once"
             : row == kUpscaler ? "How a render scale below 100% is brought to the screen: AMD FSR 1 (sharper edges) or "
                                  "bilinear; applies at once"
             : row == kFsrSharpness ? "AMD FSR 1 sharpening (RCAS) after the upscale; OFF = none; applies at once"
             : row == kMsaa ? "Multisample antialiasing of the 3D picture: smoother edges of buildings and Superman; "
                              "costs GPU time (4X more than 2X); the HUD is not affected; applies after a restart"
             : info.restart ? "Applies after a restart" : "Applies at once";
      return true;
    default: is_text = false; return false;
  }
}

bool Change(int row, int value) {
  if (row < 0 || row >= kRowCount) return false;
  auto& s = S();
  std::lock_guard lock(s.mutex);
  const auto& info = kRows[size_t(row)];
  if (info.soon || value < 0 || value >= int(Options(s, row).size())) return false;
  if (s.chosen[size_t(row)] == value) return true;
  s.chosen[size_t(row)] = value;
  s.changed[size_t(row)] = true;
  if (!info.restart) {
    s.running[size_t(row)] = value;
    SetOption(s, row, value);
    if (row == kFpsLimit) superman_returns::native::SetGuestRenderSchedulerTarget(kFpsValues[size_t(value)]);
    if (row == kFxaa) superman_returns::graphics::vulkan::SetFxaaActive(value != 0);
    // The renderer takes these at its next frame.
    if (row == kRenderScale) superman_returns::graphics::vulkan::SetRenderScalePercent(uint32_t(kScaleValues[size_t(value)]));
    if (row == kUpscaler) superman_returns::graphics::vulkan::SetUpscaler(superman_returns::graphics::vulkan::Upscaler(value));
    if (row == kFsrSharpness) superman_returns::graphics::vulkan::SetFsrSharpness(uint32_t(kSharpnessValues[size_t(value)]));
  }
  const bool saved = Save(s);
  REXLOG_INFO("settings: {}={} ({}){}", info.key, IniValue(s, row, value),
              info.restart ? "applies after a restart" : "applied at once",
              saved ? ", saved to " + s.file.string() : ", NOT saved");
  return true;
}

void NoteScreenOpen(bool open) { S().screen_open.store(open); }

namespace {
std::atomic<uint32_t> last_refresh_hz{0};
}  // namespace

bool QueryDisplayRefresh(uint32_t& numerator, uint32_t& denominator) {
  const SDL_DisplayID display = SDL_GetPrimaryDisplay();
  const SDL_DisplayMode* mode = display ? SDL_GetCurrentDisplayMode(display) : nullptr;
  if (!mode) return false;
  if (mode->refresh_rate_numerator > 0 && mode->refresh_rate_denominator > 0) {
    numerator = uint32_t(mode->refresh_rate_numerator);
    denominator = uint32_t(mode->refresh_rate_denominator);
  } else if (mode->refresh_rate >= 1.0f) {
    numerator = uint32_t(mode->refresh_rate * 1000.0f + 0.5f);
    denominator = 1000;
  } else {
    return false;
  }
  if (numerator < 24 * denominator || numerator > 1000 * denominator) return false;
  last_refresh_hz.store((numerator + denominator / 2) / denominator, std::memory_order_relaxed);
  return true;
}

uint32_t LastDisplayRefreshHz() { return last_refresh_hz.load(std::memory_order_relaxed); }

namespace {
// FPS counter (top left) and, under the settings screen, the note on the rows marked '*'.
class Overlay final : public rex::ui::ImGuiDialog {
 public:
  explicit Overlay(rex::ui::ImGuiDrawer* drawer) : ImGuiDialog(drawer) {}

 protected:
  void OnDraw(ImGuiIO& io) override {
    if (!screen_checked_) {
      // The screen's own size, offered as a resolution when it is not in the list (UI thread: SDL video).
      screen_checked_ = true;
      if (const SDL_DisplayID display = SDL_GetPrimaryDisplay()) {
        if (const SDL_DisplayMode* mode = SDL_GetDesktopDisplayMode(display); mode && mode->w > 0 && mode->h > 0) {
          auto& s = S();
          std::lock_guard lock(s.mutex);
          ResolutionIndex(s, mode->w, mode->h);
          REXLOG_INFO("settings: screen {}x{}", mode->w, mode->h);
        }
      }
    }
    const float scale = std::max(1.0f, io.DisplaySize.y / 400.0f);
    constexpr auto kFlags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs |
                            ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoSavedSettings |
                            ImGuiWindowFlags_NoFocusOnAppearing | ImGuiWindowFlags_NoNav;
    // The game's picture (16:10 or 16:9) fills the window's width or height; its 2D layer is a 16:9 box in its
    // middle.
    const float picture_aspect = aspect::Wide() ? 1.6f : 16.0f / 9.0f;
    const float picture_w = std::min(io.DisplaySize.x, io.DisplaySize.y * picture_aspect);
    const float picture_h = picture_w / picture_aspect;
    const float picture_x = (io.DisplaySize.x - picture_w) * 0.5f, picture_y = (io.DisplaySize.y - picture_h) * 0.5f;
    if (S().fps_counter.load()) {
      const auto stats = SampleGuestFrameStats();
      ImGui::SetNextWindowPos(ImVec2(picture_x + picture_w * 0.012f, picture_y + picture_h * 0.015f));
      ImGui::SetNextWindowBgAlpha(0.55f);
      ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
      if (ImGui::Begin("##sr_fps_counter", nullptr, kFlags)) {
        ImGui::SetWindowFontScale(scale);
        ImGui::Text("%.0f FPS", stats.fps);
      }
      ImGui::End();
      ImGui::PopStyleVar();
    }
    if (S().screen_open.load()) {
      // The note sits under the last row of the settings screen, at the game's own column.
      const float box_h = picture_w * 9.0f / 16.0f;
      const float box_x = picture_x, box_y = (io.DisplaySize.y - box_h) * 0.5f;
      const auto at = [&](float x, float y) {return ImVec2(box_x + x * picture_w / 1280.0f, box_y + y * box_h / 720.0f);};
      ImGui::SetNextWindowPos(at(325.0f, 528.0f));
      ImGui::SetNextWindowBgAlpha(0.0f);
      ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
      if (ImGui::Begin("##sr_settings_note", nullptr, kFlags)) {
        ImGui::SetWindowFontScale(std::max(1.0f, box_h / 720.0f * 1.5f));
        ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.81f, 0.84f, 0.89f, 1.0f));
        ImGui::TextUnformatted("*  APPLIES AFTER A RESTART");
        ImGui::TextUnformatted("CHANGES ARE SAVED AT ONCE");
        ImGui::PopStyleColor();
      }
      ImGui::End();
      ImGui::PopStyleVar();
      // The "coming soon" lines are greyed: a veil in the panel's colour over their label and value (the
      // screen's rows sit 33 units apart from y 265 in the game's 1280x720 layout).
      const int page = S().page.load();
      auto* draw = ImGui::GetForegroundDrawList();
      for (int slot = 0; slot < 5; ++slot) {
        const int row = page * 5 + slot;
        if (row >= kRowCount || !kRows[size_t(row)].soon) continue;
        const float y = 265.0f + 33.0f * float(slot);
        draw->AddRectFilled(at(250.0f, y - 14.0f), at(1030.0f, y + 14.0f), IM_COL32(3, 19, 49, 150));
      }
    }
  }

 private:
  bool screen_checked_ = false;
};
}  // namespace

rex::ui::ImGuiDialog* InstallOverlay(rex::ui::ImGuiDrawer* drawer) {
  return drawer ? new Overlay(drawer) : nullptr;
}

}  // namespace superman_returns::graphics::linux_settings
