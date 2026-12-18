#include <sago/platform_folders.h>
#include <platform_folders.h>

#include <string>
#ifdef _WIN32
#include <windows.h>
#include <shlobj.h>
#include <vector>
#else
#include <stdlib.h>
#endif

int main() {
#ifdef _WIN32
  // Upstream uses KF_FLAG_CREATE. Require an existing roaming folder first.
  PWSTR folder = nullptr;
  HRESULT hr = SHGetKnownFolderPath(FOLDERID_RoamingAppData, 0, nullptr, &folder);
  const std::wstring expected = SUCCEEDED(hr) ? folder : L"";
  CoTaskMemFree(folder);
  if (expected.empty()) return 1;

  const auto config = sago::getConfigHome();
  std::vector<wchar_t> actual(expected.size() + 1);
  return !MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, config.c_str(), -1,
                              actual.data(), static_cast<int>(actual.size())) ||
         expected != actual.data();
#elif defined(__APPLE__)
  return sago::getConfigHome() != sago::internal::getHome() + "/Library/Application Support";
#else
  const char *config = "/cabin-test/config";
  if (setenv("XDG_CONFIG_HOME", config, 1) != 0) return 1;
  return sago::getConfigHome() != config;
#endif
}
