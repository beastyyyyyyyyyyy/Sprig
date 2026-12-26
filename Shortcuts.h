#pragma once
// User-level Windows shell shortcuts. Only an explicit toggle or command
// creates a link, and a matching description protects unrelated links.
namespace shortcuts {
enum class Kind { Programs, Startup };
enum class State { Missing, Ours, Conflict };
constexpr wchar_t description[] = L"Sprig study timer and planner";

wstring path(Kind kind) {
#if defined(TESTING) || defined(BENCHMARK)
    return file + (kind == Kind::Startup ? L".startup.lnk" : L".menu.lnk");
#else
    PWSTR folder = nullptr;
    if (FAILED(SHGetKnownFolderPath(kind == Kind::Startup ? FOLDERID_Startup : FOLDERID_Programs,
                                    KF_FLAG_CREATE, nullptr, &folder)))
        return {};
    wstring result = wstring(folder) + L"\\Sprig.lnk";
    CoTaskMemFree(folder);
    return result;
#endif
}
struct Link {
    HRESULT init = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    IShellLinkW *link = nullptr;
    IPersistFile *persist = nullptr;
    Link() {
        if (SUCCEEDED(init) && SUCCEEDED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER,
                                                          IID_PPV_ARGS(&link))))
            link->QueryInterface(IID_PPV_ARGS(&persist));
    }
    ~Link() {
        if (persist)
            persist->Release();
        if (link)
            link->Release();
        if (SUCCEEDED(init))
            CoUninitialize();
    }
    Link(const Link &) = delete;
    Link &operator=(const Link &) = delete;
};
State check(const wstring &dest) {
    if (dest.empty())
        return State::Conflict;
    DWORD flags = GetFileAttributesW(dest.c_str());
    if (flags == INVALID_FILE_ATTRIBUTES)
        return GetLastError() == ERROR_FILE_NOT_FOUND ? State::Missing : State::Conflict;
    if (flags & (FILE_ATTRIBUTE_DIRECTORY | FILE_ATTRIBUTE_REPARSE_POINT))
        return State::Conflict;
    Link obj;
    wchar_t value[MAX_PATH] = {};
    if (obj.persist && SUCCEEDED(obj.persist->Load(dest.c_str(), STGM_READ)) &&
        SUCCEEDED(obj.link->GetDescription(value, MAX_PATH)) && wcscmp(value, description) == 0)
        return State::Ours;
    return State::Conflict;
}
bool set(Kind kind, bool enabled) {
    wstring dest = path(kind);
    State old = check(dest);
    if (old == State::Conflict)
        return false;
    if (!enabled) {
        if (old == State::Missing)
            return true;
        if (!DeleteFileW(dest.c_str()))
            return false;
    } else {
        wchar_t target[MAX_PATH];
        DWORD n = GetModuleFileNameW(nullptr, target, MAX_PATH);
        if (!n || n >= MAX_PATH)
            return false;
        Link obj;
        if (!obj.persist || FAILED(obj.link->SetPath(target)) ||
            FAILED(obj.link->SetDescription(description)) ||
            FAILED(obj.link->SetWorkingDirectory(
                wstring(target).substr(0, wstring(target).find_last_of(L'\\')).c_str())) ||
            FAILED(obj.link->SetIconLocation(target, 0)) || FAILED(obj.persist->Save(dest.c_str(), TRUE)))
            return false;
    }
#if !defined(TESTING) && !defined(BENCHMARK)
    SHChangeNotify(!enabled                ? SHCNE_DELETE
                   : old == State::Missing ? SHCNE_CREATE
                                           : SHCNE_UPDATEITEM,
                   SHCNF_PATHW, dest.c_str(), nullptr);
#endif
    return true;
}
bool enabled(Kind kind) {
    return check(path(kind)) == State::Ours;
}
} // namespace shortcuts
