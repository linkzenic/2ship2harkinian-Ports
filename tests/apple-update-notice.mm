// Standalone simulator app. Exercise the real banner without a network request or game data.
#include "../mm/ios/TwoShipUpdate.mm"

@interface TestScene : UIResponder <UIWindowSceneDelegate>
@property(nonatomic,strong) UIWindow* window;
@end
@implementation TestScene
- (void)scene:(UIScene*)scene willConnectToSession:(UISceneSession*)session options:(UISceneConnectionOptions*)options {
    self.window = [[UIWindow alloc] initWithWindowScene:(UIWindowScene*)scene];
    self.window.rootViewController = [UIViewController new];
    [self.window makeKeyAndVisible];
}
- (void)sceneDidBecomeActive:(UIScene*)scene {
    static bool ran = false;
    if (ran) return;
    ran = true;
    dispatch_after(dispatch_time(DISPATCH_TIME_NOW, NSEC_PER_SEC),dispatch_get_main_queue(), ^{
        ShowUpdate(@"v0.0.0.ports.1");
        [self.window layoutIfNeeded];
        CGRect safe = self.window.safeAreaLayoutGuide.layoutFrame;
        CGFloat scale = TARGET_OS_TV ? 2 : 1;
        NSCAssert(activeBanner && !activeBanner.hidden && !activeBanner.userInteractionEnabled, @"passive offer");
        NSCAssert(fabs(CGRectGetMaxX(safe)-CGRectGetMaxX(activeBanner.frame)-20*scale)<1, @"right edge");
        NSCAssert(fabs(CGRectGetMinY(activeBanner.frame)-CGRectGetMinY(safe)-16*scale)<1, @"top edge");
        TwoShipUpdateNoticeState(true,false);
        TwoShipUpdateNoticeColors(0x441122, 0x882244);
        dispatch_async(dispatch_get_main_queue(), ^{
            NSCAssert(activeBanner.hidden, @"hide in settings");
            NSArray* colors = ((CAGradientLayer*)activeBanner.layer).colors;
            NSCAssert(colors.count == 2 &&
                      CGColorEqualToColor((__bridge CGColorRef)colors[0], NoticeColor(0x441122).CGColor) &&
                      CGColorEqualToColor((__bridge CGColorRef)colors[1], NoticeColor(0x882244).CGColor),
                      @"existing update banner adopts the selected gradient");
            TwoShipUpdateNoticeState(false,false);
            dispatch_async(dispatch_get_main_queue(), ^{
                NSCAssert(activeBanner && !activeBanner.hidden, @"restore before file select");
                TwoShipUpdateNoticeState(false,true);
                dispatch_async(dispatch_get_main_queue(), ^{
                    ShowUpdate(@"late response");
                    NSCAssert(!activeBanner && noticeEnded, @"must not reappear");
                    NSString* output = [NSHomeDirectory() stringByAppendingPathComponent:@"Library/Caches/notice-pass"];
                    [@"passed" writeToFile:output atomically:YES encoding:NSUTF8StringEncoding error:nil];
                });
            });
        });
    });
}
@end
@interface TestApp : UIResponder <UIApplicationDelegate> @end
@implementation TestApp
- (UISceneConfiguration*)application:(UIApplication*)app configurationForConnectingSceneSession:(UISceneSession*)session options:(UISceneConnectionOptions*)opts {
    UISceneConfiguration* c = [[UISceneConfiguration alloc] initWithName:nil sessionRole:session.role];
    c.delegateClass = TestScene.class;
    return c;
}
@end
int main(int argc,char** argv) {
    @autoreleasepool { return UIApplicationMain(argc,argv,nil,NSStringFromClass(TestApp.class)); }
}
