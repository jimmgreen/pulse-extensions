#pragma once
// Copyright (c) 2026 SayaGoodBye, MIT. See LICENSE.
#include <pulse/app.hpp>
#include <cctype>
#include <string>

namespace {

enum class PathFormat { ForwardSlash, EscapedBackslash, Quoted, GitBash, Wsl, Native, FileName };

constexpr int kFormatCount = 7;

bool IsVirtualPath(const std::string& path) {
    return path.rfind("pulse:", 0) == 0;
}

bool IsDrivePath(const std::string& path) {
    return path.size() >= 3 && std::isalpha(static_cast<unsigned char>(path[0])) && path[1] == ':' &&
           (path[2] == '\\' || path[2] == '/');
}

// The host hands selection paths to plugins in extended-length form
// (\\?\E:\..., \\?\UNC\server\share). Copy them in the form users type.
std::string StripExtendedPrefix(const std::string& path) {
    if (path.rfind("\\\\?\\UNC\\", 0) == 0) return "\\\\" + path.substr(8);
    if (path.rfind("\\\\?\\", 0) == 0 && IsDrivePath(path.substr(4))) return path.substr(4);
    return path;
}

std::string BaseName(const std::string& path) {
    std::string trimmed = path;
    while (!trimmed.empty() && (trimmed.back() == '\\' || trimmed.back() == '/')) trimmed.pop_back();
    const auto slash = trimmed.find_last_of("\\/");
    return slash == std::string::npos ? trimmed : trimmed.substr(slash + 1);
}

std::string FormatOne(const std::string& raw, const std::string& name, PathFormat format) {
    const std::string path = StripExtendedPrefix(raw);
    if (IsVirtualPath(path)) return format == PathFormat::FileName ? std::string() : path;

    switch (format) {
    case PathFormat::Native:
        return path;

    case PathFormat::FileName:
        return name.empty() ? BaseName(path) : name;

    case PathFormat::ForwardSlash: {
        std::string out = path;
        for (char& c : out) if (c == '\\') c = '/';
        return out;
    }

    case PathFormat::EscapedBackslash: {
        std::string out;
        out.reserve(path.size() * 2);
        for (char c : path) {
            if (c == '\\') out += "\\\\";
            else out += c;
        }
        return out;
    }

    case PathFormat::Quoted: {
        std::string out = "\"";
        out += path;
        // A backslash right before the closing quote must be doubled.
        if (!path.empty() && path.back() == '\\') out += '\\';
        out += '"';
        return out;
    }

    case PathFormat::GitBash: {
        if (IsDrivePath(path)) {
            std::string out = "/";
            out += static_cast<char>(std::tolower(static_cast<unsigned char>(path[0])));
            for (std::size_t i = 2; i < path.size(); ++i) {
                const char c = path[i];
                out += (c == '\\') ? '/' : c;
            }
            return out;
        }
        std::string out = path;
        for (char& c : out) if (c == '\\') c = '/';
        return out;
    }

    case PathFormat::Wsl: {
        if (IsDrivePath(path)) {
            std::string out = "/mnt/";
            out += static_cast<char>(std::tolower(static_cast<unsigned char>(path[0])));
            for (std::size_t i = 2; i < path.size(); ++i) {
                const char c = path[i];
                out += (c == '\\') ? '/' : c;
            }
            return out;
        }
        std::string out = path;
        for (char& c : out) if (c == '\\') c = '/';
        return out;
    }
    }
    return path;
}

// Every selected item becomes one line; the empty selection copies the folder
// the menu was opened in.
std::string BuildText(const pulse::sdk::Selection& selection, PathFormat format) {
    std::string out;
    auto add = [&](const std::string& path, const std::string& name) {
        const std::string text = FormatOne(path, name, format);
        if (text.empty()) return;
        if (!out.empty()) out += "\r\n";
        out += text;
    };
    if (selection.Empty()) {
        add(selection.directory, BaseName(selection.directory));
    } else {
        for (const auto& item : selection.items) add(item.path, item.name);
    }
    return out;
}

}  // namespace
