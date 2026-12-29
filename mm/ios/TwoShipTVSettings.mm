#import "TwoShipTVSettings.h"
#import <UIKit/UIKit.h>
#include <atomic>
#include <memory>
#include <mutex>
#include <algorithm>

// Keep the native Wind Waker TV layout and typography, with 2 Ship's own setting model.
static UIColor *tvPaper() { return [UIColor colorWithRed:.95 green:.93 blue:1 alpha:1]; }
static UIColor *tvTrim() { return UIColor.whiteColor; }
@interface TSNotebookPanel : UIView
@end
@implementation TSNotebookPanel
- (void)drawRect:(CGRect)rect {
    CGContextRef ctx=UIGraphicsGetCurrentContext();
    CGColorSpaceRef colors=CGColorSpaceCreateDeviceRGB();
    const CGFloat values[]={.095,.045,.18,1, .32,.15,.49,1};
    CGGradientRef gradient=CGGradientCreateWithColorComponents(colors,values,nullptr,2);
    CGContextDrawLinearGradient(ctx,gradient,CGPointZero,CGPointMake(0,self.bounds.size.height),0);
    CGGradientRelease(gradient);CGColorSpaceRelease(colors);

}
@end
@interface TSSettingPill : UIView
@property(nonatomic,strong) UILabel *offLabel;
@property(nonatomic,strong) UILabel *onLabel;
- (void)setOn:(BOOL)on;
@end
@implementation TSSettingPill
- (instancetype)initWithFrame:(CGRect)frame {
    if((self=[super initWithFrame:frame])) {
        self.layer.cornerRadius=7;self.layer.borderWidth=1;self.layer.borderColor=[tvPaper() colorWithAlphaComponent:.25].CGColor;
        self.offLabel=[UILabel new];self.onLabel=[UILabel new];
        for(UILabel* l in @[self.offLabel,self.onLabel]){l.font=[UIFont systemFontOfSize:17 weight:UIFontWeightSemibold];l.textAlignment=NSTextAlignmentCenter;l.layer.cornerRadius=5;l.clipsToBounds=YES;[self addSubview:l];}
        for (UILabel* label in @[self.offLabel,self.onLabel]) {
            label.adjustsFontSizeToFitWidth=YES;
            label.minimumScaleFactor=.68;
        }
    }return self;
}
- (void)layoutSubviews {[super layoutSubviews];CGFloat half=self.bounds.size.width/2;self.offLabel.frame=CGRectMake(3,3,half-4,self.bounds.size.height-6);self.onLabel.frame=CGRectMake(half+1,3,half-4,self.bounds.size.height-6);}
- (void)setOn:(BOOL)on {
    self.offLabel.backgroundColor=!on?[tvPaper() colorWithAlphaComponent:.18]:UIColor.clearColor;
    self.offLabel.textColor=!on?tvPaper():[tvPaper() colorWithAlphaComponent:.38];
    self.onLabel.backgroundColor=on?[UIColor colorWithRed:.46 green:.29 blue:.74 alpha:1]:UIColor.clearColor;
    self.onLabel.textColor=on?UIColor.whiteColor:[tvPaper() colorWithAlphaComponent:.38];
    self.accessibilityLabel=on?@"On":@"Off";
}
@end
@interface TSSettingRow : UITableViewCell
@property(nonatomic,strong) UILabel *groupLabel;
@property(nonatomic,strong) TSSettingPill *togglePill;
@property(nonatomic) BOOL startsGroup;
@end
@implementation TSSettingRow
- (instancetype)initWithStyle:(UITableViewCellStyle)style reuseIdentifier:(NSString*)identifier {
    if((self=[super initWithStyle:style reuseIdentifier:identifier])) {
        self.groupLabel=[UILabel new];self.groupLabel.font=[UIFont systemFontOfSize:17 weight:UIFontWeightSemibold];
        self.groupLabel.textColor=tvTrim();[self.contentView addSubview:self.groupLabel];
        self.togglePill=[[TSSettingPill alloc] initWithFrame:CGRectZero];self.togglePill.hidden=YES;[self.contentView addSubview:self.togglePill];
    }
    return self;
}
- (void)layoutSubviews {
    [super layoutSubviews];
    CGFloat w=self.contentView.bounds.size.width,h=self.contentView.bounds.size.height;
    CGFloat top=self.startsGroup?30:0,body=h-top;
    self.groupLabel.frame=CGRectMake(16,2,w-32,24);self.groupLabel.hidden=!self.startsGroup;
    self.imageView.frame=CGRectMake(20,top+(body-28)/2,28,28);self.imageView.contentMode=UIViewContentModeScaleAspectFit;
    const CGFloat longest=MAX(self.togglePill.offLabel.intrinsicContentSize.width,self.togglePill.onLabel.intrinsicContentSize.width);
    const CGFloat pillWidth=MIN(w*.45,MAX(120,ceil(longest+24)*2));
    self.togglePill.frame=CGRectMake(w-pillWidth-16,top+(body-36)/2,pillWidth,36);
    if(!self.togglePill.hidden) {
        self.textLabel.frame=CGRectMake(68,top+(body-34)/2,w-pillWidth-98,34);self.detailTextLabel.frame=CGRectZero;
    } else if(self.detailTextLabel.text.length) {
        self.textLabel.frame=CGRectMake(68,top+9,w-88,32);
        self.detailTextLabel.frame=CGRectMake(68,top+41,w-88,25);
    } else self.textLabel.frame=CGRectMake(68,top+(body-34)/2,w-88,34);
}
@end


using TVSettings::Screen;
static NSString* Title(const std::string& s) { return [NSString stringWithUTF8String:s.c_str()] ?: @""; }
static UILabel* MakeLabel(UIView* container, CGFloat size, UIFontWeight weight, UIColor* color) {
    UILabel* label=[UILabel new];
    label.font=[UIFont systemFontOfSize:size weight:weight];
    label.textColor=color;
    [container addSubview:label];
    return label;
}

static UIImage* Symbol(NSString* label) {
    // Symbols stay vector-sharp at both Apple TV interface resolutions.
    static NSDictionary* symbols = @{
        @"Audio":@"speaker.wave.2.fill", @"Cheats":@"sparkles", @"iCloud":@"icloud.fill",
        @"Graphics":@"tv", @"Controller":@"gamecontroller.fill", @"Controls":@"gamecontroller.fill",
        @"HUD":@"square.grid.2x2.fill", @"Masks":@"theatermasks.fill", @"Time":@"clock.fill",
        @"Display":@"display", @"Music":@"music.note", @"Save":@"tray.full.fill",
        @"Camera":@"camera.fill", @"Color":@"paintpalette.fill", @"Menu":@"list.bullet",
        @"Volume":@"speaker.wave.2.fill", @"Ocarina":@"music.note", @"Map":@"map.fill",
        @"Input":@"gamecontroller.fill", @"Gameplay":@"figure.walk", @"Health":@"heart.fill",
        @"Magic":@"wand.and.stars", @"Difficulty":@"flame.fill", @"Items":@"bag.fill",
        @"Randomizer":@"dice.fill", @"Mods":@"shippingbox.fill", @"Speed":@"gauge",
        @"General":@"gearshape.fill", @"Progress":@"list.bullet.rectangle", @"Video":@"tv"
    };
    for (NSString* name in symbols)
        if ([label localizedCaseInsensitiveContainsString:name])
            if (UIImage* result=[UIImage systemImageNamed:symbols[name]]) return result;
    return [UIImage systemImageNamed:@"slider.horizontal.3"];
}

@interface TSSettingsPanel : UIView <UITableViewDelegate,UITableViewDataSource> {
    std::shared_ptr<const Screen> _state;
    UIView* _panel;
    UILabel *_heading,*_footer,*_title,*_value,*_help;
    UIImageView* _art;
    UIStackView *_tabs,*_subTabs;
    UIView* _divider;
    UIView *_rangeBox,*_track,*_fill,*_knob;
    UILabel *_number,*_low,*_high;
    UITableView *_table,*_choices;
}
- (void)update:(std::shared_ptr<const Screen>)snapshot;
@end

@implementation TSSettingsPanel
- (UITableView*)makeList {
    UITableView* list=[[UITableView alloc] initWithFrame:CGRectZero style:UITableViewStylePlain];
    list.backgroundColor=UIColor.clearColor;
    list.delegate=self;
    list.dataSource=self;
    // The gamepad computes offsets from actual grouped row heights.
    // Estimated heights can move the last row after we have revealed it.
    list.estimatedRowHeight=0;
    list.estimatedSectionHeaderHeight=0;
    list.estimatedSectionFooterHeight=0;
    list.contentInset=UIEdgeInsetsMake(8,8,36,8);
    list.contentInsetAdjustmentBehavior=UIScrollViewContentInsetAdjustmentNever;
    list.showsVerticalScrollIndicator=NO;
    [_panel addSubview:list];
    return list;
}
- (instancetype)initWithFrame:(CGRect)frame {
    if ((self=[super initWithFrame:frame])) {
        self.userInteractionEnabled=NO; // SDL already owns the remote and the paired gamepad.
        self.autoresizingMask=UIViewAutoresizingFlexibleWidth|UIViewAutoresizingFlexibleHeight;
        self.backgroundColor=[UIColor colorWithWhite:0 alpha:.64];
        _panel=[TSNotebookPanel new];
        _panel.layer.cornerRadius=18;
        _panel.layer.borderWidth=2;
        _panel.layer.borderColor=[tvTrim() colorWithAlphaComponent:.65].CGColor;
        _panel.clipsToBounds=YES;
        [self addSubview:_panel];
        _heading=MakeLabel(_panel,25,UIFontWeightSemibold,tvPaper());
        _heading.text=@"2 Ship 2 Harkinian Settings";
        _tabs=[UIStackView new];
        _tabs.distribution=UIStackViewDistributionFillEqually;
        _tabs.spacing=6;
        [_panel addSubview:_tabs];
        _subTabs=[UIStackView new];
        _subTabs.distribution=UIStackViewDistributionFillEqually;
        _subTabs.spacing=6;
        [_panel addSubview:_subTabs];
        _table=[self makeList];
        _choices=[self makeList];
        _choices.rowHeight=49;
        _divider=[UIView new];
        _divider.backgroundColor=[tvTrim() colorWithAlphaComponent:.28];
        [_panel addSubview:_divider];
        _art=[UIImageView new];
        _art.contentMode=UIViewContentModeScaleAspectFit;
        _art.tintColor=tvTrim();
        [_panel addSubview:_art];
        _title=MakeLabel(_panel,34,UIFontWeightSemibold,tvPaper());
        _title.numberOfLines=3;
        _title.adjustsFontSizeToFitWidth=YES;
        _title.minimumScaleFactor=.73;
        _value=MakeLabel(_panel,28,UIFontWeightMedium,tvTrim());
        _value.numberOfLines=2;
        _help=MakeLabel(_panel,24,UIFontWeightRegular,[tvPaper() colorWithAlphaComponent:.9]);
        _help.numberOfLines=0;
        _rangeBox=[UIView new];
        _rangeBox.hidden=YES;
        _rangeBox.layer.cornerRadius=12;
        _rangeBox.layer.borderWidth=2;
        [_panel addSubview:_rangeBox];
        _number=MakeLabel(_rangeBox,42,UIFontWeightSemibold,tvTrim());
        _number.textAlignment=NSTextAlignmentCenter;
        _low=MakeLabel(_rangeBox,20,UIFontWeightMedium,tvPaper());
        _high=MakeLabel(_rangeBox,20,UIFontWeightMedium,tvPaper());
        _high.textAlignment=NSTextAlignmentRight;
        _track=[UIView new];_fill=[UIView new];_knob=[UIView new];
        _track.backgroundColor=[tvPaper() colorWithAlphaComponent:.22];
        _fill.backgroundColor=tvTrim();
        _knob.backgroundColor=tvPaper();
        for (UIView* v in @[_track,_fill,_knob]) {
            v.layer.cornerRadius=v==_knob?10:4;
            [_rangeBox addSubview:v];
        }
        _footer=MakeLabel(_panel,18,UIFontWeightMedium,[tvPaper() colorWithAlphaComponent:.91]);
        _footer.adjustsFontSizeToFitWidth=YES;
        _footer.minimumScaleFactor=.75;
    }
    return self;
}
- (void)layoutSubviews {
    [super layoutSubviews];
    const CGSize size=self.bounds.size;
    _panel.frame=CGRectInset(self.bounds,MIN(80,size.width*.045),MIN(55,size.height*.06));
    CGFloat w=_panel.bounds.size.width,h=_panel.bounds.size.height;
    _heading.frame=CGRectMake(32,15,w-64,45);
    _tabs.frame=CGRectMake(24,68,w-48,62);
    _subTabs.frame=CGRectMake(24,139,w-48,48);
    CGFloat left=(w-100)*.52,top=_subTabs.hidden?150:204,bottom=h-65;
    _table.frame=CGRectMake(24,top,left,bottom-top);
    _divider.frame=CGRectMake(left+48,top,1,bottom-top-15);
    CGFloat x=left+82,width=w-x-36;
    _art.frame=CGRectMake(x,top+27,84,84);
    _title.frame=CGRectMake(x+110,top+10,width-110,116);
    _value.frame=CGRectMake(x,top+133,width,50);
    const CGFloat room=MAX(60,bottom-top-197);
    CGFloat height=MIN(room,[_help sizeThatFits:CGSizeMake(width,CGFLOAT_MAX)].height);
    if (!_choices.hidden) height=MIN(height,room*.36);
    if (!_rangeBox.hidden) height=MIN(height,MAX(0,room-185));
    _help.frame=CGRectMake(x,top+187,width,height);
    CGFloat start=CGRectGetMaxY(_help.frame)+15;
    _choices.frame=CGRectMake(x-8,start,width+16,MAX(0,bottom-start));
    if (!_rangeBox.hidden && _state) {
        const auto& range=_state->rows.at(_state->row).range;
        CGFloat filled=(width-56)*std::clamp(range.fraction,0.,1.);
        _rangeBox.frame=CGRectMake(x,start,width,164);
        _number.frame=CGRectMake(16,12,width-32,62);
        _track.frame=CGRectMake(28,89,width-56,8);
        _fill.frame=CGRectMake(28,89,filled,8);
        _knob.frame=CGRectMake(18+filled,83,20,20);
        _low.frame=CGRectMake(24,113,width/2-24,34);
        _high.frame=CGRectMake(width/2,113,width/2-24,34);
    }
    _footer.frame=CGRectMake(36,h-57,w-72,38);
}
- (BOOL) tableView:(UITableView*)table canFocusRowAtIndexPath:(NSIndexPath*)index { return NO; }
- (NSInteger)tableView:(UITableView*)table numberOfRowsInSection:(NSInteger)section {
    if (!_state) return 0;
    return table==_table ? _state->rows.size() : _state->choices.size();
}
- (BOOL)startsGroup:(NSInteger)i {
    if (!_state || i<0 || size_t(i)>=_state->rows.size()) return NO;
    return !_state->rows[i].group.empty() && (!i || _state->rows[i].group!=_state->rows[i-1].group);
}
- (CGFloat)tableView:(UITableView*)table heightForRowAtIndexPath:(NSIndexPath*)index {
    return table==_choices?49:([self startsGroup:index.row]?106:76);
}
- (UITableViewCell*)tableView:(UITableView*)table cellForRowAtIndexPath:(NSIndexPath*)index {
    BOOL option=table==_choices;
    // A layout pass may still be finishing an old table after switching sections.
    if (!_state || index.row<0 || _state->row<0 || size_t(_state->row)>=_state->rows.size() ||
        size_t(index.row)>=(option?_state->choices.size():_state->rows.size()) ||
        (option && !_state->details.empty() && size_t(index.row)>=_state->details.size())) {
        return [[UITableViewCell alloc] initWithStyle:UITableViewCellStyleDefault reuseIdentifier:nil];
    }
    BOOL selected=option ? index.row==_state->choice : index.row==_state->row;
    BOOL focused=selected && (option==(_state->editing || _state->inGroup));
    auto& row=_state->rows[_state->row];
    BOOL detail=option && !_state->details.empty();
    const auto& item=detail?_state->details.at(index.row):(option?row:_state->rows[index.row]);
    TSSettingRow* cell=[table dequeueReusableCellWithIdentifier:@"setting"];
    if (!cell) cell=[[TSSettingRow alloc] initWithStyle:UITableViewCellStyleSubtitle reuseIdentifier:@"setting"];
    cell.startsGroup=!option && [self startsGroup:index.row];
    cell.groupLabel.text=Title(item.group).uppercaseString;
    cell.selectionStyle=UITableViewCellSelectionStyleNone;
    cell.textLabel.font=[UIFont systemFontOfSize:option?22:25 weight:UIFontWeightMedium];
    cell.textLabel.adjustsFontSizeToFitWidth=YES;
    cell.textLabel.minimumScaleFactor=.73;
    cell.textLabel.text=option?Title(_state->choices[index.row]):Title(item.name);
    cell.textLabel.textColor=[tvPaper() colorWithAlphaComponent:item.disabled?.48:1];
    cell.detailTextLabel.font=[UIFont systemFontOfSize:18];
    cell.detailTextLabel.textColor=[tvPaper() colorWithAlphaComponent:.74];
    cell.detailTextLabel.text=option?(detail && item.toggle<0 ? Title(item.value):nil):Title(item.value);
    cell.togglePill.hidden=(option && !detail) || item.toggle<0;
    if (!cell.togglePill.hidden) {
        cell.togglePill.offLabel.text=Title(item.labels.first);
        cell.togglePill.onLabel.text=Title(item.labels.second);
        [cell.togglePill setOn:item.toggle==1];
    }
    cell.imageView.image=option ? [UIImage systemImageNamed:!_state->inGroup || _state->editing ? (index.row==_state->applied?@"checkmark.circle.fill":@"circle") : @"chevron.right"]
                               : Symbol([Title(item.name) stringByAppendingFormat:@" %@",Title(item.group)]);
    cell.imageView.tintColor=focused?tvTrim():[tvPaper() colorWithAlphaComponent:.7];
    UIBackgroundConfiguration* background=[UIBackgroundConfiguration clearConfiguration];
    background.backgroundColor=focused?[tvTrim() colorWithAlphaComponent:.17]:selected?[tvPaper() colorWithAlphaComponent:.075]:[UIColor colorWithWhite:1 alpha:.025];
    background.strokeColor=focused?tvTrim():UIColor.clearColor;
    background.strokeWidth=focused?2:0;
    background.backgroundInsets=NSDirectionalEdgeInsetsMake(cell.startsGroup?32:5,0,5,0);
    background.cornerRadius=8;
    cell.backgroundConfiguration=background;
    return cell;
}
- (void)reveal:(UITableView*)list index:(NSInteger)i {
    NSIndexPath* path=[NSIndexPath indexPathForRow:i inSection:0];
    [list layoutIfNeeded];
    CGRect r=[list rectForRowAtIndexPath:path];
    CGFloat y=list.contentOffset.y;
    UIEdgeInsets padding=list.contentInset;
    CGFloat viewport=CGRectGetHeight(list.bounds);
    CGFloat last=MAX(-padding.top,list.contentSize.height-viewport+padding.bottom);
    if (CGRectGetMinY(r)<y+padding.top) y=CGRectGetMinY(r)-padding.top;
    if (CGRectGetMaxY(r)>y+viewport-padding.bottom) y=CGRectGetMaxY(r)-viewport+padding.bottom;
    [list setContentOffset:CGPointMake(list.contentOffset.x,MIN(last,MAX(-padding.top,y))) animated:NO];
}
- (void)update:(std::shared_ptr<const Screen>)snapshot {
    auto old=_state;
    BOOL changedTab=!old || old->tab!=snapshot->tab || old->tabs!=snapshot->tabs;
    BOOL changedSection=changedTab || old->subTabs!=snapshot->subTabs || old->subTab!=snapshot->subTab;
    // UIKit may request cells synchronously while laying out a shorter page.
    // Invalidate BOTH lists before changing frames, visibility or scroll offsets.
    _state=snapshot;
    if (changedSection || old->rows!=snapshot->rows || old->editing!=snapshot->editing ||
        old->inGroup!=snapshot->inGroup) {
        [_table reloadData];
    } else if (old->row!=snapshot->row) {
        [_table reconfigureRowsAtIndexPaths:@[[NSIndexPath indexPathForRow:old->row inSection:0],
                                              [NSIndexPath indexPathForRow:snapshot->row inSection:0]]];
    }
    if (changedSection || old->row!=snapshot->row || old->choices!=snapshot->choices ||
        old->details!=snapshot->details || old->choice!=snapshot->choice || old->applied!=snapshot->applied ||
        old->editing!=snapshot->editing || old->inGroup!=snapshot->inGroup) [_choices reloadData];
    if (changedSection) {
        for (UITableView* list in @[_table,_choices])
            [list setContentOffset:CGPointMake(list.contentOffset.x,-list.contentInset.top) animated:NO];
    }
    if (changedTab) {
        for (UIView* tab in _tabs.arrangedSubviews) [tab removeFromSuperview];
        for (int i=0;i<(int)snapshot->tabs.size();++i) {
            UILabel* tab=MakeLabel(_tabs,20,UIFontWeightSemibold,tvPaper());
            tab.text=Title(snapshot->tabs[i]);
            tab.textAlignment=NSTextAlignmentCenter;
            tab.adjustsFontSizeToFitWidth=YES;
            tab.minimumScaleFactor=.72;
            BOOL selected=i==snapshot->tab;
            tab.textColor=selected?tvTrim():tvPaper();
            tab.backgroundColor=selected?[tvTrim() colorWithAlphaComponent:.12]:[UIColor colorWithWhite:1 alpha:.025];
            tab.layer.cornerRadius=7;
            tab.layer.borderWidth=selected?1.5:0;
            tab.layer.borderColor=tvTrim().CGColor;
            [_tabs addArrangedSubview:tab];
        }
    }
    if (!old || old->subTabs!=snapshot->subTabs || old->subTab!=snapshot->subTab) {
        for (UIView* tab in _subTabs.arrangedSubviews) [tab removeFromSuperview];
        _subTabs.hidden=snapshot->subTabs.size()<=1;
        for (int i=0;!_subTabs.hidden && i<(int)snapshot->subTabs.size();++i) {
            UILabel* tab=MakeLabel(_subTabs,21,UIFontWeightSemibold,tvPaper());
            tab.text=Title(snapshot->subTabs[i]);
            tab.textAlignment=NSTextAlignmentCenter;
            tab.adjustsFontSizeToFitWidth=YES;
            tab.minimumScaleFactor=.72;
            BOOL selected=i==snapshot->subTab;
            tab.textColor=selected?tvTrim():[tvPaper() colorWithAlphaComponent:.82];
            tab.backgroundColor=selected?[tvTrim() colorWithAlphaComponent:.13]:[UIColor colorWithWhite:1 alpha:.03];
            tab.layer.cornerRadius=6;
            tab.layer.borderWidth=selected?1.25:0;
            tab.clipsToBounds=YES;
            tab.layer.borderColor=tvTrim().CGColor;
            [_subTabs addArrangedSubview:tab];
        }
    }
    const auto& row=snapshot->rows.at(snapshot->row);
    _art.image=Symbol([Title(row.name) stringByAppendingFormat:@" %@",Title(row.group)]);
    _title.text=Title(row.name);
    _value.text=Title(row.value);
    _help.text=Title(row.help);
    _choices.hidden=snapshot->choices.empty();
    _rangeBox.hidden=row.range.low.empty() || row.disabled;
    if (!_rangeBox.hidden) {
        _value.text=snapshot->editing?(snapshot->savePage?@"Preview — not applied":@"Adjusting live"):@"A or → to adjust";
        _number.text=[NSString stringWithFormat:@"‹    %@    ›",Title(row.value)];
        _low.text=Title(row.range.low);
        _high.text=Title(row.range.high);
        _rangeBox.layer.borderColor=(snapshot->editing?tvTrim():[tvPaper() colorWithAlphaComponent:.23]).CGColor;
        _rangeBox.backgroundColor=[tvTrim() colorWithAlphaComponent:snapshot->editing?.10:.025];
    }
    if (snapshot->inGroup && !snapshot->editing) {
        _help.text=@"Use ↑ / ↓ to choose a setting. A switches a pair or opens a longer list. B returns.";
    }
    NSString* hint=snapshot->subTabs.size()>1 ? @"ZL / ZR  Sub-tabs" : @"ZL / ZR  Page";
    NSString* action=!_rangeBox.hidden && snapshot->editing ? @"← / →  Adjust live     A / B  Return to list"
        : !_rangeBox.hidden ? @"↑ / ↓  Navigate     A / →  Adjust on right     B  Back"
        : snapshot->editing ? @"↑ / ↓  Choose     A  Apply     B  Cancel"
        : snapshot->inGroup ? @"↑ / ↓  Choose setting     A  Toggle or edit     B / ←  Return"
        : row.toggle>=0 ? @"↑ / ↓  Navigate     A  Switch     ← / →  Set value     B  Back"
        : !snapshot->choices.empty() ? @"↑ / ↓  Navigate     A / →  Choose on right     B  Back"
        : @"↑ / ↓  Navigate     A  Select     B  Back";
    if (snapshot->savePage && snapshot->editing) {
        hint=@"ZL / ZR  Large steps";
        action=_rangeBox.hidden?@"↑ / ↓  Choose     A  Apply     B  Cancel":@"← / →  Adjust     ↑ / ↓  Larger step     A  Apply     B  Cancel";
    }
    _footer.text=[NSString stringWithFormat:@"L / R  Tabs       %@       %@       Select  Resume",hint,action];
    [self setNeedsLayout];
    [self layoutIfNeeded];
    if (!_choices.hidden) [self reveal:_choices index:snapshot->choice];
    [self reveal:_table index:snapshot->row];
}
@end

// UIKit owns the draft. Only the game thread may apply a completed edit.
static std::mutex nameLock;
static unsigned nameRequest;
static bool nameReady, nameAccepted;
static std::string nameResult;
@interface TSNameField : UITextField <UITextFieldDelegate>
@property(nonatomic) unsigned request;
@property(nonatomic) BOOL settingEntry;
@end
@implementation TSNameField
- (void)finish:(BOOL)accepted {
    { std::lock_guard guard(nameLock);
      if (self.request==nameRequest && !nameReady) {
          nameResult=accepted ? (self.text.UTF8String ?: "") : "";
          nameReady=true; nameAccepted=accepted;
      }
    }
    self.delegate=nil;
    [self resignFirstResponder];
    [self removeFromSuperview];
}
- (BOOL)textField:(UITextField*)field shouldChangeCharactersInRange:(NSRange)range replacementString:(NSString*)text {
    NSString* candidate=[field.text stringByReplacingCharactersInRange:range withString:text];
    if (self.settingEntry) return candidate.length <= 255;
    NSCharacterSet* allowed=[NSCharacterSet characterSetWithCharactersInString:@"0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz -."];
    return candidate.length<=8 && [candidate rangeOfCharacterFromSet:allowed.invertedSet].location==NSNotFound;
}
- (BOOL)textFieldShouldReturn:(UITextField*)field {
    if (!self.settingEntry && ![field.text stringByTrimmingCharactersInSet:NSCharacterSet.whitespaceCharacterSet].length) return NO;
    [self finish:YES]; return YES;
}
- (void)textFieldDidEndEditing:(UITextField*)field { [self finish:NO]; }
@end

namespace TVSettings {
static TSSettingsPanel* panel;
static TSNameField* nameField;
void BeginNameEntry(const std::string& text, const std::string& setting) {
    unsigned token;
    { std::lock_guard guard(nameLock); token=++nameRequest; nameReady=false; nameAccepted=false; nameResult.clear(); }
    NSString* initial=[NSString stringWithUTF8String:text.c_str()] ?: @"";
    NSString* label=setting.empty()?nil:[NSString stringWithUTF8String:setting.c_str()];
    dispatch_async(dispatch_get_main_queue(), ^{
        { std::lock_guard guard(nameLock); if (token!=nameRequest) return; }
        TSNameField* f=[[TSNameField alloc] initWithFrame:CGRectMake(0,0,440,72)];
        nameField=f; f.request=token; f.delegate=f; f.text=initial; f.settingEntry=label!=nil;
        f.placeholder=label ?: @"Player Name"; f.accessibilityLabel=f.placeholder; f.returnKeyType=UIReturnKeyDone;
        f.autocorrectionType=UITextAutocorrectionTypeNo; f.autocapitalizationType=UITextAutocapitalizationTypeNone;
        UIWindow* w=panel.window; f.center=CGPointMake(CGRectGetMidX(w.bounds),CGRectGetMidY(w.bounds));
        [w addSubview:f];
        if (!w || ![f becomeFirstResponder]) [f finish:NO];
        else [f selectAll:nil];
    });
}
bool PollNameEntry(std::string& text,bool& accepted) {
    std::lock_guard guard(nameLock);
    if (!nameReady) return false;
    text=nameResult; accepted=nameAccepted; nameReady=false; return true;
}
void CancelNameEntry() {
    unsigned stale;
    { std::lock_guard guard(nameLock); stale=nameRequest++; nameReady=false; }
    dispatch_async(dispatch_get_main_queue(), ^{ if (nameField.request==stale) { [nameField finish:NO]; nameField=nil; } });
}
static std::shared_ptr<const Screen> previous;
void Present(const Screen& screen) {
    if (screen.rows.empty() || screen.row < 0 || (size_t)screen.row >= screen.rows.size()) { Hide(); return; }
    if (previous && *previous==screen) return;
    previous=std::make_shared<Screen>(screen);
    auto copy=previous;
    dispatch_async(dispatch_get_main_queue(), ^{
        UIWindow* window = nil;
        for (UIScene* scene in UIApplication.sharedApplication.connectedScenes) {
            if (![scene isKindOfClass:UIWindowScene.class] || scene.activationState==UISceneActivationStateBackground) continue;
            for (UIWindow* w in ((UIWindowScene*)scene).windows) if (w.isKeyWindow) window=w;
        }
        if (!window) return;
        if (!panel) {
            panel=[[TSSettingsPanel alloc] initWithFrame:window.bounds];
            [window addSubview:panel];
            panel.alpha=0;
            [UIView animateWithDuration:.16 animations:^{panel.alpha=1;}];
        }
        // Keep both highlights and the scroll position in the same UIKit transaction.
        [UIView performWithoutAnimation:^{
            [panel update:copy];
            [panel layoutIfNeeded];
        }];
    });
}

void Hide() {
    if (!previous) return;
    previous.reset();
    CancelNameEntry();
    dispatch_async(dispatch_get_main_queue(), ^{
        [panel removeFromSuperview];
        panel=nil;
    });
}
}
