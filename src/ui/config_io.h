/* CursorLock - ui/config_io.h | 默认 %APPDATA% + 便携兼容 + 自定义配置目录 + 原子持久化 + 自启注册表 */
#pragma once
#include "../core/settings.h"
#include <string>

enum class ConfigPathKind { DefaultAppData, Portable, Custom };

struct ConfigLocation {
    std::wstring   iniPath;
    std::wstring   dirPath;
    ConfigPathKind kind = ConfigPathKind::DefaultAppData;
};

struct SwitchConfigDirResult {
    bool           ok             = false;
    bool           loadedExisting = false;
    ConfigLocation loc;
};

struct AutoStartSyncPlan {
    bool effectiveAutoStart = false;
    bool saveConfig         = false;
    bool repairRegistryPath = false;
};

std::wstring          DecodeConfigBytes(const std::string& raw);
std::wstring          NormalizeConfigDir(const std::wstring& dir);
bool                  PathsEqualIgnoreCase(const std::wstring& a, const std::wstring& b);
std::wstring          GetDefaultConfigDir();
std::wstring          GetConfigPointerPath(const std::wstring& appDataDir);
bool                  EnsureWritableDir(const std::wstring& dir);
bool                  ConfigFileExistsInDir(const std::wstring& dir);
bool                  MigrateConfigIfNeeded(const std::wstring& srcPortableIni, const std::wstring& dstAppDataIni);
ConfigLocation        ResolveConfigLocation(const std::wstring& exeDir, const std::wstring& appDataDir);
ConfigLocation        ResolveConfigLocation(const std::wstring& exeDir);
std::wstring          ResolveConfigPath(const std::wstring& exeDir);
bool                  SaveConfigPointer(const std::wstring& appDataDir, const std::wstring& customDir);
SwitchConfigDirResult SwitchConfigDirectory(const std::wstring& exeDir, const std::wstring& appDataDir,
                                            const std::wstring& currentIniPath, const std::wstring& targetDir,
                                            bool loadIfTargetExists, const Settings& currentSettings,
                                            Settings& outSettings);
Settings              LoadSettingsFromFile(const std::wstring& iniPath);
bool                  SaveSettingsToFile(const std::wstring& iniPath, const Settings& cfg);
bool                  AutoStartIsOn();
std::wstring          AutoStartQueryPath();
AutoStartSyncPlan     PlanAutoStartSync(bool regEnabled, const std::wstring& regPath, bool regTargetExists,
                                        const std::wstring& currentExePath, bool cfgAutoStart);
bool                  AutoStartSet(const std::wstring& exePath, bool on);
