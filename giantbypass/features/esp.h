#pragma once
#include "../sdk/memory.h"
#include "../sdk/sdk.h"
#include <vector>
#include <string>
#include <memory>
#include <chrono>

#ifndef IMGUI_DEFINE_MATH_OPERATORS
#define IMGUI_DEFINE_MATH_OPERATORS
#endif
#include "../imgui/imgui.h"

class Overlay;

struct Player {
    uintptr_t address = 0;
    Vector3 position{};
    Vector3 head_position{};
    Vector3 feet_position{};
    std::string name = "";
    bool valid = false;
};

struct ESPSettings {
    bool enabled = true;
    bool show_names = true;
    bool show_box = true;
    ImColor color = ImColor(0, 255, 0, 255);
    float max_distance = 1000.0f;
    float box_thickness = 1.5f;
    bool fill_box = false;
    ImColor fill_color = ImColor(0, 0, 0, 50);
};

class AimAssist;

class ActorLoopClass {
private:
    std::unique_ptr<Memory> memory;
    uintptr_t game_base;
    uintptr_t local_player;
    ESPSettings esp_settings;

    std::string ReadString(uintptr_t address);
    std::string LengthReadString(uintptr_t string);
    std::string GetInstanceName(uintptr_t instance_address);
    std::string GetInstanceClassName(uintptr_t instance_address);

    float CalculateDistance(const Vector3& target_pos);
    void DrawPlayerBox(ImDrawList* draw_list, const Player& player,
        const Vector2D& screen_pos, float distance);
    void DrawPlayerName(ImDrawList* draw_list, const Player& player,
        const Vector2D& screen_pos, float distance);

public:
    ActorLoopClass();
    bool Initialize();

    void Render();
    void Render(Overlay* overlay);

    std::vector<Player> GetPlayers();

    std::vector<Player>& GetPlayersRef() { return cached_players; }

    Matrix4x4 GetViewMatrix();
    bool WorldToScreen(const Vector3& world_pos, Vector2D& screen_pos, const Matrix4x4& view_matrix);

    void SetESPSettings(const ESPSettings& settings) { esp_settings = settings; }
    ESPSettings& GetESPSettings() { return esp_settings; }

    uintptr_t FindFirstChild(uintptr_t instance_address, const std::string& child_name);
    uintptr_t FindFirstChildByClass(uintptr_t instance_address, const std::string& class_name);

    Memory* GetMemory() { return memory.get(); }
    uintptr_t GetGameBase() const { return game_base; }

private:
    static std::vector<Player> cached_players;
    static std::chrono::high_resolution_clock::time_point last_player_update;
    static std::string temp_string;

    friend class AimAssist;
};