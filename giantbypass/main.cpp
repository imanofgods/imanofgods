#include <iostream>
#include <Windows.h>
#include <dwmapi.h>
#include <mmsystem.h>
#include <memory>
#include "overlay/overlay.h"
#include "features/esp.h"
#include "imgui/imgui.h"
#include "imgui/imgui_impl_dx11.h"
#include "features/aim_assist.h"

#include <fstream>
#include <sstream>
#include <codecvt>
#include <locale>
#include <shlobj.h>
#include <shellapi.h>

#pragma comment(lib, "dwmapi.lib")
#pragma comment(lib, "winmm.lib")
#pragma warning(disable: 4995)
#pragma warning(disable: 4996)

bool show_menu = false;
bool menu_initialized = false;

std::unique_ptr<ActorLoopClass> ActorLoop = std::make_unique<ActorLoopClass>();
std::unique_ptr<Overlay> OverlayInstance = std::make_unique<Overlay>();
std::unique_ptr<AimAssist> AimAssistInstance = std::make_unique<AimAssist>();

bool config_exported = false;
bool config_imported = false;
std::string config_status = "Ready";

bool show_esp = true;
bool show_names = true;
bool show_box = true;
float esp_color[3] = { 0.0f, 1.0f, 0.0f };
float max_distance = 500.0f;
float box_thickness = 1.5f;
bool fill_box = false;
float fill_color[4] = { 0.0f, 0.0f, 0.0f, 0.2f };

void SaveConfigToClipboard(const std::string& text) {
    if (OpenClipboard(NULL)) {
        EmptyClipboard();
        HGLOBAL hGlobal = GlobalAlloc(GMEM_MOVEABLE, text.size() + 1);
        if (hGlobal) {
            char* pGlobal = (char*)GlobalLock(hGlobal);
            strcpy_s(pGlobal, text.size() + 1, text.c_str());
            GlobalUnlock(hGlobal);
            SetClipboardData(CF_TEXT, hGlobal);
        }
        CloseClipboard();
        config_status = "Config copied to clipboard!";
    }
    else {
        config_status = "Failed to open clipboard";
    }
}

std::string LoadConfigFromClipboard() {
    std::string result;
    if (OpenClipboard(NULL)) {
        HANDLE hData = GetClipboardData(CF_TEXT);
        if (hData) {
            char* pszText = (char*)GlobalLock(hData);
            if (pszText) {
                result = pszText;
                GlobalUnlock(hData);
            }
        }
        CloseClipboard();
        config_status = "Config loaded from clipboard!";
    }
    else {
        config_status = "Failed to open clipboard";
    }
    return result;
}

std::string CreateDefaultConfig() {
    std::string config;

    config += "[ESP]\n";
    config += "enabled=1\n";
    config += "show_names=1\n";
    config += "show_box=1\n";
    config += "color_r=0.0\n";
    config += "color_g=1.0\n";
    config += "color_b=0.0\n";
    config += "max_distance=1000.0\n";
    config += "box_thickness=1.5\n";
    config += "fill_box=0\n";
    config += "fill_color_r=0.0\n";
    config += "fill_color_g=0.0\n";
    config += "fill_color_b=0.0\n";
    config += "fill_color_a=0.2\n";

    config += "\n[AIM]\n";
    config += "enabled=1\n";
    config += "activation_key=5\n";
    config += "smooth_aim=1\n";
    config += "smoothness=3.0\n";
    config += "aim_speed=1.0\n";
    config += "aim_at_head=1\n";
    config += "max_distance=0.0\n";
    config += "fov=5.0\n";
    config += "show_fov_circle=1\n";
    config += "target_lock=0\n";
    config += "silent_aim=0\n";

    return config;
}

int main()
{
    if (!ActorLoop->Initialize())
    {
        std::cout << "Failed to initialize ESP - make sure Roblox is running" << std::endl;
        std::cin.get();
        return 1;
    }

    if (!AimAssistInstance->Initialize(ActorLoop.get()))
    {
        std::cout << "Failed to initialize Aim Assist" << std::endl;
    }

    if (!OverlayInstance->Initialize())
    {
        std::cout << "Failed to initialize overlay - check DirectX support" << std::endl;
        std::cin.get();
        return 1;
    }

    HWND roblox_window = FindWindowA(NULL, "Roblox");
    if (!roblox_window) roblox_window = FindWindowA(NULL, "Roblox Player");

    while (OverlayInstance->IsRunning())
    {
        OverlayInstance->BeginFrame();

        HWND active_window = GetForegroundWindow();
        HWND our_window = OverlayInstance->GetWindowHandle();
        bool roblox_is_active = (active_window == roblox_window);
        bool we_have_focus = (active_window == our_window);

        if (roblox_is_active && (GetAsyncKeyState(VK_DELETE) & 1))
        {
            show_menu = !show_menu;

            if (show_menu)
            {
                OverlayInstance->SetClickThrough(false);
                SetWindowPos(our_window, HWND_TOPMOST, 0, 0, 0, 0,
                    SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
                if (!menu_initialized) menu_initialized = true;
            }
            else
            {
                OverlayInstance->SetClickThrough(true);
            }
        }

        if (show_menu && roblox_is_active)
        {
            POINT mouse_pos;
            GetCursorPos(&mouse_pos);
            RECT window_rect;
            GetWindowRect(our_window, &window_rect);
            bool mouse_in_window = PtInRect(&window_rect, mouse_pos);

            if ((GetAsyncKeyState(VK_LBUTTON) & 0x8000) && !mouse_in_window)
            {
                show_menu = false;
                OverlayInstance->SetClickThrough(true);
            }
        }

        if (show_menu)
        {
            ImGuiIO& io = ImGui::GetIO();
            io.WantCaptureMouse = true;
            io.WantCaptureKeyboard = false;
            io.MouseDrawCursor = false;

            int screen_width = GetSystemMetrics(SM_CXSCREEN);
            int screen_height = GetSystemMetrics(SM_CYSCREEN);

            ImGui::SetNextWindowPos(ImVec2(
                static_cast<float>(screen_width) / 2.0f - 200.0f,
                static_cast<float>(screen_height) / 2.0f - 150.0f
            ));
            ImGui::SetNextWindowSize(ImVec2(400.0f, 300.0f));

            ImGui::Begin("Private", nullptr,
                ImGuiWindowFlags_NoCollapse |
                ImGuiWindowFlags_NoMove |
                ImGuiWindowFlags_NoResize |
                ImGuiWindowFlags_NoSavedSettings |
                ImGuiWindowFlags_NoFocusOnAppearing);

            ImGui::TextColored(ImVec4(0, 1, 0, 1), "Private Cheat v1.0");
            ImGui::Separator();

            if (ImGui::CollapsingHeader("ESP Settings", ImGuiTreeNodeFlags_DefaultOpen))
            {
                ImGui::Checkbox("Enable ESP", &show_esp);
                ImGui::Checkbox("Show Names", &show_names);
                ImGui::Checkbox("Show 2D Box", &show_box);
                ImGui::ColorEdit3("ESP Color", esp_color);
                ImGui::SliderFloat("Max Distance", &max_distance, 50.0f, 2000.0f, "%.0f units");
                ImGui::SliderFloat("Box Thickness", &box_thickness, 0.5f, 5.0f, "%.1f");
                ImGui::Checkbox("Fill Box", &fill_box);

                if (fill_box)
                {
                    ImGui::ColorEdit4("Fill Color", fill_color);
                }

                ESPSettings current_settings;
                current_settings.enabled = show_esp;
                current_settings.show_names = show_names;
                current_settings.show_box = show_box;
                current_settings.color = ImColor(esp_color[0], esp_color[1], esp_color[2], 1.0f);
                current_settings.max_distance = max_distance;
                current_settings.box_thickness = box_thickness;
                current_settings.fill_box = fill_box;

                if (fill_box)
                {
                    current_settings.fill_color = ImColor(fill_color[0], fill_color[1],
                        fill_color[2], fill_color[3]);
                }

                ActorLoop->SetESPSettings(current_settings);
            }

            if (ImGui::CollapsingHeader("Aim Assist", ImGuiTreeNodeFlags_DefaultOpen))
            {
                AimAssistInstance->RenderSettings();

                ImGui::Separator();
                ImGui::TextColored(ImVec4(1, 1, 0, 1), "Debug Info:");

                static auto& players = ActorLoop->GetPlayersRef();

                if (AimAssistInstance->GetSettings().enabled &&
                    AimAssistInstance->GetCurrentTarget().valid) {
                    auto& target = AimAssistInstance->GetCurrentTarget();
                    ImGui::Text("Current Target: %s", target.name.c_str());

                    if (ImGui::Button("Force Aim Test")) {
                        AimAssistInstance->Update();
                    }
                }

                ImGui::Text("Players in range: %d", players.size());
            }

            if (ImGui::CollapsingHeader("Configuration System"))
            {
                ImGui::TextColored(ImVec4(0, 1, 1, 1), "Config Status: %s", config_status.c_str());

                ImGui::Separator();
                ImGui::Text("Export current settings to clipboard:");
                if (ImGui::Button("Export Config")) {
                    std::string config;

                    ESPSettings& esp_settings = ActorLoop->GetESPSettings();
                    config += "[ESP]\n";
                    config += "enabled=" + std::to_string(esp_settings.enabled) + "\n";
                    config += "show_names=" + std::to_string(esp_settings.show_names) + "\n";
                    config += "show_box=" + std::to_string(esp_settings.show_box) + "\n";
                    config += "color_r=" + std::to_string(esp_settings.color.Value.x) + "\n";
                    config += "color_g=" + std::to_string(esp_settings.color.Value.y) + "\n";
                    config += "color_b=" + std::to_string(esp_settings.color.Value.z) + "\n";
                    config += "max_distance=" + std::to_string(esp_settings.max_distance) + "\n";
                    config += "box_thickness=" + std::to_string(esp_settings.box_thickness) + "\n";
                    config += "fill_box=" + std::to_string(esp_settings.fill_box) + "\n";
                    config += "fill_color_r=" + std::to_string(esp_settings.fill_color.Value.x) + "\n";
                    config += "fill_color_g=" + std::to_string(esp_settings.fill_color.Value.y) + "\n";
                    config += "fill_color_b=" + std::to_string(esp_settings.fill_color.Value.z) + "\n";
                    config += "fill_color_a=" + std::to_string(esp_settings.fill_color.Value.w) + "\n";

                    AimAssist::Settings& aim_settings = AimAssistInstance->GetSettings();
                    config += "\n[AIM]\n";
                    config += "enabled=" + std::to_string(aim_settings.enabled) + "\n";
                    config += "activation_key=" + std::to_string(aim_settings.activation_key) + "\n";
                    config += "smooth_aim=" + std::to_string(aim_settings.smooth_aim) + "\n";
                    config += "smoothness=" + std::to_string(aim_settings.smoothness) + "\n";
                    config += "aim_speed=" + std::to_string(aim_settings.aim_speed) + "\n";
                    config += "aim_at_head=" + std::to_string(aim_settings.aim_at_head) + "\n";
                    config += "max_distance=" + std::to_string(aim_settings.max_distance) + "\n";
                    config += "fov=" + std::to_string(aim_settings.fov) + "\n";
                    config += "show_fov_circle=" + std::to_string(aim_settings.show_fov_circle) + "\n";
                    config += "target_lock=" + std::to_string(aim_settings.target_lock) + "\n";
                    config += "silent_aim=" + std::to_string(aim_settings.silent_aim) + "\n";

                    SaveConfigToClipboard(config);
                    config_exported = true;
                }

                ImGui::SameLine();
                ImGui::Text("(Copies to clipboard as text)");

                ImGui::Separator();
                ImGui::Text("Import settings from clipboard:");
                if (ImGui::Button("Import Config")) {
                    std::string config_data = LoadConfigFromClipboard();

                    if (!config_data.empty()) {
                        std::istringstream stream(config_data);
                        std::string line;
                        std::string current_section;

                        ESPSettings new_esp_settings = ActorLoop->GetESPSettings();
                        AimAssist::Settings& aim_settings_ref = AimAssistInstance->GetSettings();

                        while (std::getline(stream, line)) {
                            line.erase(std::remove_if(line.begin(), line.end(), ::isspace), line.end());

                            if (line.empty()) continue;

                            if (line[0] == '[' && line[line.length() - 1] == ']') {
                                current_section = line.substr(1, line.length() - 2);
                                continue;
                            }

                            size_t equals_pos = line.find('=');
                            if (equals_pos != std::string::npos) {
                                std::string key = line.substr(0, equals_pos);
                                std::string value = line.substr(equals_pos + 1);

                                try {
                                    if (current_section == "ESP") {
                                        if (key == "enabled") {
                                            new_esp_settings.enabled = std::stoi(value);
                                            show_esp = new_esp_settings.enabled;
                                        }
                                        else if (key == "show_names") {
                                            new_esp_settings.show_names = std::stoi(value);
                                            show_names = new_esp_settings.show_names;
                                        }
                                        else if (key == "show_box") {
                                            new_esp_settings.show_box = std::stoi(value);
                                            show_box = new_esp_settings.show_box;
                                        }
                                        else if (key == "color_r") {
                                            new_esp_settings.color.Value.x = std::stof(value);
                                            esp_color[0] = new_esp_settings.color.Value.x;
                                        }
                                        else if (key == "color_g") {
                                            new_esp_settings.color.Value.y = std::stof(value);
                                            esp_color[1] = new_esp_settings.color.Value.y;
                                        }
                                        else if (key == "color_b") {
                                            new_esp_settings.color.Value.z = std::stof(value);
                                            esp_color[2] = new_esp_settings.color.Value.z;
                                        }
                                        else if (key == "max_distance") {
                                            new_esp_settings.max_distance = std::stof(value);
                                            max_distance = new_esp_settings.max_distance;
                                        }
                                        else if (key == "box_thickness") {
                                            new_esp_settings.box_thickness = std::stof(value);
                                            box_thickness = new_esp_settings.box_thickness;
                                        }
                                        else if (key == "fill_box") {
                                            new_esp_settings.fill_box = std::stoi(value);
                                            fill_box = new_esp_settings.fill_box;
                                        }
                                        else if (key == "fill_color_r") {
                                            new_esp_settings.fill_color.Value.x = std::stof(value);
                                            fill_color[0] = new_esp_settings.fill_color.Value.x;
                                        }
                                        else if (key == "fill_color_g") {
                                            new_esp_settings.fill_color.Value.y = std::stof(value);
                                            fill_color[1] = new_esp_settings.fill_color.Value.y;
                                        }
                                        else if (key == "fill_color_b") {
                                            new_esp_settings.fill_color.Value.z = std::stof(value);
                                            fill_color[2] = new_esp_settings.fill_color.Value.z;
                                        }
                                        else if (key == "fill_color_a") {
                                            new_esp_settings.fill_color.Value.w = std::stof(value);
                                            fill_color[3] = new_esp_settings.fill_color.Value.w;
                                        }
                                    }
                                    else if (current_section == "AIM") {
                                        if (key == "enabled") aim_settings_ref.enabled = std::stoi(value);
                                        else if (key == "activation_key") aim_settings_ref.activation_key = std::stoi(value);
                                        else if (key == "smooth_aim") aim_settings_ref.smooth_aim = std::stoi(value);
                                        else if (key == "smoothness") aim_settings_ref.smoothness = std::stof(value);
                                        else if (key == "aim_speed") aim_settings_ref.aim_speed = std::stof(value);
                                        else if (key == "aim_at_head") aim_settings_ref.aim_at_head = std::stoi(value);
                                        else if (key == "max_distance") aim_settings_ref.max_distance = std::stof(value);
                                        else if (key == "fov") aim_settings_ref.fov = std::stof(value);
                                        else if (key == "show_fov_circle") aim_settings_ref.show_fov_circle = std::stoi(value);
                                        else if (key == "target_lock") {
                                            aim_settings_ref.target_lock = std::stoi(value);
                                            if (!aim_settings_ref.target_lock) {
                                                AimAssistInstance->ClearTargetLock();
                                            }
                                        }
                                        else if (key == "silent_aim") aim_settings_ref.silent_aim = std::stoi(value);
                                    }
                                }
                                catch (...) {
                                }
                            }
                        }

                        ActorLoop->SetESPSettings(new_esp_settings);

                        config_imported = true;
                        config_status = "Config imported successfully!";
                    }
                }

                ImGui::SameLine();
                ImGui::Text("(Paste config from clipboard)");

                ImGui::Separator();
                if (ImGui::Button("Load Default Config")) {
                    std::string default_config = CreateDefaultConfig();
                    SaveConfigToClipboard(default_config);
                    config_status = "Default config copied to clipboard!";
                }
                ImGui::SameLine();
                ImGui::Text("(Copies default settings)");

                ImGui::Separator();
                ImGui::Text("Instructions:");
                ImGui::BulletText("1. Click 'Export Config' to copy current settings");
                ImGui::BulletText("2. Share the text with others");
                ImGui::BulletText("3. Others paste the text and click 'Import Config'");
                ImGui::BulletText("4. Settings will be applied immediately");
                ImGui::BulletText("5. Use 'Load Default Config' to get default settings");
            }

            if (ImGui::CollapsingHeader("Miscellaneous"))
            {
                if (ImGui::Button("Close Menu"))
                {
                    show_menu = false;
                    OverlayInstance->SetClickThrough(true);
                }
            }

            ImGui::Separator();
            ImGui::Text("Roblox active: %s", roblox_is_active ? "YES" : "NO");
            ImGui::Text("Menu open: %s", show_menu ? "YES" : "NO");
            ImGui::Text("Press DEL to toggle, click outside to close");

            ImGui::End();
        }

        AimAssistInstance->Update();

        if (AimAssistInstance->GetSettings().enabled &&
            AimAssistInstance->GetSettings().show_fov_circle)
        {
            ImDrawList* draw_list = ImGui::GetForegroundDrawList();
            AimAssistInstance->RenderFOVCircle(draw_list);
        }

        ActorLoop->Render(OverlayInstance.get());
        OverlayInstance->EndFrame();
    }

    return 0;
}