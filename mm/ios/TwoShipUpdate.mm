#import "TwoShipNotice.h"

// Public Apple archives require a user's signature. Only advertise the release;
// never pass unsigned IPAs to the OS installer or interrupt the current game.
@interface TwoShipUpdateBanner : UIView
@end
@implementation TwoShipUpdateBanner
+ (Class)layerClass { return CAGradientLayer.class; }
@end

// Main-queue state; early setup notices use purple before game settings are loaded.
static int noticeTop = 0x20102e, noticeBottom = 0x4c226e;
static UIColor* NoticeColor(int rgb) {
    return [UIColor colorWithRed:((rgb >> 16) & 255) / 255.0 green:((rgb >> 8) & 255) / 255.0
                            blue:(rgb & 255) / 255.0 alpha:.98];
}
static void StyleNoticePanel(UIView* panel, CGFloat scale) {
    CAGradientLayer* gradient = (CAGradientLayer*)panel.layer;
    gradient.colors = @[(id)NoticeColor(noticeTop).CGColor, (id)NoticeColor(noticeBottom).CGColor];
    panel.layer.cornerRadius = 12 * scale;
    panel.layer.borderWidth = scale;
    panel.layer.borderColor = [UIColor colorWithWhite:1 alpha:.8].CGColor;
    panel.layer.cornerCurve = kCACornerCurveContinuous;
}

@interface TwoShipPrompt : UIViewController
@property(nonatomic,copy) NSString *bodyText, *primary, *secondary;
@property(nonatomic,copy) void (^accept)(void);
@property(nonatomic,copy) void (^cancel)(void);
@end
@implementation TwoShipPrompt
- (void)viewDidLoad {
    [super viewDidLoad];
    self.view.backgroundColor = [UIColor colorWithWhite:0 alpha:.55];
    CGFloat scale = TARGET_OS_TV ? 2 : 1;
    UIView* card = [TwoShipUpdateBanner new];
    StyleNoticePanel(card, scale);
    card.translatesAutoresizingMaskIntoConstraints = NO;
    [self.view addSubview:card];
    UIStackView* stack = [UIStackView new];
    stack.axis = UILayoutConstraintAxisVertical;
    stack.spacing = 8 * scale;
    stack.translatesAutoresizingMaskIntoConstraints = NO;
    [card addSubview:stack];
    UILabel* title = [UILabel new];
    title.text = self.title;
    title.font = [UIFont boldSystemFontOfSize:19 * scale];
    title.textColor = UIColor.whiteColor;
    title.numberOfLines = 0;
    [stack addArrangedSubview:title];
    UITextView* body = [UITextView new];
#if !TARGET_OS_TV
    body.editable = NO;
#endif
    body.selectable = NO;
    body.backgroundColor = UIColor.clearColor; body.textColor = UIColor.whiteColor;
    body.font = [UIFont systemFontOfSize:16 * scale]; body.text = self.bodyText;
    [stack addArrangedSubview:body];
    UIStackView* actions = [UIStackView new];
    actions.spacing = 12 * scale;
    actions.distribution = UIStackViewDistributionFillEqually;
    [stack addArrangedSubview:actions];
    for (NSString* text in self.secondary ? @[self.primary,self.secondary] : @[self.primary]) {
        BOOL first = actions.arrangedSubviews.count == 0;
        UIButton* button = [UIButton buttonWithType:UIButtonTypeSystem];
        [button setTitle:text forState:UIControlStateNormal];
        button.tintColor = UIColor.whiteColor;
        button.titleLabel.font = [UIFont boldSystemFontOfSize:16 * scale];
        button.backgroundColor = [UIColor colorWithWhite:1 alpha:.14];
        button.layer.cornerRadius = 8 * scale;
        [button addTarget:self action:first ? @selector(choosePrimary) : @selector(chooseSecondary)
         forControlEvents:UIControlEventPrimaryActionTriggered];
        [actions addArrangedSubview:button];
    }
    UILayoutGuide* safe = self.view.safeAreaLayoutGuide;
    NSLayoutConstraint* w = [card.widthAnchor constraintEqualToConstant:420 * scale]; w.priority = 999;
    CGFloat maxWidth = MIN(420 * scale, safe.layoutFrame.size.width * .90);
    CGFloat inset = 16 * scale;
    CGFloat bodyHeight = [body sizeThatFits:CGSizeMake(MAX(120,maxWidth-2*inset),CGFLOAT_MAX)].height;
    NSLayoutConstraint* height = [body.heightAnchor constraintEqualToConstant:MAX(42*scale,bodyHeight)]; height.priority = 750;
    [NSLayoutConstraint activateConstraints:@[w,height,
        [card.widthAnchor constraintLessThanOrEqualToAnchor:safe.widthAnchor multiplier:.90],
        [card.heightAnchor constraintLessThanOrEqualToAnchor:safe.heightAnchor multiplier:.92],
        [card.centerXAnchor constraintEqualToAnchor:safe.centerXAnchor],[card.centerYAnchor constraintEqualToAnchor:safe.centerYAnchor],
        [stack.leadingAnchor constraintEqualToAnchor:card.leadingAnchor constant:inset],
        [stack.trailingAnchor constraintEqualToAnchor:card.trailingAnchor constant:-inset],
        [stack.topAnchor constraintEqualToAnchor:card.topAnchor constant:inset],
        [stack.bottomAnchor constraintEqualToAnchor:card.bottomAnchor constant:-inset],
        [actions.heightAnchor constraintGreaterThanOrEqualToConstant:44*scale]]];
    self.view.accessibilityViewIsModal = YES;
}
- (void)choosePrimary { [self dismissViewControllerAnimated:NO completion:self.accept]; }
- (void)chooseSecondary { [self dismissViewControllerAnimated:NO completion:self.cancel]; }
@end

void TwoShipPresentNotice(UIViewController* presenter, NSString* title, NSString* message, NSString* primary,
                          void (^accept)(void), NSString* secondary, void (^cancel)(void)) {
    TwoShipPrompt* prompt = [TwoShipPrompt new];
    prompt.title=title; prompt.bodyText=message; prompt.primary=primary; prompt.secondary=secondary;
    prompt.accept=accept; prompt.cancel=cancel;
    prompt.modalPresentationStyle=UIModalPresentationOverFullScreen;
    [presenter presentViewController:prompt animated:NO completion:nil];
}

// SDL error calls are synchronous (some callers exit immediately afterwards).
// Keep the original native fallback if UIKit is not ready to present.
bool TwoShipShowAppleError(const char* title, const char* message) {
    NSString* heading = [NSString stringWithUTF8String:title];
    NSString* body = [NSString stringWithUTF8String:message];
    dispatch_semaphore_t done = dispatch_semaphore_create(0);
    __block BOOL shown = NO;
    auto present = ^{
        UIViewController* host = nil;
        for (UIScene* scene in UIApplication.sharedApplication.connectedScenes) {
            if (![scene isKindOfClass:UIWindowScene.class] || scene.activationState != UISceneActivationStateForegroundActive) continue;
            for (UIWindow* w in ((UIWindowScene*)scene).windows) if (w.isKeyWindow) host=w.rootViewController;
        }
        if (!host || host.presentedViewController || !host.view.window) return;
        shown = YES;
        TwoShipPresentNotice(host, heading, body, @"OK", ^{ dispatch_semaphore_signal(done); }, nil, nil);
    };
    if (NSThread.isMainThread) {
        present();
        while (shown && dispatch_semaphore_wait(done, DISPATCH_TIME_NOW) != 0)
            [NSRunLoop.mainRunLoop runUntilDate:[NSDate dateWithTimeIntervalSinceNow:.02]];
    } else {
        dispatch_sync(dispatch_get_main_queue(), present);
        if (shown) dispatch_semaphore_wait(done, DISPATCH_TIME_FOREVER);
    }
    return shown;
}

namespace {
// Only the main queue touches this state, including late network completions.
bool noticeEnded = false;
bool menuVisible = false;
__weak UIView* activeBanner = nil;

void ShowUpdate(NSString* version) {
    if (noticeEnded) return;
    UIWindow* window = nil;
    for (UIScene* scene in UIApplication.sharedApplication.connectedScenes) {
        if (scene.activationState != UISceneActivationStateForegroundActive ||
            ![scene isKindOfClass:UIWindowScene.class]) continue;
        for (UIWindow* candidate in ((UIWindowScene*)scene).windows) {
            if (candidate.isKeyWindow) { window = candidate; break; }
        }
        if (window) break;
    }
    if (!window) return;

    // A passive, temporary overlay: no key window change, focus capture, or system notifications.
    UIView* panel = [TwoShipUpdateBanner new];
    panel.userInteractionEnabled = NO;
    panel.translatesAutoresizingMaskIntoConstraints = NO;
    CGFloat scale = TARGET_OS_TV ? 2.0 : 1.0;
    StyleNoticePanel(panel, scale);

    // A quiet status line, not a download action. Let the release wrap on narrow screens.
    UIFont* regular = [UIFont systemFontOfSize:15 * scale weight:UIFontWeightRegular];
    UIFont* bold = [UIFont systemFontOfSize:15 * scale weight:UIFontWeightSemibold];
    UIColor* muted = [UIColor colorWithRed:.93 green:.90 blue:.98 alpha:1];
    NSMutableAttributedString* message = [[NSMutableAttributedString alloc]
        initWithString:@"Update available\n"
        attributes:@{ NSFontAttributeName: regular, NSForegroundColorAttributeName: muted }];
    [message appendAttributedString:[[NSAttributedString alloc]
        initWithString:[NSString stringWithFormat:@"%@ on GitHub", version]
        attributes:@{ NSFontAttributeName: bold, NSForegroundColorAttributeName:
            UIColor.whiteColor }]];
    UILabel* label = [UILabel new];
    label.translatesAutoresizingMaskIntoConstraints = NO;
    label.numberOfLines = 0;
    label.attributedText = message;
    label.textAlignment = NSTextAlignmentRight;
    [panel addSubview:label];
    [window addSubview:panel];
    activeBanner = panel;
    panel.hidden = menuVisible;
    UILayoutGuide* safe = window.safeAreaLayoutGuide;
    [NSLayoutConstraint activateConstraints:@[
        [panel.topAnchor constraintEqualToAnchor:safe.topAnchor constant:16 * scale],
        [panel.trailingAnchor constraintEqualToAnchor:safe.trailingAnchor constant:-20 * scale],
        [panel.widthAnchor constraintLessThanOrEqualToAnchor:safe.widthAnchor multiplier:0.90],
        [label.topAnchor constraintEqualToAnchor:panel.topAnchor constant:10 * scale],
        [label.bottomAnchor constraintEqualToAnchor:panel.bottomAnchor constant:-10 * scale],
        [label.leadingAnchor constraintEqualToAnchor:panel.leadingAnchor constant:16 * scale],
        [label.trailingAnchor constraintEqualToAnchor:panel.trailingAnchor constant:-16 * scale],
    ]];
    panel.alpha = 0;
    [UIView animateWithDuration:0.22 animations:^{ panel.alpha = 1; }];
}
} // namespace


void TwoShipUpdateNoticeColors(int top, int bottom) {
    dispatch_async(dispatch_get_main_queue(), ^{
        noticeTop = top;
        noticeBottom = bottom;
        if (activeBanner) StyleNoticePanel(activeBanner, TARGET_OS_TV ? 2 : 1);
    });
}

void TwoShipUpdateNoticeState(bool menu, bool end) {
    dispatch_async(dispatch_get_main_queue(), ^{
        menuVisible = menu;
        noticeEnded |= end;
        if (noticeEnded) { [activeBanner removeFromSuperview]; activeBanner = nil; }
        else activeBanner.hidden = menu;
    });
}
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
                    dispatch_async(dispatch_get_main_queue(), ^{ ShowUpdate(release[@"tag_name"]); });
                }
            }] resume];
    });
}
