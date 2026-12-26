#import <UIKit/UIKit.h>

// Public Apple archives require a user's signature. Only advertise the release;
// never pass unsigned IPAs to the OS installer or interrupt the current game.
namespace {
NSString* const repository = @"linkzenic/2ship2harkinian-Ports";

bool HasUpdate(NSDictionary* release, NSString* installed) {
    if (![release isKindOfClass:NSDictionary.class] || ![release[@"draft"] isEqual:@NO] ||
        ![release[@"prerelease"] isEqual:@NO]) return false;
    NSString* tag = release[@"tag_name"];
    if (![tag isKindOfClass:NSString.class] ||
        [tag rangeOfString:@"^v[0-9]{1,8}\\.[0-9]{1,8}\\.[0-9]{1,8}\\.ports\\.[0-9]{1,8}(\\.[0-9]{1,8})?$"
                   options:NSRegularExpressionSearch].location == NSNotFound ||
        [tag compare:installed options:NSNumericSearch] != NSOrderedDescending) return false;
#if TARGET_OS_TV
    NSString* platform = @"tvOS";
#else
    NSString* platform = @"iOS";
#endif
    NSString* name = [NSString stringWithFormat:@"2Ship-%@-%@-unsigned.ipa", platform, tag];
    if (![release[@"assets"] isKindOfClass:NSArray.class]) return false;
    for (NSDictionary* asset in release[@"assets"]) {
        if ([asset isKindOfClass:NSDictionary.class] && [name isEqual:asset[@"name"]] &&
            [@"uploaded" isEqual:asset[@"state"]] && [asset[@"size"] isKindOfClass:NSNumber.class] &&
            [asset[@"size"] longLongValue] > 0) return true;
    }
    return false;
}

void ShowVersion(NSString* tag, int attempts) {
    UIWindow* window = nil;
    for (UIScene* scene in UIApplication.sharedApplication.connectedScenes) {
        if (![scene isKindOfClass:UIWindowScene.class] ||
            scene.activationState != UISceneActivationStateForegroundActive) continue;
        for (UIWindow* candidate in ((UIWindowScene*)scene).windows) {
            if (candidate.isKeyWindow) window = candidate;
        }
    }
    if (!window || window.rootViewController.presentedViewController) {
        if (attempts > 0) dispatch_after(dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_SEC), dispatch_get_main_queue(), ^{
            ShowVersion(tag, attempts - 1);
        });
        return;
    }
    UIView* strip = [UIView new];
    strip.backgroundColor = [UIColor colorWithWhite:0.07 alpha:0.93];
    strip.layer.cornerRadius = 7;
    strip.translatesAutoresizingMaskIntoConstraints = NO;
    UILabel* status = [UILabel new];
    status.text = @"Update available!";
    status.textColor = [UIColor colorWithRed:0.651 green:0.627 blue:0.608 alpha:1];
    UIColor* ready = [UIColor colorWithRed:0.847 green:0.976 blue:0.6 alpha:1];
    CGFloat size = TARGET_OS_TV ? 32 : 16;
    status.font = [UIFont systemFontOfSize:size];
#if TARGET_OS_TV
    // Apple TV has no Safari. Keep remote focus on the game.
    strip.userInteractionEnabled = NO;
    UILabel* action = [UILabel new];
    action.text = [NSString stringWithFormat:@"%@   ·   GitHub / %@ / Releases", tag, repository];
    action.font = [UIFont boldSystemFontOfSize:size];
    action.textColor = ready;
#else
    UIButton* action = [UIButton buttonWithType:UIButtonTypeSystem];
    [action setTitle:[NSString stringWithFormat:@"VIEW %@  →", tag] forState:UIControlStateNormal];
    [action setTitleColor:ready forState:UIControlStateNormal];
    [action setTitleColor:[UIColor colorWithRed:1 green:0.902 blue:0.522 alpha:1] forState:UIControlStateHighlighted];
    action.titleLabel.font = [UIFont boldSystemFontOfSize:size];
    [action.heightAnchor constraintGreaterThanOrEqualToConstant:44].active = YES;
    NSURL* url = [NSURL URLWithString:[NSString stringWithFormat:@"https://github.com/%@/releases/tag/%@", repository, tag]];
    __weak UIView* weakStrip = strip;
    [action addAction:[UIAction actionWithHandler:^(__kindof UIAction* sender) {
        [weakStrip removeFromSuperview];
        [UIApplication.sharedApplication openURL:url options:@{} completionHandler:nil];
    }] forControlEvents:UIControlEventPrimaryActionTriggered];
#endif
    UIStackView* row = [[UIStackView alloc] initWithArrangedSubviews:@[status, action]];
    row.translatesAutoresizingMaskIntoConstraints = NO;
    row.alignment = UIStackViewAlignmentCenter;
    row.spacing = size;
    if (window.safeAreaLayoutGuide.layoutFrame.size.width < 470) {
        row.axis = UILayoutConstraintAxisVertical;
        row.spacing = 0;
    }
    [window addSubview:strip];
    [strip addSubview:row];
    [NSLayoutConstraint activateConstraints:@[
        [strip.trailingAnchor constraintEqualToAnchor:window.safeAreaLayoutGuide.trailingAnchor constant:-size],
        [strip.bottomAnchor constraintEqualToAnchor:window.safeAreaLayoutGuide.bottomAnchor constant:-size],
        [row.leadingAnchor constraintEqualToAnchor:strip.leadingAnchor constant:size],
        [row.trailingAnchor constraintEqualToAnchor:strip.trailingAnchor constant:-size],
        [row.topAnchor constraintEqualToAnchor:strip.topAnchor constant:size/3],
        [row.bottomAnchor constraintEqualToAnchor:strip.bottomAnchor constant:-size/3]
    ]];
    strip.alpha = 0;
    [UIView animateWithDuration:0.25 animations:^{ strip.alpha = 1; }];
    [UIView animateWithDuration:0.4 delay:16 options:UIViewAnimationOptionAllowUserInteraction
                     animations:^{ strip.alpha = 0; } completion:^(BOOL finished) { [strip removeFromSuperview]; }];
}
} // namespace

// The public release tag, not the local signing build number.
static NSString* InstalledReleaseTag() {
    static NSString* const tag = [NSString stringWithFormat:@"v%@.ports.%d",
        [NSBundle.mainBundle objectForInfoDictionaryKey:@"CFBundleShortVersionString"], TWO_SHIP_PORT_REVISION];
    return tag;
}

#if TARGET_OS_TV
const char* TwoShipTVReleaseTag() {
    return InstalledReleaseTag().UTF8String;
}
#endif

void TwoShipCheckForUpdate() {
    static dispatch_once_t once;
    dispatch_once(&once, ^{
        NSString* installed = InstalledReleaseTag();
        NSURL* url = [NSURL URLWithString:[NSString stringWithFormat:@"https://api.github.com/repos/%@/releases/latest", repository]];
        NSMutableURLRequest* request = [NSMutableURLRequest requestWithURL:url
            cachePolicy:NSURLRequestReloadIgnoringLocalCacheData timeoutInterval:7];
        [request setValue:@"2Ship-Apple" forHTTPHeaderField:@"User-Agent"];
        [[[NSURLSession sharedSession] dataTaskWithRequest:request completionHandler:
            ^(NSData* data, NSURLResponse* response, NSError* error) {
                if (error || !data.length || data.length > 1024*1024 ||
                    ((NSHTTPURLResponse*)response).statusCode != 200) return;
                NSDictionary* release = [NSJSONSerialization JSONObjectWithData:data options:0 error:nil];
                if (HasUpdate(release, installed)) {
                    dispatch_async(dispatch_get_main_queue(), ^{ ShowVersion(release[@"tag_name"], 10); });
                }
            }] resume];
    });
}
