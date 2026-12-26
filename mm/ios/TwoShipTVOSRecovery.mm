#import "TwoShipTVOSRecovery.h"
#import <Foundation/Foundation.h>
#include <zlib.h>
#include <arpa/inet.h>
#import <UIKit/UIKit.h>
#include <atomic>
#include <chrono>

extern "C" bool TwoShipTVOS_MemoryPressure() {
    static std::atomic<int64_t> until{0};
    auto seconds = [] { return std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::steady_clock::now().time_since_epoch()).count(); };
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        [NSNotificationCenter.defaultCenter addObserverForName:UIApplicationDidReceiveMemoryWarningNotification
            object:nil queue:nil usingBlock:^(NSNotification*) { until.store(seconds()+20); }];
    });
    return seconds() < until.load();
}

// The working tree on tvOS is purgeable. Store only the small player files,
// never ROMs or graphics archives. Read the same binary plist as older installs.
namespace {
NSString* const recoveryKey = @"TVOS.SaveRecovery.v1";
NSString* const settingsKey = @"TwoShipSettingsJSON";
NSString* const settings = @"2ship2harkinian.json";
constexpr NSUInteger maxRaw = 16 * 1024 * 1024;
constexpr NSUInteger maxCompressed = 600 * 1024;
NSString* root;
NSMutableDictionary* records;

NSArray* Paths() {
    return @[settings, @"saves/global.json", @"saves/file1.json", @"saves/file1backup.json",
             @"saves/file2.json", @"saves/file2backup.json", @"saves/file3.json", @"saves/file3backup.json",
             @"saves/picto1.png", @"saves/picto2.png", @"saves/picto3.png"];
}

bool Valid(NSString* path, NSData* data) {
    if (![data isKindOfClass:NSData.class] || !data.length || data.length > maxRaw) return false;
    if ([path hasSuffix:@".png"]) return data.length >= 8 && !memcmp(data.bytes, "\x89PNG\r\n\032\n", 8);
    return [[NSJSONSerialization JSONObjectWithData:data options:0 error:nil] isKindOfClass:NSDictionary.class];
}

NSDictionary* Decode(NSData* blob) {
    if (blob.length <= 4) return nil;
    const Bytef* bytes = (const Bytef*)blob.bytes;
    uint32_t word;
    memcpy(&word, bytes, 4);
    uLongf size = ntohl(word);
    if (!size || size > maxRaw) return nil;
    NSMutableData* raw = [NSMutableData dataWithLength:size];
    if (uncompress((Bytef*)raw.mutableBytes, &size, bytes+4, blob.length-4) != Z_OK || size != raw.length) return nil;
    id dict = [NSPropertyListSerialization propertyListWithData:raw options:0 format:nil error:nil];
    return [dict isKindOfClass:NSDictionary.class] ? dict : nil;
}

bool Store(NSDictionary* entries) {
    NSData* data = [NSPropertyListSerialization dataWithPropertyList:entries format:NSPropertyListBinaryFormat_v1_0
                                                           options:0 error:nil];
    if (!data.length || data.length > maxRaw) return false;
    uLongf size = compressBound(data.length);
    NSMutableData* blob = [NSMutableData dataWithLength:size+4];
    Bytef* out = (Bytef*)blob.mutableBytes;
    uint32_t length = htonl((uint32_t)data.length);
    memcpy(out, &length, 4);
    if (compress2(out+4, &size, (const Bytef*)data.bytes, data.length, Z_BEST_SPEED) != Z_OK ||
        size+4 > maxCompressed) return false;
    blob.length = size+4;
    [NSUserDefaults.standardUserDefaults setObject:blob forKey:recoveryKey];
    return true;
}

void Capture(NSString* path, bool removed) {
    @synchronized(NSUserDefaults.standardUserDefaults) {
        if (!root || !records || ![Paths() containsObject:path]) return;
        NSString* file = [root stringByAppendingPathComponent:path];
        NSUserDefaults* defaults = NSUserDefaults.standardUserDefaults;
        NSData* data = [NSData dataWithContentsOfFile:file];
        if (removed && [NSFileManager.defaultManager fileExistsAtPath:file]) return;
        if (!removed && !Valid(path,data)) return;
        if (!removed && [path isEqual:settings] && data.length < 128*1024 &&
            ![data isEqual:[defaults dataForKey:settingsKey]]) [defaults setObject:data forKey:settingsKey];
        if (removed && [path isEqual:settings]) [defaults removeObjectForKey:settingsKey];
        if (removed ? !records[path] : [data isEqual:records[path][@"data"]]) return;
        NSMutableDictionary* next = [records mutableCopy];
        if (removed) [next removeObjectForKey:path];
        else next[path] = @{@"data":data, @"date":[NSDate date]};
        if (Store(next)) records = next;
        else NSLog(@"2Ship: Local recovery could not be refreshed. Previous backup retained.");
    }
}
}

extern "C" void TwoShipTVOS_RestoreLocalFiles(const char* directory) {
    @autoreleasepool {
        @synchronized(NSUserDefaults.standardUserDefaults) {
            root = [NSString stringWithUTF8String:directory].stringByStandardizingPath;
            NSUserDefaults* defaults = NSUserDefaults.standardUserDefaults;
            NSData* blob = [defaults dataForKey:recoveryKey];
            NSDictionary* prior = Decode(blob);
            records = blob && !prior ? nil : [NSMutableDictionary dictionary];
            NSFileManager* files = NSFileManager.defaultManager;
            [files createDirectoryAtPath:[root stringByAppendingPathComponent:@"saves"]
              withIntermediateDirectories:YES attributes:nil error:nil];
            for (NSString* path in Paths()) {
                NSDictionary* entry = prior[path];
                NSData* data = [entry isKindOfClass:NSDictionary.class] ? entry[@"data"] : nil;
                if (Valid(path,data) && records) records[path] = entry;
                else if ([path isEqual:settings]) data = [defaults dataForKey:settingsKey];
                if (!Valid(path,data)) continue;
                NSString* file = [root stringByAppendingPathComponent:path];
                if ([files fileExistsAtPath:file]) continue;
                // Do not replace a file that arrived while we were preparing recovery.
                if ([data writeToFile:file options:NSDataWritingWithoutOverwriting error:nil]) {
                    if ([entry isKindOfClass:NSDictionary.class] && [entry[@"date"] isKindOfClass:NSDate.class])
                        [files setAttributes:@{NSFileModificationDate:entry[@"date"]} ofItemAtPath:file error:nil];
                    NSLog(@"2Ship: Recovered %@",path);
                } else NSLog(@"2Ship: Could not recover %@",path);
            }
        }
    }
}

extern "C" void TwoShipTVOS_RecordLocalFile(const char* path, bool removed) {
    @autoreleasepool {
        if (!path || !root) return;
        NSString* full = [NSString stringWithUTF8String:path].stringByStandardizingPath;
        NSString* prefix = [root stringByAppendingString:@"/"];
        if ([full hasPrefix:prefix]) Capture([full substringFromIndex:prefix.length],removed);
    }
}

extern "C" void TwoShipTVOS_RefreshLocalRecovery() {
    @autoreleasepool {
        for (NSString* path in Paths()) Capture(path,false);
    }
}
