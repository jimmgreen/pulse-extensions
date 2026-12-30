// Original plugin Copyright (c) 2026 SayaGoodBye, MIT. See LICENSE.
// Pulse compatibility build 1.0.1 for the published v1.0.64 SDK.
// PathFormats - copy the current selection (or folder) as text in several
// formats. Built on pulse/app.hpp so the whole plugin stays inside the DLL;
// only the public C ABI is used.
//
// Menu (right-click a file, folder, or empty space):
//   Path formats
//     Forward slashes   E:/A_software/Pulse/SDK
//     Escaped           E:\\A_software\\Pulse\\SDK
//     Quoted            "E:\A_software\Pulse\SDK"
//     Git Bash          /e/A_software/Pulse/SDK
//     WSL               /mnt/e/A_software/Pulse/SDK
//     Windows as-is     E:\A_software\Pulse\SDK
//     File name         SDK
//
// Several items copy one line each. Settings > Extensions > Path formats picks
// every row's place in that submenu; a new order applies after Pulse restarts.
#include <pulse/app.hpp>
static_assert(PULSE_SDK_PREVIEW == 3, "Use the public Pulse v1.0.64 SDK headers for this store build");
#include <pulse/kit.hpp>

#include <windows.h>

#include <algorithm>
#include <array>
#include <cstring>
#include <cctype>
#include <climits>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

using namespace pulse::sdk;

// The v1.0.64 preview-3 command builder has no group icon.
#if defined(PULSE_SDK_PREVIEW) && PULSE_SDK_PREVIEW == 3
#define PULSE_PLUGIN_NO_GROUP_ICON 1
#endif

#include "path_formats.h"

namespace {

bool SetClipboardUtf8(const std::string& utf8) {
    if (utf8.empty() || utf8.size() > INT_MAX || utf8.find('\0') != std::string::npos) return false;
    const int bytes = static_cast<int>(utf8.size());
    const int count = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8.data(), bytes, nullptr, 0);
    if (count <= 0) return false;
    // Prepare the entire value before taking ownership of the clipboard.
    auto block = GlobalAlloc(GMEM_MOVEABLE, (static_cast<size_t>(count) + 1) * sizeof(wchar_t));
    if (!block) return false;
    auto* text = static_cast<wchar_t*>(GlobalLock(block));
    bool ready = false;
    if (text) {
        ready = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, utf8.data(), bytes, text, count) == count;
        text[count] = 0;
        GlobalUnlock(block);
    }
    // Use a thread-owned message-only window when setting clipboard data.
    HWND owner = ready ? CreateWindowExW(0, L"STATIC", L"", 0, 0, 0, 0, 0, HWND_MESSAGE,
                                         nullptr, GetModuleHandleW(nullptr), nullptr) : nullptr;
    bool copied = false;
    if (owner) {
        if (OpenClipboard(owner)) {
            copied = EmptyClipboard() && SetClipboardData(CF_UNICODETEXT, block) != nullptr;
            CloseClipboard();
        }
        DestroyWindow(owner);
    }
    if (!copied) GlobalFree(block);
    return copied;
}

}  // namespace

class PathFormats : public App {
public:
    using App::App;

    LocalText Name() const override { return Tr("路径格式", "路徑格式", "Path formats"); }

    PulseStatus OnStart() override {
        group_ = Tr("路径格式", "路徑格式", "Path formats");
        RegisterIcons();

        // Settings load asynchronously on first start; register the menu once
        // the saved order is readable so it matches what the page shows.
        if (Settings().Ready() || !Settings().Available()) {
            RegisterCommands();
        } else {
            Settings().OnReady([this] { RegisterCommands(); });
        }

        (void)SettingsPage(SettingsPageSpec{
            Name(),
            [this] { return SettingsTree(); },
            PositionDefaults(),
            {},
        });
        // Toggling a menu row rewrites its setting; apply visibility at once.
        Settings().OnChanged([this] { ApplyVisibility(); });
        return PULSE_OK;
    }

private:
    struct Entry {
        const char* id;
        const char* pos_key;
        LocalText title;
        PathFormat format;
        int default_pos;
    };

    std::vector<Entry> Entries() const {
        return {
            {"copy.forward", "pos.forward", Tr("正斜杠（/）", "正斜線（/）", "Forward slashes (/)"),
             PathFormat::ForwardSlash, 0},
            {"copy.escaped", "pos.escaped", Tr("双反斜杠（\\\\）", "雙反斜線（\\\\）", "Escaped backslashes (\\\\)"),
             PathFormat::EscapedBackslash, 1},
            {"copy.quoted", "pos.quoted", Tr("带引号（\"...\"）", "帶引號（\"...\"）", "Quoted (\"...\")"),
             PathFormat::Quoted, 2},
            {"copy.gitbash", "pos.gitbash", Tr("Git Bash（/e/...）", "Git Bash（/e/...）", "Git Bash (/e/...)"),
             PathFormat::GitBash, 3},
            {"copy.wsl", "pos.wsl", Tr("WSL（/mnt/e/...）", "WSL（/mnt/e/...）", "WSL (/mnt/e/...)"),
             PathFormat::Wsl, 4},
            {"copy.native", "pos.native", Tr("Windows 原样", "Windows 原樣", "Windows as-is"),
             PathFormat::Native, 5},
            {"copy.filename", "pos.filename", Tr("文件名", "檔名", "File name"),
             PathFormat::FileName, 6},
        };
    }

    std::vector<std::pair<std::string, std::string>> PositionDefaults() const {
        std::vector<std::pair<std::string, std::string>> keys;
        for (const auto& entry : Entries()) {
            keys.emplace_back(entry.pos_key, std::to_string(entry.default_pos));
            keys.emplace_back(VisKey(entry.id), "0");
        }
        return keys;
    }

    static std::string VisKey(const char* id) { return std::string("vis.") + id; }

    // 0 = shown, 1 = hidden.
    bool RowHidden(const char* id) { return Settings().GetInt(VisKey(id), 0) != 0; }

    void ApplyVisibility() {
        if (!commands_registered_) return;
        for (const auto& entry : Entries()) {
            if (CommandHandle* handle = FindCommand(entry.id)) handle->SetHidden(RowHidden(entry.id));
        }
    }

    int Position(const char* key, int fallback) {
        const int64_t value = Settings().GetInt(key, fallback);
        return static_cast<int>(std::clamp<int64_t>(value, 0, kFormatCount - 1));
    }

    void RegisterCommands() {
        if (commands_registered_) return;
        commands_registered_ = true;
        auto entries = Entries();
        std::stable_sort(entries.begin(), entries.end(), [this](const Entry& a, const Entry& b) {
            return Position(a.pos_key, a.default_pos) < Position(b.pos_key, b.default_pos);
        });
        for (const auto& entry : entries) AddCommand(entry.id, entry.title, entry.format);
        ApplyVisibility();
    }

    void AddCommand(const char* id, LocalText title, PathFormat format) {
        auto run = [this, format](const Selection& selection) { CopySelection(selection, format); };
        // The grouped submenu needs PULSE_COMMAND_GROUP_SUBMENU; a host that
        // refuses it still gets the flat group.
        auto build = [&](bool grouped) {
            CommandBuilder cmd = Command(id, title);
            cmd.Anything(0, 4096).Background().Group(group_, grouped);
#if !defined(PULSE_PLUGIN_NO_GROUP_ICON)
            cmd.GroupIcon(group_icon_id_);
#endif
            cmd.Icon(IconFor(format));
            return cmd.Run(run);
        };
        if (build(true) != PULSE_OK) build(false);
    }

    struct IconLayerSpec {
        const char* path;
        uint32_t flags;
        int stroke_milli;
    };

    static constexpr std::size_t Index(PathFormat format) noexcept {
        return static_cast<std::size_t>(format);
    }

    // Each item gets a glyph that matches what it writes; the host's link icon
    // stays the fallback when the icons interface is unavailable.
    void RegisterIcons() {
        icon_ids_.fill(PULSE_ICON_PATH);
        group_icon_id_ = PULSE_ICON_PATH;
        auto* icons = Icons();
        if (!icons || !icons->Available()) return;

        static const IconLayerSpec kGroup[] = {
            {"M4.5 4 L8.5 12", PULSE_ICON_DRAW_STROKE, 1600},
            {"M9.5 4 L13.5 12", PULSE_ICON_DRAW_STROKE, 1600}};
        group_icon_id_ = RegisterIcon(*icons, group_reg_, "backslashes", kGroup, 2);
        icon_ids_[Index(PathFormat::EscapedBackslash)] = group_icon_id_;

        static const IconLayerSpec kForward[] = {{"M5 13 L11 3", PULSE_ICON_DRAW_STROKE, 1500}};
        icon_ids_[Index(PathFormat::ForwardSlash)] =
            RegisterIcon(*icons, icon_regs_[0], "slash-forward", kForward, 1);
        static const IconLayerSpec kNative[] = {{"M5 3 L11 13", PULSE_ICON_DRAW_STROKE, 1500}};
        icon_ids_[Index(PathFormat::Native)] =
            RegisterIcon(*icons, icon_regs_[1], "slash-back", kNative, 1);
        static const IconLayerSpec kQuote[] = {
            {"M 7.13 3.94 C 5.83 4.59 4.74 6.04 4.60 7.64 C 6.26 7.64 7.57 8.51 7.57 9.88 C 7.57 11.12 6.48 12.06 5.03 12.06 C 3.58 12.06 2.50 10.97 2.50 9.52 C 2.50 6.55 4.52 4.23 7.13 3.94 Z", PULSE_ICON_DRAW_FILL | PULSE_ICON_DRAW_CLOSED, 0},
            {"M 13.37 3.94 C 12.06 4.59 10.98 6.04 10.83 7.64 C 12.50 7.64 13.80 8.51 13.80 9.88 C 13.80 11.12 12.72 12.06 11.27 12.06 C 9.82 12.06 8.73 10.97 8.73 9.52 C 8.73 6.55 10.76 4.23 13.37 3.94 Z", PULSE_ICON_DRAW_FILL | PULSE_ICON_DRAW_CLOSED, 0}};
        icon_ids_[Index(PathFormat::Quoted)] =
            RegisterIcon(*icons, icon_regs_[2], "quote", kQuote, 2);
        static const IconLayerSpec kDollar[] = {
            {"M11 5.5 C9 4 6 4 6 6.5 C6 9 10 9.5 10 11.5 C10 13 7 13 5.5 11.5",
             PULSE_ICON_DRAW_STROKE, 1500},
            {"M8 3 L8 14", PULSE_ICON_DRAW_STROKE, 1500}};
        icon_ids_[Index(PathFormat::GitBash)] =
            RegisterIcon(*icons, icon_regs_[3], "dollar", kDollar, 2);
        static const IconLayerSpec kPrompt[] = {
            {"M4 5 L8 8 L4 11", PULSE_ICON_DRAW_STROKE, 1500},
            {"M9 12 H12.5", PULSE_ICON_DRAW_STROKE, 1500}};
        icon_ids_[Index(PathFormat::Wsl)] =
            RegisterIcon(*icons, icon_regs_[4], "prompt", kPrompt, 2);
        static const IconLayerSpec kFile[] = {
            {"M4 2.5 H9 L12 5.5 V13.5 H4 Z", PULSE_ICON_DRAW_STROKE, 1500},
            {"M9 2.5 V5.5 H12", PULSE_ICON_DRAW_STROKE, 1500}};
        icon_ids_[Index(PathFormat::FileName)] =
            RegisterIcon(*icons, icon_regs_[5], "file", kFile, 2);
    }

    static uint32_t RegisterIcon(IconsClient& icons, IconRegistration& reg, const char* name,
                                 const IconLayerSpec* specs, std::size_t count) {
        std::vector<PulseIconLayer> layers;
        layers.reserve(count);
        for (std::size_t i = 0; i < count; ++i) {
            const char* path = specs[i].path;
            layers.push_back({sizeof(PulseIconLayer), specs[i].flags,
                              {path, static_cast<uint32_t>(std::strlen(path))},
                              PULSE_ICON_COLOR_INHERIT, 0,
                              static_cast<uint32_t>(specs[i].stroke_milli < 0 ? 0 : specs[i].stroke_milli),
                              0});
        }
        const PulseIconDescriptor descriptor{sizeof(PulseIconDescriptor), 16000,
                                             {name, static_cast<uint32_t>(std::strlen(name))},
                                             layers.data(), static_cast<uint32_t>(layers.size()), 0};
        return reg.Register(icons.TableV1(), descriptor) == PULSE_OK ? reg.Id() : PULSE_ICON_PATH;
    }

    uint32_t IconFor(PathFormat format) const {
        return icon_ids_[static_cast<std::size_t>(format)];
    }

    ModelTree SettingsTree() {
        using namespace kit;
        const std::vector<std::string> places = {"1", "2", "3", "4", "5", "6", "7"};
        const std::vector<std::string> states = {Text(Tr("显示", "顯示", "Shown")),
                                                 Text(Tr("隐藏", "隱藏", "Hidden"))};
        std::vector<ModelNode> toggles;
        std::vector<ModelNode> rows;
        for (const auto& entry : Entries()) {
            toggles.push_back(ChoiceRow(std::string("vis.") + entry.id, Text(entry.title), {},
                                        VisKey(entry.id), states, "icon:eye"));
            rows.push_back(ChoiceRow(std::string("row.") + entry.id, Text(entry.title), {}, entry.pos_key,
                                     places, "icon:path"));
        }
        return ModelTree(Page("page", {
            Section("commands", Text(Tr("右键菜单命令", "右鍵選單命令", "Context menu commands")),
                    std::move(toggles),
                    Text(Tr("逐项显示或隐藏；修改即时生效。", "逐項顯示或隱藏；修改即時生效。",
                            "Show or hide each item; changes apply immediately."))),
            Section("order", Text(Tr("菜单顺序", "選單順序", "Menu order")), std::move(rows),
                    Text(Tr("选择每项在右键菜单中的位置；相同位置按默认顺序排列。",
                            "選擇每項在右鍵選單中的位置；相同位置依預設順序排列。",
                            "Pick each item's place in the context menu; ties keep the default order."))),
            Section("apply", Text(Tr("生效", "生效", "Apply")), {
                Notice("restart", "informational",
                       Text(Tr("修改顺序后重启 Pulse 生效。", "修改順序後重新啟動 Pulse 生效。",
                               "Restart Pulse for a new order to take effect."))),
            }),
        }));
    }

    void CopySelection(const Selection& selection, PathFormat format) {
        const std::string text = BuildText(selection, format);
        if (text.empty()) return;
        const bool file_names = format == PathFormat::FileName;
        if (SetClipboardUtf8(text)) {
            Toast(Text(file_names ? Tr("已复制文件名", "已複製檔名", "File name copied")
                                  : Tr("已复制路径", "已複製路徑", "Path copied")),
                  Tone::Success);
        } else {
            Toast(Text(Tr("无法写入剪贴板", "無法寫入剪貼簿", "Could not copy to the clipboard")), Tone::Error);
        }
    }

    LocalText group_;
    uint32_t group_icon_id_ = PULSE_ICON_PATH;
    IconRegistration group_reg_;
    IconRegistration icon_regs_[6];
    std::array<uint32_t, 7> icon_ids_{};
    bool commands_registered_ = false;
};

PULSE_APP(PathFormats)
