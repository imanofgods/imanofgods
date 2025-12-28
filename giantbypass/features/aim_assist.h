#pragma once
#include "../sdk/memory.h"
#include "../sdk/sdk.h"
#include "../features/esp.h"
#include <vector>
#include <string>
#include <memory>
#include <cmath>
#include <algorithm>
#include <chrono>
#include <Windows.h>
#include <iostream>

#ifndef IMGUI_DEFINE_MATH_OPERATORS
#define IMGUI_DEFINE_MATH_OPERATORS
#endif
#include "../imgui/imgui.h"

class ActorLoopClass;

class AimAssist {
private:
    std::unique_ptr<Memory> memory;
    uintptr_t game_base;
    ActorLoopClass* actor_loop = nullptr;

public:
    struct Settings {
        bool enabled = true;
        int activation_key = VK_XBUTTON1;
        bool smooth_aim = true;
        float smoothness = 3.0f;
        float aim_speed = 1.0f;
        bool aim_at_head = true;
        float max_distance = 0.0f;
        float fov = 5.0f;
        bool show_fov_circle = true;
        bool target_lock = false;
        bool silent_aim = false;
    } settings;

private:
    Player current_target;
    bool is_active = false;
    bool is_target_locked = false;
    uintptr_t locked_target_address = 0;

    bool debug_enabled = true;

public:
    AimAssist();
    bool Initialize(ActorLoopClass* actor_loop_ptr = nullptr);

    void Update();
    void RenderSettings();
    void RenderFOVCircle(ImDrawList* draw_list);

    Settings& GetSettings() { return settings; }
    const Settings& GetSettings() const { return settings; }

    void SetSettings(const Settings& new_settings);

    const Player& GetCurrentTarget() const { return current_target; }

    void ClearTargetLock();

    void TestCamera();

private:
    Player FindBestTarget();
    bool WorldToScreen(const Vector3& world_pos, Vector2D& screen_pos);
    Vector3 GetLocalPlayerPosition();

    Player FindLockedTarget();
    bool IsTargetValid(const Player& player);
};