#ifndef NOMINMAX
#define NOMINMAX
#endif

#include "esp.h"
#include <iostream>
#include <chrono>
#include <unordered_map>
#include <immintrin.h> 
#include "../imgui/imgui.h"
#include "../overlay/overlay.h"
#include "../sdk/offsets.h"
#include <cstring>
#include <cmath>
#include <algorithm>


std::vector<Player> ActorLoopClass::cached_players;
std::chrono::high_resolution_clock::time_point ActorLoopClass::last_player_update;
std::string ActorLoopClass::temp_string;

ActorLoopClass::ActorLoopClass()
{
    memory = std::make_unique<Memory>();
    game_base = 0;
    local_player = 0;

    cached_players.reserve(16);

    esp_settings.enabled = true;
    esp_settings.show_names = true;
    esp_settings.show_box = true;
    esp_settings.color = ImColor(0.0f, 1.0f, 0.0f, 1.0f);
    esp_settings.max_distance = 1000.0f;
    esp_settings.box_thickness = 1.5f;
    esp_settings.fill_box = false;
    esp_settings.fill_color = ImColor(0.0f, 0.0f, 0.0f, 0.2f);
}

bool ActorLoopClass::Initialize()
{
    if (!memory->AttachToProcess("RobloxPlayerBeta.exe"))
    {
        std::cout << "Failed to attach to Roblox process" << std::endl;
        return false;
    }

    game_base = memory->GetBaseAddress();
    if (!game_base)
    {
        std::cout << "Failed to get game base address" << std::endl;
        return false;
    }

    return true;
}

std::string ActorLoopClass::ReadString(uintptr_t address)
{
    temp_string.clear();
    temp_string.reserve(64);

    char character = 0;
    int offset = 0;

    while (offset < 200)
    {
        character = memory->ReadMemory<char>(address + offset);

        if (character == 0)
            break;

        offset++;
        temp_string.push_back(character);
    }

    return temp_string;
}

std::string ActorLoopClass::LengthReadString(uintptr_t string)
{
    const auto length = memory->ReadMemory<int>(string + Offsets::StringLength);

    if (length >= 16u)
    {
        const auto _new = memory->ReadMemory<uintptr_t>(string);
        return ReadString(_new);
    }
    else
    {
        return ReadString(string);
    }
}

std::string ActorLoopClass::GetInstanceName(uintptr_t instance_address)
{
    const auto _get = memory->ReadMemory<uintptr_t>(instance_address + Offsets::Name);

    if (_get)
        return LengthReadString(_get);

    return "???";
}

std::string ActorLoopClass::GetInstanceClassName(uintptr_t instance_address)
{
    const auto ptr = memory->ReadMemory<uintptr_t>(instance_address + Offsets::ClassDescriptor);
    const auto ptr2 = memory->ReadMemory<uintptr_t>(ptr + Offsets::ChildrenEnd);

    if (ptr2)
        return ReadString(ptr2);

    return "???";
}

uintptr_t ActorLoopClass::FindFirstChild(uintptr_t instance_address, const std::string& child_name)
{
    if (!instance_address)
        return 0;

    static std::unordered_map<uintptr_t, std::vector<std::pair<uintptr_t, std::string>>> cache;
    static std::unordered_map<uintptr_t, std::chrono::high_resolution_clock::time_point> last_update;

    auto now = std::chrono::high_resolution_clock::now();
    auto& children = cache[instance_address];
    auto& update_time = last_update[instance_address];

    if (children.empty() || now - update_time > std::chrono::seconds(1))
    {
        children.clear();

        auto start = memory->ReadMemory<uintptr_t>(instance_address + Offsets::Children);
        if (!start)
            return 0;

        auto end = memory->ReadMemory<uintptr_t>(start + Offsets::ChildrenEnd);
        auto childArray = memory->ReadMemory<uintptr_t>(start);
        if (!childArray || childArray >= end)
            return 0;

        children.reserve(32);

        for (uintptr_t current = childArray; current < end; current += 16)
        {
            auto child_instance = memory->ReadMemory<uintptr_t>(current);
            if (!child_instance)
                continue;
            std::string name = GetInstanceName(child_instance);
            children.emplace_back(child_instance, std::move(name));
        }
        update_time = now;
    }

    for (const auto& [child_instance, name] : children)
    {
        if (strcmp(name.c_str(), child_name.c_str()) == 0)
            return child_instance;
    }

    return 0;
}

uintptr_t ActorLoopClass::FindFirstChildByClass(uintptr_t instance_address, const std::string& class_name)
{
    if (!instance_address)
        return 0;

    static std::unordered_map<uintptr_t, std::vector<std::pair<uintptr_t, std::string>>> cache;
    static std::unordered_map<uintptr_t, std::chrono::high_resolution_clock::time_point> last_update;

    auto now = std::chrono::high_resolution_clock::now();
    auto& children = cache[instance_address];
    auto& update_time = last_update[instance_address];

    if (children.empty() || now - update_time > std::chrono::seconds(1))
    {
        children.clear();
        children.reserve(32);

        auto start = memory->ReadMemory<uintptr_t>(instance_address + Offsets::Children);
        if (!start)
            return 0;

        auto end = memory->ReadMemory<uintptr_t>(start + Offsets::ChildrenEnd);
        auto childArray = memory->ReadMemory<uintptr_t>(start);
        if (!childArray || childArray >= end)
            return 0;

        for (uintptr_t current = childArray; current < end; current += 16)
        {
            auto child_instance = memory->ReadMemory<uintptr_t>(current);
            if (!child_instance)
                continue;
            std::string classname = GetInstanceClassName(child_instance);
            children.emplace_back(child_instance, std::move(classname));
        }
        update_time = now;
    }

    for (const auto& [child_instance, classname] : children)
    {
        if (strcmp(classname.c_str(), class_name.c_str()) == 0)
            return child_instance;
    }

    return 0;
}

std::vector<Player> ActorLoopClass::GetPlayers()
{
    auto now = std::chrono::high_resolution_clock::now();

    static std::vector<uintptr_t> cached_player_addresses;
    static std::chrono::high_resolution_clock::time_point last_structure_update;

    bool need_structure_update = cached_player_addresses.empty() ||
        now - last_structure_update > std::chrono::seconds(2);

    if (need_structure_update)
    {
        cached_player_addresses.clear();

        uintptr_t fake_datamodel = memory->ReadMemory<uintptr_t>(game_base + Offsets::FakeDataModelPointer);
        if (!fake_datamodel) return cached_players;

        uintptr_t datamodel = memory->ReadMemory<uintptr_t>(fake_datamodel + Offsets::FakeDataModelToDataModel);
        if (!datamodel) return cached_players;

        uintptr_t players_service = FindFirstChildByClass(datamodel, "Players");
        if (!players_service) return cached_players;

        local_player = memory->ReadMemory<uintptr_t>(players_service + Offsets::LocalPlayer);

        auto start = memory->ReadMemory<uintptr_t>(players_service + Offsets::Children);
        if (!start) return cached_players;
        auto end = memory->ReadMemory<uintptr_t>(start + Offsets::ChildrenEnd);

        static std::vector<uintptr_t> all_children;
        all_children.clear();
        all_children.reserve(16);

        for (auto instances = memory->ReadMemory<uintptr_t>(start); instances != end; instances += 16)
        {
            uintptr_t child = memory->ReadMemory<uintptr_t>(instances);
            if (child) all_children.push_back(child);
        }

        for (const auto& child : all_children)
        {
            std::string class_name = GetInstanceClassName(child);
            if (class_name == "Player" && child != local_player)
            {
                cached_player_addresses.push_back(child);
            }
        }

        last_structure_update = now;
    }

    cached_players.clear();
    cached_players.reserve(cached_player_addresses.size());

    for (const auto& player_addr : cached_player_addresses)
    {
        Player player;
        player.address = player_addr;
        player.valid = false;

        player.name = GetInstanceName(player_addr);

        uintptr_t character = memory->ReadMemory<uintptr_t>(player_addr + Offsets::ModelInstance);
        if (!character) continue;

        uintptr_t root_part = FindFirstChild(character, "HumanoidRootPart");
        if (!root_part) continue;

        uintptr_t primitive = memory->ReadMemory<uintptr_t>(root_part + Offsets::Primitive);
        if (!primitive) continue;

        player.position = memory->ReadMemory<Vector3>(primitive + Offsets::Position);

        uintptr_t head = FindFirstChild(character, "Head");
        if (head)
        {
            uintptr_t head_primitive = memory->ReadMemory<uintptr_t>(head + Offsets::Primitive);
            if (head_primitive)
            {
                player.head_position = memory->ReadMemory<Vector3>(head_primitive + Offsets::Position);
            }
            else
            {
                player.head_position = player.position;
                player.head_position.y += 2.5f;
            }
        }
        else
        {
            player.head_position = player.position;
            player.head_position.y += 2.5f;
        }

        player.feet_position = player.position;
        player.feet_position.y -= 4.5f;

        player.valid = true;
        cached_players.push_back(std::move(player));
    }

    return cached_players;
}

float ActorLoopClass::CalculateDistance(const Vector3& target_pos)
{
    if (!local_player) return 100.0f;

    uintptr_t local_character = memory->ReadMemory<uintptr_t>(local_player + Offsets::ModelInstance);
    if (!local_character) return 100.0f;

    uintptr_t local_root_part = FindFirstChild(local_character, "HumanoidRootPart");
    if (!local_root_part) return 100.0f;

    uintptr_t local_primitive = memory->ReadMemory<uintptr_t>(local_root_part + Offsets::Primitive);
    if (!local_primitive) return 100.0f;

    Vector3 local_pos = memory->ReadMemory<Vector3>(local_primitive + Offsets::Position);

    float dx = target_pos.x - local_pos.x;
    float dy = target_pos.y - local_pos.y;
    float dz = target_pos.z - local_pos.z;

    return sqrtf(dx * dx + dy * dy + dz * dz);
}

void ActorLoopClass::DrawPlayerBox(ImDrawList* draw_list, const Player& player,
    const Vector2D& screen_pos, float distance)
{
    Vector2D head_screen, feet_screen;
    auto view_matrix = GetViewMatrix();

    if (!WorldToScreen(player.head_position, head_screen, view_matrix) ||
        !WorldToScreen(player.feet_position, feet_screen, view_matrix))
    {
        return;
    }

    float height = feet_screen.y - head_screen.y;
    float width = height * 0.35f;

    const float min_width = 25.0f;
    const float min_height = 50.0f;
    const float max_width = 60.0f;
    const float max_height = 120.0f;

    width = std::clamp(width, min_width, max_width);
    height = std::clamp(height, min_height, max_height);

    const float vertical_offset = 17.0f;

    ImVec2 top_left(head_screen.x - width / 2, head_screen.y - vertical_offset);
    ImVec2 bottom_right(head_screen.x + width / 2, feet_screen.y - vertical_offset);

    ImU32 esp_color = IM_COL32(
        static_cast<int>(esp_settings.color.Value.x * 255.0f),
        static_cast<int>(esp_settings.color.Value.y * 255.0f),
        static_cast<int>(esp_settings.color.Value.z * 255.0f),
        static_cast<int>(esp_settings.color.Value.w * 255.0f)
    );

    ImU32 fill_color = IM_COL32(
        static_cast<int>(esp_settings.fill_color.Value.x * 255.0f),
        static_cast<int>(esp_settings.fill_color.Value.y * 255.0f),
        static_cast<int>(esp_settings.fill_color.Value.z * 255.0f),
        static_cast<int>(esp_settings.fill_color.Value.w * 255.0f)
    );

    if (esp_settings.fill_box)
    {
        draw_list->AddRectFilled(top_left, bottom_right, fill_color, 0.0f);
    }

    draw_list->AddRect(top_left, bottom_right, esp_color, 0.0f, 0, esp_settings.box_thickness);

    const float corner_size = 4.0f;

    draw_list->AddLine(top_left, ImVec2(top_left.x + corner_size, top_left.y),
        esp_color, esp_settings.box_thickness);
    draw_list->AddLine(top_left, ImVec2(top_left.x, top_left.y + corner_size),
        esp_color, esp_settings.box_thickness);

    draw_list->AddLine(ImVec2(bottom_right.x, top_left.y),
        ImVec2(bottom_right.x - corner_size, top_left.y),
        esp_color, esp_settings.box_thickness);
    draw_list->AddLine(ImVec2(bottom_right.x, top_left.y),
        ImVec2(bottom_right.x, top_left.y + corner_size),
        esp_color, esp_settings.box_thickness);

    draw_list->AddLine(ImVec2(top_left.x, bottom_right.y),
        ImVec2(top_left.x + corner_size, bottom_right.y),
        esp_color, esp_settings.box_thickness);
    draw_list->AddLine(ImVec2(top_left.x, bottom_right.y),
        ImVec2(top_left.x, bottom_right.y - corner_size),
        esp_color, esp_settings.box_thickness);

    draw_list->AddLine(bottom_right, ImVec2(bottom_right.x - corner_size, bottom_right.y),
        esp_color, esp_settings.box_thickness);
    draw_list->AddLine(bottom_right, ImVec2(bottom_right.x, bottom_right.y - corner_size),
        esp_color, esp_settings.box_thickness);
}

void ActorLoopClass::DrawPlayerName(ImDrawList* draw_list, const Player& player,
    const Vector2D& screen_pos, float distance)
{
    Vector2D head_screen;
    auto view_matrix = GetViewMatrix();

    if (!WorldToScreen(player.head_position, head_screen, view_matrix))
    {
        return;
    }

    const float name_offset_y = 25.0f;

    ImVec2 text_size = ImGui::CalcTextSize(player.name.c_str());
    ImVec2 name_pos(head_screen.x - text_size.x / 2, head_screen.y - name_offset_y - text_size.y);

    ImVec2 bg_min(name_pos.x - 2, name_pos.y - 1);
    ImVec2 bg_max(name_pos.x + text_size.x + 2, name_pos.y + text_size.y + 1);

    draw_list->AddRectFilled(bg_min, bg_max, IM_COL32(0, 0, 0, 180));

    ImU32 text_color = IM_COL32(
        static_cast<int>(esp_settings.color.Value.x * 255.0f),
        static_cast<int>(esp_settings.color.Value.y * 255.0f),
        static_cast<int>(esp_settings.color.Value.z * 255.0f),
        255
    );

    draw_list->AddText(name_pos, text_color, player.name.c_str());
}

void ActorLoopClass::Render(Overlay* overlay)
{
    if (!memory || !overlay) return;

    if (!esp_settings.enabled) return;

    HWND foreground_window = GetForegroundWindow();
    if (foreground_window == NULL) return;

    char window_title[256];
    GetWindowTextA(foreground_window, window_title, 256);
    if (strstr(window_title, "Roblox") == NULL) return;

    auto view_matrix = GetViewMatrix();
    auto players = GetPlayers();

    if (players.empty()) return;

    for (const auto& player : players)
    {
        if (!player.valid) continue;

        Vector2D screen_pos;
        if (WorldToScreen(player.position, screen_pos, view_matrix))
        {
            float distance = CalculateDistance(player.position);

            if (distance > esp_settings.max_distance)
                continue;

            ImDrawList* draw_list = ImGui::GetForegroundDrawList();

            if (esp_settings.show_box)
            {
                DrawPlayerBox(draw_list, player, screen_pos, distance);
            }

            if (esp_settings.show_names)
            {
                DrawPlayerName(draw_list, player, screen_pos, distance);
            }
        }
    }
}

void ActorLoopClass::Render()
{
    Render(nullptr);
}

Matrix4x4 ActorLoopClass::GetViewMatrix()
{
    Matrix4x4 view_matrix{};

    uintptr_t visual_engine_ptr = memory->ReadMemory<uintptr_t>(game_base + Offsets::VisualEnginePointer);

    if (!visual_engine_ptr) {
        return view_matrix;
    }

    uintptr_t viewmatrix_addr = visual_engine_ptr + Offsets::viewmatrix;
    view_matrix = memory->ReadMemory<Matrix4x4>(viewmatrix_addr);

    return view_matrix;
}

bool ActorLoopClass::WorldToScreen(const Vector3& world_pos, Vector2D& screen_pos, const Matrix4x4& view_matrix)
{
    const float* m = &view_matrix.m[0][0];

    _mm_prefetch((const char*)m, _MM_HINT_T0);

    float w = m[12] * world_pos.x + m[13] * world_pos.y + m[14] * world_pos.z + m[15];

    if (w <= 0.001f)
        return false;

    float inv_w = 1.0f / w;

    screen_pos.x = (m[0] * world_pos.x + m[1] * world_pos.y + m[2] * world_pos.z + m[3]) * inv_w;
    screen_pos.y = (m[4] * world_pos.x + m[5] * world_pos.y + m[6] * world_pos.z + m[7]) * inv_w;

    int screen_width = GetSystemMetrics(SM_CXSCREEN);
    int screen_height = GetSystemMetrics(SM_CYSCREEN);

    float screen_width_half = static_cast<float>(screen_width) / 2.0f;
    float screen_height_half = static_cast<float>(screen_height) / 2.0f;

    screen_pos.x = screen_width_half * (screen_pos.x + 1.0f);
    screen_pos.y = screen_height_half * (1.0f - screen_pos.y);

    return true;
}