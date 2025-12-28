#pragma once

#include <windows.h>

namespace Offsets {
    constexpr uintptr_t FakeDataModelPointer = 0x7D03628;
    constexpr uintptr_t FakeDataModelToDataModel = 0x1C0;
    constexpr uintptr_t VisualEnginePointer = 0x7A69470;
    constexpr uintptr_t LocalPlayer = 0x130;
    constexpr uintptr_t ModelInstance = 0x360;
    constexpr uintptr_t Primitive = 0x148;
    constexpr uintptr_t Name = 0xB0;
    constexpr uintptr_t ClassDescriptor = 0x18;
    constexpr uintptr_t ClassDescriptorToClassName = 0x8;
    constexpr uintptr_t StringLength = 0x10;
    constexpr uintptr_t Parent = 0x68;
    constexpr uintptr_t Children = 0x70;
    constexpr uintptr_t ChildrenEnd = 0x8;
    constexpr uintptr_t VisualEngine = 0x10;
    constexpr uintptr_t viewmatrix = 0x4B0;
    constexpr uintptr_t Position = 0xE4;
    constexpr uintptr_t CFrame = 0xC0;
    constexpr uintptr_t CameraPointer = 0x0;
    constexpr uintptr_t CameraPitch = 0x0;
    constexpr uintptr_t CameraYaw = 0x0;
}