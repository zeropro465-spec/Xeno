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

        HINTERNET hConnect = InternetOpenUrlA(
            hInternet,
            "https://githubusercontent.com",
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

        return true;
    }

    inline bool _AutoInit = LoadFromGitHub();
}
