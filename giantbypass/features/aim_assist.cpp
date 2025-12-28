#ifndef NOMINMAX
#define NOMINMAX
#endif

#include "aim_assist.h"
#include "../overlay/overlay.h"
#include "../sdk/offsets.h"
#include "../features/esp.h"
#include <iostream>
#include <chrono>
#include <Windows.h>
#include <random>
#include <limits>

AimAssist::AimAssist() {
    memory = std::make_unique<Memory>();
    game_base = 0;
    actor_loop = nullptr;
    is_active = false;
    is_target_locked = false;
    locked_target_address = 0;
}

void AimAssist::SetSettings(const Settings& new_settings) {
    settings = new_settings;
    if (!settings.target_lock) {
        ClearTargetLock();
    }
}

bool AimAssist::Initialize(ActorLoopClass* actor_loop_ptr) {
    if (!memory->AttachToProcess("RobloxPlayerBeta.exe")) {
        std::cout << "[AimAssist] Failed to attach to Roblox process" << std::endl;
        return false;
    }

    game_base = memory->GetBaseAddress();
    if (!game_base) {
        std::cout << "[AimAssist] Failed to get game base address" << std::endl;
        return false;
    }

    actor_loop = actor_loop_ptr;

    std::cout << "[AimAssist] Initialized. Game base: 0x" << std::hex << game_base << std::dec << std::endl;
    return true;
}

void AimAssist::Update() {
    if (!settings.enabled || !memory || !game_base || !actor_loop) {
        is_active = false;
        if (is_target_locked) ClearTargetLock();
        return;
    }

    bool key_pressed = (GetAsyncKeyState(settings.activation_key) & 0x8000) != 0;

    if (settings.target_lock) {
        if (!key_pressed) {
            if (is_target_locked) {
                ClearTargetLock();
                is_active = false;
            }
            return;
        }

        if (!is_target_locked) {
            current_target = FindBestTarget();
            if (current_target.valid) {
                is_target_locked = true;
                locked_target_address = current_target.address;
                is_active = true;

                if (debug_enabled) {
                    std::cout << "[AimAssist] Target LOCKED: " << current_target.name
                        << " (Address: 0x" << std::hex << current_target.address << std::dec << ")" << std::endl;
                }
            }
            else {
                is_active = false;
                return;
            }
        }
        else {
            current_target = FindLockedTarget();
            if (!current_target.valid) {
                ClearTargetLock();
                is_active = false;
                return;
            }
            is_active = true;
        }
    }
    else {
        if (!key_pressed) {
            is_active = false;
            return;
        }

        is_active = true;
        current_target = FindBestTarget();
        if (!current_target.valid) {
            return;
        }
    }

    Vector2D screen_pos;
    Vector3 target_pos = settings.aim_at_head ? current_target.head_position : current_target.position;

    if (WorldToScreen(target_pos, screen_pos)) {
        int screen_width = GetSystemMetrics(SM_CXSCREEN);
        int screen_height = GetSystemMetrics(SM_CYSCREEN);
        Vector2D screen_center = { screen_width / 2.0f, screen_height / 2.0f };

        float dx = screen_pos.x - screen_center.x;
        float dy = screen_pos.y - screen_center.y;

        float distance_from_center = sqrtf(dx * dx + dy * dy);
        float fov_pixels = (settings.fov / 60.0f) * (screen_width / 2.0f);

        if (distance_from_center > fov_pixels) {
            if (debug_enabled && !settings.target_lock) {
                static int counter = 0;
                if (counter++ % 60 == 0) {
                    std::cout << "[AimAssist] Target outside FOV: " << distance_from_center
                        << " > " << fov_pixels << std::endl;
                }
            }
            return;
        }

        if (settings.smooth_aim) {
            dx /= settings.smoothness;
            dy /= settings.smoothness;
        }

        dx *= settings.aim_speed;
        dy *= settings.aim_speed;

        if (fabsf(dx) > 1.0f || fabsf(dy) > 1.0f) {
            mouse_event(MOUSEEVENTF_MOVE, (int)dx, (int)dy, 0, 0);

            if (debug_enabled) {
                static int counter = 0;
                if (counter++ % 30 == 0) {
                    std::cout << "[AimAssist] Aiming at: " << current_target.name
                        << " | Move: " << dx << ", " << dy
                        << " | Locked: " << (is_target_locked ? "YES" : "NO") << std::endl;
                }
            }
        }
    }
    else if (debug_enabled) {
        static int counter = 0;
        if (counter++ % 60 == 0) {
            std::cout << "[AimAssist] Target not on screen: " << current_target.name << std::endl;
        }
    }
}

Player AimAssist::FindBestTarget() {
    Player best_target;
    best_target.valid = false;

    if (!actor_loop) {
        return best_target;
    }

    auto& players = actor_loop->GetPlayersRef();
    if (players.empty()) {
        return best_target;
    }

    Vector3 local_pos = GetLocalPlayerPosition();

    float best_score = std::numeric_limits<float>::max();
    int screen_width = GetSystemMetrics(SM_CXSCREEN);
    int screen_height = GetSystemMetrics(SM_CYSCREEN);
    Vector2D screen_center = { screen_width / 2.0f, screen_height / 2.0f };

    for (const auto& player : players) {
        if (!IsTargetValid(player)) continue;

        float distance = 0.0f;
        if (local_pos.x != 0 || local_pos.y != 0 || local_pos.z != 0) {
            distance = sqrtf(
                (player.position.x - local_pos.x) * (player.position.x - local_pos.x) +
                (player.position.y - local_pos.y) * (player.position.y - local_pos.y) +
                (player.position.z - local_pos.z) * (player.position.z - local_pos.z)
            );
        }

        if (settings.max_distance > 0 && distance > settings.max_distance) continue;

        Vector2D screen_pos;
        if (!WorldToScreen(player.position, screen_pos)) continue;

        float dx = screen_pos.x - screen_center.x;
        float dy = screen_pos.y - screen_center.y;
        float screen_distance = sqrtf(dx * dx + dy * dy);

        float fov_pixels = (settings.fov / 60.0f) * (screen_width / 2.0f);

        if (screen_distance > fov_pixels) continue;

        float score = screen_distance + (distance * 0.001f);

        if (score < best_score) {
            best_score = score;
            best_target = player;
            best_target.valid = true;
        }
    }

    if (debug_enabled && best_target.valid) {
        static int counter = 0;
        if (counter++ % 60 == 0) {
            float distance = sqrtf(
                (best_target.position.x - local_pos.x) * (best_target.position.x - local_pos.x) +
                (best_target.position.y - local_pos.y) * (best_target.position.y - local_pos.y) +
                (best_target.position.z - local_pos.z) * (best_target.position.z - local_pos.z)
            );
            std::cout << "[AimAssist] Best target: " << best_target.name
                << " | Distance: " << distance << std::endl;
        }
    }

    return best_target;
}

Player AimAssist::FindLockedTarget() {
    Player locked_target;
    locked_target.valid = false;

    if (!actor_loop || locked_target_address == 0) {
        return locked_target;
    }

    auto& players = actor_loop->GetPlayersRef();
    for (const auto& player : players) {
        if (player.address == locked_target_address && IsTargetValid(player)) {
            return player;
        }
    }

    return locked_target;
}

void AimAssist::ClearTargetLock() {
    is_target_locked = false;
    locked_target_address = 0;
    current_target = Player();

    if (debug_enabled) {
        std::cout << "[AimAssist] Target lock CLEARED" << std::endl;
    }
}

bool AimAssist::IsTargetValid(const Player& player) {
    if (!player.valid) return false;
    if (player.name.empty() || player.name == "???") return false;
    return true;
}

bool AimAssist::WorldToScreen(const Vector3& world_pos, Vector2D& screen_pos) {
    if (!actor_loop) return false;

    Matrix4x4 view_matrix = actor_loop->GetViewMatrix();
    return actor_loop->WorldToScreen(world_pos, screen_pos, view_matrix);
}

Vector3 AimAssist::GetLocalPlayerPosition() {
    Vector3 position = { 0, 0, 0 };

    if (!memory || !game_base || !actor_loop) {
        return position;
    }

    try {
        uintptr_t fake_datamodel = memory->ReadMemory<uintptr_t>(game_base + Offsets::FakeDataModelPointer);
        if (!fake_datamodel) return position;

        uintptr_t datamodel = memory->ReadMemory<uintptr_t>(fake_datamodel + Offsets::FakeDataModelToDataModel);
        if (!datamodel) return position;

        uintptr_t players_service = actor_loop->FindFirstChildByClass(datamodel, "Players");
        if (!players_service) return position;

        uintptr_t local_player = memory->ReadMemory<uintptr_t>(players_service + Offsets::LocalPlayer);
        if (!local_player) return position;

        uintptr_t character = memory->ReadMemory<uintptr_t>(local_player + Offsets::ModelInstance);
        if (!character) return position;

        uintptr_t root_part = actor_loop->FindFirstChild(character, "HumanoidRootPart");
        if (!root_part) return position;

        uintptr_t primitive = memory->ReadMemory<uintptr_t>(root_part + Offsets::Primitive);
        if (!primitive) return position;

        position = memory->ReadMemory<Vector3>(primitive + Offsets::Position);

    }
    catch (...) {
    }

    return position;
}

void AimAssist::TestCamera() {
    std::cout << "[AimAssist] === TEST MODE ===" << std::endl;

    Vector3 local_pos = GetLocalPlayerPosition();
    std::cout << "[AimAssist] Local position: " << local_pos.x << ", "
        << local_pos.y << ", " << local_pos.z << std::endl;

    if (actor_loop) {
        auto& players = actor_loop->GetPlayersRef();
        std::cout << "[AimAssist] Players found: " << players.size() << std::endl;

        for (const auto& player : players) {
            if (player.valid) {
                float distance = sqrtf(
                    (player.position.x - local_pos.x) * (player.position.x - local_pos.x) +
                    (player.position.y - local_pos.y) * (player.position.y - local_pos.y) +
                    (player.position.z - local_pos.z) * (player.position.z - local_pos.z)
                );
                std::cout << "[AimAssist]   - " << player.name << " | Distance: " << distance << std::endl;
            }
        }
    }

    std::cout << "[AimAssist] === END TEST ===" << std::endl;
}

void AimAssist::RenderSettings() {
    if (ImGui::CollapsingHeader("Aim Assist Settings", ImGuiTreeNodeFlags_DefaultOpen)) {
        ImGui::Checkbox("Enable Aim Assist", &settings.enabled);
        ImGui::SameLine();
        if (ImGui::Button("Test")) {
            TestCamera();
        }

        ImGui::Separator();

        static int current_key_index = 0;
        const char* key_names[] = {
            "Mouse Side Button 1", "Mouse Side Button 2",
            "Left Mouse", "Right Mouse", "Shift", "Ctrl", "Alt"
        };

        if (ImGui::BeginCombo("Activation Key", key_names[current_key_index])) {
            for (int i = 0; i < IM_ARRAYSIZE(key_names); i++) {
                bool is_selected = (current_key_index == i);
                if (ImGui::Selectable(key_names[i], is_selected)) {
                    current_key_index = i;
                    switch (i) {
                    case 0: settings.activation_key = VK_XBUTTON1; break;
                    case 1: settings.activation_key = VK_XBUTTON2; break;
                    case 2: settings.activation_key = VK_LBUTTON; break;
                    case 3: settings.activation_key = VK_RBUTTON; break;
                    case 4: settings.activation_key = VK_SHIFT; break;
                    case 5: settings.activation_key = VK_CONTROL; break;
                    case 6: settings.activation_key = VK_MENU; break;
                    }
                }
                if (is_selected) ImGui::SetItemDefaultFocus();
            }
            ImGui::EndCombo();
        }

        ImGui::Separator();

        ImGui::Checkbox("Target Lock", &settings.target_lock);
        ImGui::SameLine();
        ImGui::Checkbox("Aim at Head", &settings.aim_at_head);

        ImGui::Checkbox("Smooth Aim", &settings.smooth_aim);
        if (settings.smooth_aim) {
            ImGui::SliderFloat("Smoothness", &settings.smoothness, 1.0f, 10.0f, "%.1f");
        }

        ImGui::SliderFloat("Aim Speed", &settings.aim_speed, 0.1f, 3.0f, "%.1f");

        ImGui::Separator();

        ImGui::SliderFloat("FOV", &settings.fov, 0.1f, 30.0f, "%.1f degrees");
        ImGui::Checkbox("Show FOV Circle", &settings.show_fov_circle);

        ImGui::Text("Max Distance:");
        ImGui::SameLine();
        if (ImGui::RadioButton("Infinity", settings.max_distance == 0.0f)) {
            settings.max_distance = 0.0f;
        }
        ImGui::SameLine();
        if (ImGui::RadioButton("Custom", settings.max_distance > 0.0f)) {
            if (settings.max_distance == 0.0f) settings.max_distance = 500.0f;
        }

        if (settings.max_distance > 0.0f) {
            ImGui::SliderFloat("##DistanceSlider", &settings.max_distance, 50.0f, 5000.0f, "%.0f units");
        }
        else {
            ImGui::Text("   No distance limit");
        }

        ImGui::Separator();

        ImGui::TextColored(is_active ? ImVec4(0, 1, 0, 1) : ImVec4(1, 0, 0, 1),
            "Status: %s", is_active ? "ACTIVE" : "INACTIVE");

        if (is_target_locked) {
            ImGui::TextColored(ImVec4(1, 1, 0, 1), "Target LOCKED");
        }

        if (is_active && current_target.valid) {
            ImGui::Text("Target: %s", current_target.name.c_str());
            Vector3 local_pos = GetLocalPlayerPosition();
            float distance = sqrtf(
                (current_target.position.x - local_pos.x) * (current_target.position.x - local_pos.x) +
                (current_target.position.y - local_pos.y) * (current_target.position.y - local_pos.y) +
                (current_target.position.z - local_pos.z) * (current_target.position.z - local_pos.z)
            );
            if (settings.max_distance == 0.0f) {
                ImGui::Text("Distance: %.1f units (No limit)", distance);
            }
            else {
                ImGui::Text("Distance: %.1f / %.0f units", distance, settings.max_distance);
            }

            if (settings.target_lock) {
                ImGui::Text("Lock: %s", is_target_locked ? "ENGAGED" : "READY");
            }
        }

        if (is_target_locked) {
            ImGui::Separator();
            if (ImGui::Button("Clear Target Lock")) {
                ClearTargetLock();
            }
        }
    }
}

void AimAssist::RenderFOVCircle(ImDrawList* draw_list) {
    if (!settings.show_fov_circle || !settings.enabled) return;

    int screen_width = GetSystemMetrics(SM_CXSCREEN);
    int screen_height = GetSystemMetrics(SM_CYSCREEN);

    ImVec2 center(screen_width / 2.0f, screen_height / 2.0f);

    float fov_radius = (settings.fov / 60.0f) * (screen_width / 2.0f);

    draw_list->AddCircle(center, fov_radius, IM_COL32(0, 255, 0, 150), 64, 1.5f);

    draw_list->AddLine(ImVec2(center.x - 10, center.y), ImVec2(center.x + 10, center.y),
        IM_COL32(255, 255, 255, 200), 1.0f);
    draw_list->AddLine(ImVec2(center.x, center.y - 10), ImVec2(center.x, center.y + 10),
        IM_COL32(255, 255, 255, 200), 1.0f);
}