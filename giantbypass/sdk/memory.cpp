#include "memory.h"
#include "sdk.h"
#include <string>
#include <cwchar>
#include <algorithm>
#include <vector>

std::string WStringToString(const std::wstring& wstr) {
    if (wstr.empty()) return std::string();

    int size_needed = WideCharToMultiByte(CP_UTF8, 0, &wstr[0], (int)wstr.size(),
        nullptr, 0, nullptr, nullptr);
    if (size_needed <= 0) return std::string();

    std::string result(size_needed, 0);
    WideCharToMultiByte(CP_UTF8, 0, &wstr[0], (int)wstr.size(),
        &result[0], size_needed, nullptr, nullptr);
    return result;
}

Memory::Memory() : process_handle(nullptr), process_id(0), base_address(0) {}

Memory::~Memory()
{
    if (process_handle) CloseHandle(process_handle);
}

DWORD Memory::GetProcessId(const std::string& process_name)
{
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) return 0;

    PROCESSENTRY32 entry;
    entry.dwSize = sizeof(PROCESSENTRY32);

    if (Process32First(snapshot, &entry))
    {
        do
        {
            std::wstring wideExeFile(entry.szExeFile);
            std::string narrowExeFile = WStringToString(wideExeFile);
            if (process_name == narrowExeFile)
            {
                CloseHandle(snapshot);
                return entry.th32ProcessID;
            }
        } while (Process32Next(snapshot, &entry));
    }

    CloseHandle(snapshot);
    return 0;
}

uintptr_t Memory::GetModuleBase(const std::string& module_name)
{
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, process_id);
    if (snapshot == INVALID_HANDLE_VALUE) return 0;

    MODULEENTRY32 entry;
    entry.dwSize = sizeof(MODULEENTRY32);

    if (Module32First(snapshot, &entry))
    {
        do
        {
            std::wstring wideModule(entry.szModule);
            std::string narrowModule = WStringToString(wideModule);
            if (module_name == narrowModule)
            {
                CloseHandle(snapshot);
                return (uintptr_t)entry.modBaseAddr;
            }
        } while (Module32Next(snapshot, &entry));
    }

    CloseHandle(snapshot);
    return 0;
}

bool Memory::AttachToProcess(const std::string& process_name)
{
    process_id = GetProcessId(process_name);
    if (process_id == 0) return false;

    process_handle = OpenProcess(PROCESS_VM_READ | PROCESS_VM_WRITE | PROCESS_VM_OPERATION, FALSE, process_id);
    if (!process_handle) return false;

    base_address = GetModuleBase(process_name);
    if (base_address == 0) return false;

    return true;
}

bool Memory::ReadProcessMemoryRaw(void* address, void* buffer, size_t size) {
    if (!process_handle) return false;

    SIZE_T bytes_read = 0;
    BOOL result = ReadProcessMemory(process_handle, address, buffer, size, &bytes_read);
    return result && (bytes_read == size);
}

template<typename T>
bool Memory::WriteMemory(uintptr_t address, const T& value) {
    if (!process_handle) return false;

    SIZE_T bytes_written = 0;
    return WriteProcessMemory(process_handle, (LPVOID)address, &value, sizeof(T), &bytes_written);
}

template<typename T>
T Memory::ReadMemory(uintptr_t address)
{
    T value = {};
    if (process_handle) {
        ReadProcessMemory(process_handle, (LPCVOID)address, &value, sizeof(T), nullptr);
    }
    return value;
}

std::string Memory::ReadString(uintptr_t address, size_t max_length)
{
    char buffer[256] = {};
    if (process_handle) {
        size_t read_size = (std::min)(max_length, sizeof(buffer) - 1);
        ReadProcessMemory(process_handle, (LPCVOID)address, buffer, read_size, nullptr);
        buffer[read_size] = '\0';
    }
    return std::string(buffer);
}

uintptr_t Memory::GetBaseAddress() const
{
    return base_address;
}

bool Memory::IsValid() const
{
    return process_handle != nullptr;
}

template bool Memory::WriteMemory<float>(uintptr_t address, const float& value);
template bool Memory::WriteMemory<int>(uintptr_t address, const int& value);
template bool Memory::WriteMemory<uintptr_t>(uintptr_t address, const uintptr_t& value);

template int Memory::ReadMemory<int>(uintptr_t address);
template char Memory::ReadMemory<char>(uintptr_t address);
template float Memory::ReadMemory<float>(uintptr_t address);
template uintptr_t Memory::ReadMemory<uintptr_t>(uintptr_t address);
template bool Memory::ReadMemory<bool>(uintptr_t address);
template Vector3 Memory::ReadMemory<Vector3>(uintptr_t address);
template Matrix4x4 Memory::ReadMemory<Matrix4x4>(uintptr_t address);

template bool Memory::WriteMemory<double>(uintptr_t address, const double& value);
template bool Memory::WriteMemory<unsigned int>(uintptr_t address, const unsigned int& value);
template bool Memory::WriteMemory<unsigned char>(uintptr_t address, const unsigned char& value);

template double Memory::ReadMemory<double>(uintptr_t address);
template unsigned int Memory::ReadMemory<unsigned int>(uintptr_t address);
template unsigned char Memory::ReadMemory<unsigned char>(uintptr_t address);
template unsigned short Memory::ReadMemory<unsigned short>(uintptr_t address);
template short Memory::ReadMemory<short>(uintptr_t address);

template bool Memory::WriteMemory<Matrix4x4>(uintptr_t address, const Matrix4x4& value);