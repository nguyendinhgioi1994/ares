#include <nall/path.hpp>

#if defined(PLATFORM_WINDOWS)
  #include <shlobj.h>
#elif defined(PLATFORM_MACOS)
  #include <CoreFoundation/CFBundle.h>
#endif

namespace nall::Path {

NALL_HEADER_INLINE auto program() -> string {
  #if defined(PLATFORM_WINDOWS)
  wchar_t path[PATH_MAX] = L"";
  GetModuleFileName(nullptr, path, PATH_MAX);
  string result = (const char*)utf8_t(path);
  result.transform("\\", "/");
  return Path::real(result);
  #else
  #if defined(PLATFORM_MACOS)
  if (CFBundleRef bundle = CFBundleGetMainBundle()) {
    char path[PATH_MAX] = "";
    CFURLRef url = CFBundleCopyBundleURL(bundle);
    CFURLGetFileSystemRepresentation(url, true, reinterpret_cast<UInt8*>(path), sizeof(path));
    CFRelease(url);
    return Path::real(path);
  }
  #endif
  char exe[PATH_MAX];
  ssize_t count = readlink("/proc/self/exe", exe, PATH_MAX - 1);
  if(count >= 0) {
    exe[count] = '\0';
    return Path::real(exe);
  } else {
    Dl_info info;
    dladdr((void*)&program, &info);
    return Path::real(info.dli_fname);
  }
  #endif
}

NALL_HEADER_INLINE auto resources() -> string {
  #if defined(PLATFORM_MACOS)
  if (CFBundleRef bundle = CFBundleGetMainBundle()) {
    char path[PATH_MAX] = "";
    CFURLRef url = CFBundleCopyBundleURL(bundle);
    CFURLGetFileSystemRepresentation(url, true, reinterpret_cast<UInt8*>(path), sizeof(path));
    CFRelease(url);
    return string(path).append("/Contents/Resources/");
  }
  #endif
  return program();
}

NALL_HEADER_INLINE auto root() -> string {
  #if defined(PLATFORM_WINDOWS)
  wchar_t path[PATH_MAX] = L"";
  SHGetFolderPathW(nullptr, CSIDL_WINDOWS | CSIDL_FLAG_CREATE, nullptr, 0, path);
  string result = (const char*)utf8_t(path);
  result.transform("\\", "/");
  return slice(result, 0, 3);
  #else
  return "/";
  #endif
}

NALL_HEADER_INLINE auto user() -> string {
  #if defined(PLATFORM_WINDOWS)
  wchar_t path[PATH_MAX] = L"";
  SHGetFolderPathW(nullptr, CSIDL_PROFILE | CSIDL_FLAG_CREATE, nullptr, 0, path);
  string result = (const char*)utf8_t(path);
  result.transform("\\", "/");
  #else
  // iOS: app sandbox KHÔNG có passwd entry nên getpwuid(getuid()) trả nullptr; deref pw_dir sẽ
  // SIGSEGV NGAY lúc static-init của mia (trước main). Rớt về $HOME (iOS trỏ vào thư mục sandbox).
  struct passwd* userinfo = getpwuid(getuid());
  string result = userinfo ? userinfo->pw_dir : "";
  if(!result) if(const char* home = getenv("HOME")) result = home;
  #endif
  if(!result) result = ".";
  if(!result.endsWith("/")) result.append("/");
  return result;
}

NALL_HEADER_INLINE auto desktop(string_view name) -> string {
  #if defined(PLATFORM_WINDOWS)
  wchar_t path[PATH_MAX] = L"";
  SHGetFolderPathW(nullptr, CSIDL_DESKTOP | CSIDL_FLAG_CREATE, nullptr, 0, path);
  string result = (const char*)utf8_t(path);
  result.transform("\\", "/");
  #elif defined(PLATFORM_MACOS)
  string result = {user(), "Desktop/"};
  #else
  string result;
  if(const char *env = getenv("XDG_DESKTOP_DIR")) {
    result = string(env);
  } else {
    result = {user(), "Desktop/"};
  }
  #endif
  if(!result) result = ".";
  if(!result.endsWith("/")) result.append("/");
  return result.append(name);
}

NALL_HEADER_INLINE auto userSettings() -> string {
  #if defined(PLATFORM_WINDOWS)
  wchar_t path[PATH_MAX] = L"";
  SHGetFolderPathW(nullptr, CSIDL_APPDATA | CSIDL_FLAG_CREATE, nullptr, 0, path);
  string result = (const char*)utf8_t(path);
  result.transform("\\", "/");
  #elif defined(PLATFORM_MACOS)
  string result = {Path::user(), "Library/Application Support/"};
  #else
  string result;
  if(const char *env = getenv("XDG_CONFIG_HOME")) {
    result = string(env);
  } else {
    result = {Path::user(), ".config/"};
  }
  #endif
  if(!result) result = ".";
  if(!result.endsWith("/")) result.append("/");
  return result;
}

NALL_HEADER_INLINE auto userData() -> string {
  // XDG_DATA_HOME ưu tiên trên MỌI nền tảng: đây là cách app trỏ ares vào thư mục database riêng
  // (xem IosEmulatorData / AresDataInstaller). Nhánh PLATFORM_MACOS gốc bỏ qua biến này nên trên iOS
  // ares sẽ tra nhầm ~/Library/Application Support thay vì thư mục app đã cài .bml. macOS desktop
  // thường không đặt biến này nên hành vi cũ giữ nguyên.
  string result;
  if(const char* env = getenv("XDG_DATA_HOME")) {
    result = string(env);
  } else {
  #if defined(PLATFORM_WINDOWS)
  wchar_t path[PATH_MAX] = L"";
  SHGetFolderPathW(nullptr, CSIDL_LOCAL_APPDATA | CSIDL_FLAG_CREATE, nullptr, 0, path);
  result = (const char*)utf8_t(path);
  result.transform("\\", "/");
  #elif defined(PLATFORM_MACOS)
  result = {Path::user(), "Library/Application Support/"};
  #else
  result = {Path::user(), ".local/share/"};
  #endif
  }
  if(!result) result = ".";
  if(!result.endsWith("/")) result.append("/");
  return result;
}

NALL_HEADER_INLINE auto sharedData() -> string {
  #if defined(PLATFORM_WINDOWS)
  wchar_t path[PATH_MAX] = L"";
  SHGetFolderPathW(nullptr, CSIDL_COMMON_APPDATA | CSIDL_FLAG_CREATE, nullptr, 0, path);
  string result = (const char*)utf8_t(path);
  result.transform("\\", "/");
  #elif defined(PLATFORM_MACOS)
  string result = "/Library/Application Support/";
  #else
  string result = "/usr/share/";
  #endif
  if(!result) result = ".";
  if(!result.endsWith("/")) result.append("/");
  return result;
}

#if defined(PLATFORM_LINUX) || defined(PLATFORM_BSD)
NALL_HEADER_INLINE auto prefixSharedData() -> string {
  string result = program().append("../share/");
  return result;
}

NALL_HEADER_INLINE auto localSharedData() -> string {
  string result = "/usr/local/share/";
  return result;
}
#endif

NALL_HEADER_INLINE auto temporary() -> string {
  #if defined(PLATFORM_WINDOWS)
  wchar_t path[PATH_MAX] = L"";
  GetTempPathW(PATH_MAX, path);
  string result = (const char*)utf8_t(path);
  result.transform("\\", "/");
  #elif defined(P_tmpdir)
  string result = P_tmpdir;
  #else
  string result = "/tmp/";
  #endif
  if(!result.endsWith("/")) result.append("/");
  return result;
}

}
