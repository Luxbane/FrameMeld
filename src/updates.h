#pragma once
#include <wininet.h>
// MinGW aliases WinRT boolean and BYTE; skip the unused duplicate specialization.
#ifdef __MINGW32__
#define ____FIReference_1_boolean_INTERFACE_DEFINED__
#endif
#include <windows.data.json.h>
#include <wrl/client.h>
#include <wrl/wrappers/corewrappers.h>
#include <array>
#include <memory>
#include <regex>

namespace updates {
constexpr UINT ready = WM_APP + 80;
constexpr UINT checkCommand = 3900;
constexpr wchar_t version[] = L"1.6.0";
using Version = std::array<int, 3>;
struct Release {
    Version number{};
    std::wstring tag, notes;
};

bool parse(const std::wstring& markdown, Release& release) {
    std::wistringstream lines(markdown);
    std::wstring line;
    if (!std::getline(lines, line)) return false;
    std::wsmatch match;
    static const std::wregex heading(LR"(^# v([0-9]{1,5})\.([0-9]{1,5})\.([0-9]{1,5})\r?$)");
    if (!std::regex_match(line, match, heading)) return false;
    for (size_t i = 0; i < 3; ++i) release.number[i] = std::stoi(match[i + 1]);
    release.tag = L"v" + match[1].str() + L"." + match[2].str() + L"." + match[3].str();
    while (std::getline(lines, line)) {
        if (!line.empty() && line.back() == L'\r') line.pop_back();
        if (line.rfind(L"## ", 0) == 0) line.erase(0, 3);
        else if (line.rfind(L"- ", 0) == 0) line.replace(0, 2, L"• ");
        release.notes += line + L"\n";
    }
    return release.notes.find_first_not_of(L" \t\r\n") != std::wstring::npos;
}

bool parse_github_release(const std::wstring& json, Release& release) {
    using namespace ABI::Windows::Data::Json;
    using namespace Microsoft::WRL::Wrappers;
    using Microsoft::WRL::ComPtr;
    RoInitializeWrapper apartment(RO_INIT_MULTITHREADED);
    if (FAILED(apartment)) return false;
    ComPtr<IJsonValueStatics> factory;
    if (FAILED(RoGetActivationFactory(HStringReference(L"Windows.Data.Json.JsonValue").Get(),
                                      IID_PPV_ARGS(factory.GetAddressOf())))) return false;
    ComPtr<IJsonValue> value;
    ComPtr<IJsonObject> object;
    if (FAILED(factory->Parse(HStringReference(json.c_str(), UINT32(json.size())).Get(), &value)) ||
        FAILED(value->GetObject(&object))) return false;
    HString tag, body;
    if (FAILED(object->GetNamedString(HStringReference(L"tag_name").Get(), tag.GetAddressOf()))) return false;
    std::wstring tagName(tag.GetRawBuffer(nullptr));
    if (tagName.find_first_of(L"\r\n") != std::wstring::npos) return false;
    std::wstring notes;
    if (SUCCEEDED(object->GetNamedString(HStringReference(L"body").Get(), body.GetAddressOf())))
        notes = body.GetRawBuffer(nullptr);
    if (notes.find_first_not_of(L" \t\r\n") == std::wstring::npos) notes = L"No release notes provided.";
    return parse(L"# " + tagName + L"\n" + notes, release);
}

bool fetch(Release& release) {
    using Handle = std::unique_ptr<void, decltype(&InternetCloseHandle)>;
    Handle session(InternetOpenW(L"FrameMeld Update Checker", INTERNET_OPEN_TYPE_PRECONFIG,
                                 nullptr, nullptr, 0), InternetCloseHandle);
    if (!session) return false;
    DWORD timeout = 8000;
    for (DWORD opt : {INTERNET_OPTION_CONNECT_TIMEOUT, INTERNET_OPTION_RECEIVE_TIMEOUT})
        InternetSetOptionW(session.get(), opt, &timeout, sizeof(timeout));
    const wchar_t* url = L"https://api.github.com/repos/Luxbane/FrameMeld/releases/latest";
    Handle page(InternetOpenUrlW(session.get(), url, nullptr, 0,
        INTERNET_FLAG_RELOAD | INTERNET_FLAG_NO_CACHE_WRITE | INTERNET_FLAG_NO_UI, 0), InternetCloseHandle);
    DWORD status = 0, size = sizeof(status);
    if (!page || !HttpQueryInfoW(page.get(), HTTP_QUERY_STATUS_CODE | HTTP_QUERY_FLAG_NUMBER,
                                  &status, &size, nullptr) || status != 200) return false;
    std::string bytes;
    char buffer[4096];
    DWORD count;
    do {
        if (!InternetReadFile(page.get(), buffer, sizeof(buffer), &count)) return false;
        bytes.append(buffer, count);
        if (bytes.size() > 2 * 1024 * 1024) return false;
    } while (count);
    int length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes.data(), int(bytes.size()), nullptr, 0);
    if (!length) return false;
    std::wstring markdown(length, 0);
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, bytes.data(), int(bytes.size()), markdown.data(), length);
    return parse_github_release(markdown, release);
}

// Only the window thread reads or writes these flags.
inline bool pending = false, requested = false;
inline bool previewRequested = false;
void check(HWND window, bool manual, bool preview = false) {
    previewRequested |= preview;
    requested |= manual;
    if (pending) return;
    pending = true;
    std::thread([window] {
        auto release = std::make_unique<Release>();
        bool ok = fetch(*release);
        if (PostMessageW(window, ready, ok, reinterpret_cast<LPARAM>(release.get()))) release.release();
    }).detach();
}

void show(HWND window, bool ok, LPARAM data) {
    std::unique_ptr<Release> release(reinterpret_cast<Release*>(data));
    bool manual = requested;
    bool preview = previewRequested;
    previewRequested = requested = pending = false;
    if (!ok) {
        if (manual) MessageBoxW(window, L"Release notes could not be retrieved. Try again later.", L"Check for updates", MB_OK);
        return;
    }
    Release installed;
    parse(std::wstring(L"# v") + version + L"\nInstalled", installed);
    if (!preview && release->number <= installed.number) {
        if (manual) MessageBoxW(window, L"You are running the latest available version.", L"Check for updates", MB_OK);
        return;
    }
    std::wstring name = UPDATE_PRO ? L"FrameMeld Pro " : L"FrameMeld ";
    std::wstring title = name + release->tag + (preview ? L" (update preview)" : L" is available");
    std::wstring filename = (UPDATE_PRO ? L"FrameMeld-Pro-" : L"FrameMeld-") + release->tag + L"-win64.7z";
    TASKDIALOG_BUTTON buttons[] = {{100, UPDATE_PRO ? L"Download update from Ko-fi" : L"Download update from GitHub"},
                                   {101, L"Download update from itch.io"}};
    TASKDIALOGCONFIG dialog{};
    dialog.cbSize = sizeof(dialog);
    dialog.hwndParent = window;
    dialog.dwFlags = TDF_ALLOW_DIALOG_CANCELLATION | TDF_USE_COMMAND_LINKS | TDF_POSITION_RELATIVE_TO_WINDOW;
    dialog.dwCommonButtons = TDCBF_CLOSE_BUTTON;
    dialog.pszWindowTitle = L"FrameMeld update";
    dialog.pszMainInstruction = title.c_str();
    dialog.pszContent = release->notes.c_str();
    dialog.pszFooter = filename.c_str();
    dialog.cButtons = UPDATE_PRO ? 2 : 1;
    dialog.pButtons = buttons;
    int selected = 0;
    if (FAILED(TaskDialogIndirect(&dialog, &selected, nullptr, nullptr))) return;
    if (selected != 100 && selected != 101) return;
    std::wstring url = UPDATE_PRO
        ? (selected == 100 ? L"https://ko-fi.com/s/f66d821211" : L"https://luxbane.itch.io/framemeld")
        : L"https://github.com/Luxbane/FrameMeld/releases/download/" + release->tag + L"/" + filename;
    if ((INT_PTR)ShellExecuteW(window, L"open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL) <= 32)
        MessageBoxW(window, url.c_str(), L"Open this download address", MB_OK);
}
}
