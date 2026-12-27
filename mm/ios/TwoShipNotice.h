#pragma once
#import <UIKit/UIKit.h>

// Call on the main queue. Actions run after dismissal so an import can present Files safely.
void TwoShipPresentNotice(UIViewController* presenter, NSString* title, NSString* message,
                          NSString* primary, void (^accept)(void), NSString* secondary, void (^cancel)(void));
