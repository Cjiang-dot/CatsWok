#pragma once
#include <filesystem>
#ifdef _WIN32
#include <shellapi.h>
#elif defined(__APPLE__)
#include <CoreServices/CoreServices.h>
#else
#include <gio/gio.h>
#endif
namespace desktop {
inline bool openFolder(const std::filesystem::path& path){
#ifdef _WIN32
 return reinterpret_cast<INT_PTR>(ShellExecuteW(nullptr,L"open",path.c_str(),nullptr,nullptr,SW_SHOWNORMAL))>32;
#elif defined(__APPLE__)
 auto url=CFURLCreateFromFileSystemRepresentation(nullptr,reinterpret_cast<const UInt8*>(path.c_str()),path.native().size(),true);
 if(!url)return false;
 auto status=LSOpenCFURLRef(url,nullptr);CFRelease(url);return status==noErr;
#else
 auto uri=g_filename_to_uri(path.c_str(),nullptr,nullptr);if(!uri)return false;
 bool opened=g_app_info_launch_default_for_uri(uri,nullptr,nullptr);g_free(uri);return opened;
#endif
}
}
