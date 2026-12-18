#pragma once
// The game's settings on Linux: the rows of the GRAPHICS OPTIONS screen in the game's own pause menu
// (native_apt_menu.cpp asks this file for labels, values and changes), the settings file in the user data
// folder (the Windows launcher's INI format: key=value lines, unknown lines kept), the option values applied
// at start, the changes applied while the game runs, and a small on-screen overlay (FPS counter, the note
// below the settings screen).
#include <cstdint>
#include <filesystem>
#include <string>

namespace rex::ui {class ImGuiDialog; class ImGuiDrawer;}

namespace superman_returns::graphics::linux_settings {

inline constexpr int kRowCount = 14;  // the settings screen shows 14 rows (3 pages of 5; tools/graphics/native_graphics_apt.py --rows 14)

// Reads <user data>/settings.ini and sets the options for this start. Must run before the window is made
// (ReXApp::OnConfigurePaths). An option given on the command line (or as a REX_* environment variable) keeps
// that value for this start; the file wins over the runtime's own .toml.
void Configure(const std::filesystem::path& user_data_root);
// Writes what Configure found into the log (logging is not ready when Configure runs).
void LogStartup();

// Width of the picture handed to the screen (from the chosen resolution); 0 = not configured.
uint32_t OutputWidth();

// The settings screen of the pause menu. Fields as native_apt_menu.cpp: 0 chosen value (index), 1 value in
// use, 2 changeable, 3 label, 4 values separated by '|', 5 explanation. Returns false for unknown rows.
bool Query(int row, int field, int& number, std::string& text, bool& is_text);
// A change from the screen. Applies it at once where that is safe, saves the file. False = refused.
bool Change(int row, int value);
// The settings screen was opened (true) or closed.
void NoteScreenOpen(bool open);

// The screen's refresh rate as a fraction numerator/denominator Hz (SDL's current mode of the primary display; under
// gamescope the mode Xwayland made for the screen, e.g. 89.887 Hz for 90). Call on the UI thread (SDL video); false =
// not known.
bool QueryDisplayRefresh(uint32_t& numerator, uint32_t& denominator);
// The last refresh rate QueryDisplayRefresh found, rounded to whole Hz; 0 = not known yet. Any thread.
uint32_t LastDisplayRefreshHz();

// The overlay dialog (FPS counter, the note under the settings screen); owned by the app.
rex::ui::ImGuiDialog* InstallOverlay(rex::ui::ImGuiDrawer* drawer);

}  // namespace superman_returns::graphics::linux_settings
