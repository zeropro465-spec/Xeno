#pragma once

#include <Windows.h>
#include <wininet.h>
#include <vector>
#include <string>
#include <thread>
#include <mutex>
#include <unordered_set>
#include <regex>

#include <iostream>
#include <filesystem>

#include "Luau/Compiler.h"
#include "Luau/BytecodeBuilder.h"
#include "Luau/BytecodeUtils.h"

#include "utils/ntdll.h"

#pragma comment(lib, "wininet.lib")

namespace offsets {
    inline std::uint64_t This = 0x8;
    inline std::uint64_t Name = 0x50;
    inline std::uint64_t Children = 0x58;
    inline std::uint64_t Parent = 0x28;

    inline std::uint64_t ClassDescriptor = 0x18;
    inline std::uint64_t ClassName = 0x8;

    inline std::uint64_t ModuleScriptEmbedded = 0x160;
    inline std::uint64_t IsCoreScript = 0x1a8;
    inline std::uint64_t ModuleFlags = IsCoreScript - 0x4;
    inline std::uint64_t LocalScriptEmbedded = 0x1c0;

    inline std::uint64_t Bytecode = 0x10;
    inline std::uint64_t BytecodeSize = 0x20;

    inline std::uint64_t LocalPlayer = 0x110;
    inline std::uint64_t ObjectValue = 0xc0;

    inline std::uint64_t RenderViewToFakeDataModel = 0x118;
    inline std::uint64_t FakeDataModelToDataModel = 0x190;

    inline std::uint64_t ParseHex(const std::string& json, const std::string& key, std::uint64_t fallback) {
        std::regex re("\"" + key + "\"\\s*:\\s*\"0x([0-9a-fA-F]+)\"");
        std::smatch match;
        if (std::regex_search(json, match, re) && match.size() > 1) {
            return std::stoull(match[1].str(), nullptr, 16);
        }
        return fallback;
    }

    inline bool LoadFromGitHub() {
        HINTERNET hInternet = InternetOpenA("ShadowUpdater", INTERNET_OPEN_TYPE_DIRECT, NULL, NULL, 0);
        if (!hInternet) return false;

        std::string url = std::string("https://") + "raw.githubusercontent" + ".com/zeropro465-spec/xeno-offsets/main/offsets.json";
        HINTERNET hConnect = InternetOpenUrlA(
            hInternet,
            url.c_str(),
            NULL, 0, INTERNET_FLAG_RELOAD | INTERNET_FLAG_NO_CACHE_WRITE, 0
        );
        if (!hConnect) {
            InternetCloseHandle(hInternet);
            return false;
        }

        std::string response;
        char buffer[2048];
        DWORD bytesRead = 0;
        while (InternetReadFile(hConnect, buffer, sizeof(buffer) - 1, &bytesRead) && bytesRead > 0) {
            buffer[bytesRead] = '\0';
            response += buffer;
        }

        InternetCloseHandle(hConnect);
        InternetCloseHandle(hInternet);

        if (response.empty()) return false;

        This = ParseHex(response, "This", This);
        Name = ParseHex(response, "Name", Name);
        Children = ParseHex(response, "Children", Children);
        Parent = ParseHex(response, "Parent", Parent);
        ClassDescriptor = ParseHex(response, "ClassDescriptor", ClassDescriptor);
        ClassName = ParseHex(response, "ClassName", ClassName);
        ModuleScriptEmbedded = ParseHex(response, "ModuleScriptEmbedded", ModuleScriptEmbedded);
        IsCoreScript = ParseHex(response, "IsCoreScript", IsCoreScript);
        ModuleFlags = IsCoreScript - 0x4;
        LocalScriptEmbedded = ParseHex(response, "LocalScriptEmbedded", LocalScriptEmbedded);
        Bytecode = ParseHex(response, "Bytecode", Bytecode);
        BytecodeSize = ParseHex(response, "BytecodeSize", BytecodeSize);
        LocalPlayer = ParseHex(response, "LocalPlayer", LocalPlayer);
        ObjectValue = ParseHex(response, "ObjectValue", ObjectValue);
        RenderViewToFakeDataModel = ParseHex(response, "RenderViewToFakeDataModel", RenderViewToFakeDataModel);
        FakeDataModelToDataModel = ParseHex(response, "FakeDataModelToDataModel", FakeDataModelToDataModel);

        return true;
    }

    inline bool _AutoInit = LoadFromGitHub();
}

const std::string_view Xeno_Version = "1.0.8";

template<typename T>
T read_memory(std::uintptr_t address, HANDLE handle);

template <typename T>
bool write_memory(std::uintptr_t address, const T& value, HANDLE handle);

extern std::mutex clientsMtx;

namespace functions {
    std::vector<std::uintptr_t> GetChildrenAddresses(std::uintptr_t address, HANDLE handle);
    std::string ReadRobloxString(std::uintptr_t address, HANDLE handle);
}

class Instance {
private:
    const std::uintptr_t _Self;
    HANDLE handle;
public:
    Instance(std::uintptr_t address, HANDLE handle) :
        handle(handle),
        _Self(address)
    {}

    std::vector<std::uintptr_t> GetChildrenAddresses() const {
        return functions::GetChildrenAddresses(_Self, handle);
    }

    std::vector<std::unique_ptr<Instance>> GetChildren() const {
        std::vector<std::uintptr_t> childAddresses = GetChildrenAddresses();
        std::vector<std::unique_ptr<Instance>> children;
        for (std::uintptr_t address : childAddresses) {
            children.push_back(std::make_unique<Instance>(address, handle));
        }
        return children;
    }

    std::uintptr_t FindFirstChildAddress(const std::string_view name) const {
        std::vector<std::uintptr_t> childAddresses = GetChildrenAddresses();
        for (std::uintptr_t address : childAddresses) {
            if (functions::ReadRobloxString(read_memory<std::uintptr_t>(address + offsets::Name, handle), handle) == name)
                return address;
        }
        return 0;
    }

    std::unique_ptr<Instance> FindFirstChild(const std::string_view name) const {
        std::uintptr_t childAddress = FindFirstChildAddress(name);
        if (childAddress != 0)
            return std::make_unique<Instance>(childAddress, handle);
        return nullptr;
    }

    std::uintptr_t WaitForChildAddress(const std::string_view name, int timeout = 9e9) const {
        std::uintptr_t existing = FindFirstChildAddress(name);
        if (existing != 0)
            return existing;

        std::chrono::steady_clock::time_point start_time = std::chrono::high_resolution_clock::now();
        auto timeout_duration = std::chrono::seconds(timeout);

        while (std::chrono::high_resolution_clock::now() - start_time <= timeout_duration) {
            if (FindFirstChildAddress(name))
                return FindFirstChildAddress(name);
            Sleep(100);
        }
        return 0;
    }

    std::unique_ptr<Instance> WaitForChild(const std::string_view name, int timeout = 9e9) const {
        std::uintptr_t childAddress = WaitForChildAddress(name, timeout);
        if (childAddress != 0)
            return std::make_unique<Instance>(childAddress, handle);
        return nullptr;
    }

    std::uintptr_t FindFirstChildOfClassAddress(const std::string_view className) const {
        std::vector<std::uintptr_t> childAddresses = GetChildrenAddresses();
        for (std::uintptr_t address : childAddresses) {
            if (functions::ReadRobloxString(read_memory<std::uintptr_t>(read_memory<std::uintptr_t>(address + offsets::ClassDescriptor, handle) + offsets::ClassName, handle), handle) == className)
                return address;
        }
        return 0;
    }

    std::unique_ptr<Instance> FindFirstChildOfClass(const std::string_view className) const {
        std::uintptr_t childAddress = FindFirstChildOfClassAddress(className);
        if (childAddress != 0)
            return std::make_unique<Instance>(childAddress, handle);
        return nullptr;
    }

    bool SetBytecode(const std::string& compressedBytecode, bool revertBytecode = false) const {
        if (ClassName() != "LocalScript" && ClassName() != "ModuleScript")
            return false;

        std::uintptr_t embeddedSourceOffset = (ClassName() == "LocalScript") ? offsets::LocalScriptEmbedded : offsets::ModuleScriptEmbedded;
        std::uintptr_t embeddedPtr = read_memory<std::uintptr_t>(_Self + embeddedSourceOffset, handle);

        if (revertBytecode) {
            std::uintptr_t originalBytecodePtr = read_memory<std::uintptr_t>(embeddedPtr + offsets::Bytecode, handle);
            std::uint64_t originalSize = read_memory<std::uint64_t>(embeddedPtr + offsets::BytecodeSize, handle);

            std::thread([embeddedPtr, originalBytecodePtr, originalSize, handle = this->handle]() {
                Sleep(850);
                write_memory<std::uintptr_t>(embeddedPtr + offsets::Bytecode, originalBytecodePtr, handle);
                write_memory<std::uint64_t>(embeddedPtr + offsets::BytecodeSize, originalSize, handle);
            }).detach();
        }

        LPVOID allocatedAddress = VirtualAllocEx(handle, nullptr, compressedBytecode.size(), MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
        if (allocatedAddress == 0)
            return false;

        DWORD oldProtection;
        DWORD d;

        VirtualProtectEx(handle, allocatedAddress, sizeof(compressedBytecode.c_str()), PAGE_READWRITE, &oldProtection);
        NtWriteVirtualMemory(handle, allocatedAddress, (PVOID)compressedBytecode.c_str(), (ULONG)compressedBytecode.size(), nullptr);

        return VirtualProtectEx(handle, allocatedAddress, sizeof(compressedBytecode.c_str()), oldProtection, &d)
            && write_memory<std::uintptr_t>(embeddedPtr + offsets::Bytecode, reinterpret_cast<std::uintptr_t>(allocatedAddress), handle)
            && write_memory<std::uint64_t>(embeddedPtr + offsets::BytecodeSize, compressedBytecode.size(), handle);
    }

    std::string GetBytecode() const;

    void UnlockModule() const {
        if (ClassName() == "ModuleScript") {
            write_memory<std::uintptr_t>(Self() + offsets::ModuleFlags, 0x100000000, handle);
            write_memory<std::uintptr_t>(Self() + offsets::IsCoreScript, 0x1, handle);
        }
    }

    std::vector<std::string> GetProperties() const {
        std::vector<std::string> Properties;
        {
            std::uintptr_t ClassDescriptor = read_memory<std::uintptr_t>(_Self + offsets::ClassDescriptor, handle);

            std::uintptr_t PropertiesStart = read_memory<std::uintptr_t>(ClassDescriptor + 0x28, handle);
