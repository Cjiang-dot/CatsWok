#pragma once
#import <Foundation/Foundation.h>
#if __has_include(<ServiceManagement/SMAppService.h>)
#import <ServiceManagement/SMAppService.h>
#endif

namespace login_startup {

enum class Status { off, enabled, approvalRequired };

inline NSURL* legacyURL() {
    NSString* identifier = NSBundle.mainBundle.bundleIdentifier;
    if (!identifier.length) return nil;
    NSURL* library = [NSFileManager.defaultManager URLForDirectory:NSLibraryDirectory
        inDomain:NSUserDomainMask appropriateForURL:nil create:NO error:nullptr];
    NSURL* agents = [library URLByAppendingPathComponent:@"LaunchAgents" isDirectory:YES];
    return [agents URLByAppendingPathComponent:[identifier stringByAppendingString:@".login.plist"]];
}

inline bool hasLegacy(NSURL* url) {
    return url && [NSFileManager.defaultManager fileExistsAtPath:url.path];
}

inline bool removeLegacy(NSURL* url) {
    if (!url) return false;
    NSError* error = nil;
    return [NSFileManager.defaultManager removeItemAtURL:url error:&error] ||
           ([error.domain isEqualToString:NSCocoaErrorDomain] && error.code == NSFileNoSuchFileError);
}

inline bool writeLegacy(NSURL* url, NSString* identifier, NSString* executable) {
    if (!url || !identifier.length || !executable.isAbsolutePath) return false;
    auto manager = NSFileManager.defaultManager;
    if (![manager createDirectoryAtURL:url.URLByDeletingLastPathComponent withIntermediateDirectories:YES
                             attributes:nil error:nullptr]) return false;
    NSDictionary* settings = @{
        @"Label": [identifier stringByAppendingString:@".login"],
        @"ProgramArguments": @[executable],
        @"RunAtLoad": @YES
    };
    NSData* plist = [NSPropertyListSerialization dataWithPropertyList:settings
        format:NSPropertyListXMLFormat_v1_0 options:0 error:nullptr];
    return [plist writeToURL:url options:NSDataWritingAtomic error:nullptr];
}

inline Status status() {
    NSURL* legacy = legacyURL();
#if __has_include(<ServiceManagement/SMAppService.h>)
    if (@available(macOS 13.0, *)) {
        switch (SMAppService.mainAppService.status) {
        case SMAppServiceStatusEnabled: return Status::enabled;
        case SMAppServiceStatusRequiresApproval: return Status::approvalRequired;
        default: break;
        }
        if (hasLegacy(legacy) && [SMAppService statusForLegacyURL:legacy] == SMAppServiceStatusRequiresApproval)
            return Status::approvalRequired;
    }
#endif
    return hasLegacy(legacy) ? Status::enabled : Status::off;
}

inline bool setEnabled(bool enabled) {
    NSURL* legacy = legacyURL();
#if __has_include(<ServiceManagement/SMAppService.h>)
    if (@available(macOS 13.0, *)) {
        auto* app = SMAppService.mainAppService;
        if (enabled) {
            if ([app registerAndReturnError:nullptr]) return true;
            const auto current = app.status;
            return current == SMAppServiceStatusEnabled || current == SMAppServiceStatusRequiresApproval;
        }
        const auto registered = [](SMAppServiceStatus value) {
            return value == SMAppServiceStatusEnabled || value == SMAppServiceStatusRequiresApproval;
        };
        if (registered(app.status) && ![app unregisterAndReturnError:nullptr] && registered(app.status))
            return false;
        return !hasLegacy(legacy) || removeLegacy(legacy);
    }
#endif
    if (!enabled) return removeLegacy(legacy);
    auto* bundle = NSBundle.mainBundle;
    return writeLegacy(legacy, bundle.bundleIdentifier, bundle.executablePath);
}

inline void openSettings() {
#if __has_include(<ServiceManagement/SMAppService.h>)
    if (@available(macOS 13.0, *)) [SMAppService openSystemSettingsLoginItems];
#endif
}

} // namespace login_startup
