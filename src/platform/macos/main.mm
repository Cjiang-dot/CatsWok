#include "core/messages.h"
#import <AppKit/AppKit.h>
#import <Carbon/Carbon.h>
#include "core/save_location.h"
#include <cstdlib>
#include "scene/desktop_controls.h"
#include "scene/pet_view.h"
#include "login_startup.h"
#include <memory>

static NSString* localized(i18n::Message message) {
    return [NSString stringWithUTF8String:message.utf8()];
}

static double now() { return NSProcessInfo.processInfo.systemUptime; }

class ObsSurface {
public:
    void draw(kitchen::Session& session,art::NoodleVisuals& noodles) {
        const auto viewport = layout.update(session.game);
        const int width = int(viewport.width), height = int(viewport.height);
        if (!context || CGBitmapContextGetWidth(context.get()) != std::size_t(width) ||
            CGBitmapContextGetHeight(context.get()) != std::size_t(height)) {
            CGColorSpaceRef colorSpace = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
            context.reset(CGBitmapContextCreate(nullptr, width, height, 8, width * 4, colorSpace,
                CGBitmapInfo(kCGImageAlphaPremultipliedFirst) | kCGBitmapByteOrder32Little));
            CGColorSpaceRelease(colorSpace);
        }
        if (!context) return;
        auto ctx = context.get();
        CGContextClearRect(ctx, CGRectMake(0, 0, width, height));
        [NSGraphicsContext saveGraphicsState];
        CGContextSaveGState(ctx);
        CGContextTranslateCTM(ctx, 0, height);
        CGContextScaleCTM(ctx, 1, -1);
        NSGraphicsContext.currentContext = [NSGraphicsContext graphicsContextWithCGContext:ctx flipped:YES];
        macdraw::Graphics graphics(ctx);
        viewport.draw(graphics, session.game, session.motion, noodles, -1);
        CGContextRestoreGState(ctx);
        [NSGraphicsContext restoreGraphicsState];
        CGContextFlush(ctx);
        session.obs.publishPremultipliedBGRA(static_cast<const std::uint8_t*>(CGBitmapContextGetData(ctx)),
                                            width, height, int(CGBitmapContextGetBytesPerRow(ctx)));
    }

    void reset() { context.reset(); }

private:
    art::ObsViewport layout;
    std::unique_ptr<CGContext, decltype(&CGContextRelease)> context{nullptr, CGContextRelease};
};

static player_files::Location saveLocation() {
    if (const char* dir = std::getenv("CATSWOK_DATA_DIR"); dir && *dir)
        return {std::filesystem::absolute(dir)};
    NSURL* support=[NSFileManager.defaultManager URLForDirectory:NSApplicationSupportDirectory
        inDomain:NSUserDomainMask appropriateForURL:nil create:NO error:nullptr];
    if (!support.fileSystemRepresentation) throw std::runtime_error(msg::applicationSupportUnavailable.utf8());
    std::filesystem::path root(support.fileSystemRepresentation);
    return {root / "org.catswok.DesktopPet"};
}

static unsigned binding(CGKeyCode key) {
    // Virtual positions match the existing portable binding values.
    static constexpr unsigned ansi[] = {
        'A','S','D','F','H','G','Z','X','C','V',0,'B','Q','W','E','R',
        'Y','T','1','2','3','4','6','5',0xbb,'9','7',0xbd,'8','0',0xdd,'O',
        'U',0xdb,'I','P',0x0d,'L','J',0xde,'K',0xba,0xdc,0xbc,0xbf,'N','M',0xbe,
        0x09,0x20,0xc0,0x08,0,0x1b
    };
    if (key < std::size(ansi)) return ansi[key];
    switch (key) {
    case kVK_LeftArrow: return keycode::left;
    case kVK_RightArrow: return keycode::right;
    case kVK_UpArrow: return keycode::up;
    case kVK_DownArrow: return keycode::down;
    case kVK_ANSI_KeypadEnter: return keycode::enter;
    case kVK_F1: return 0x70; case kVK_F2: return 0x71; case kVK_F3: return 0x72;
    case kVK_F4: return 0x73; case kVK_F5: return 0x74; case kVK_F6: return 0x75;
    case kVK_F7: return 0x76; case kVK_F8: return 0x77; case kVK_F9: return 0x78;
    case kVK_F10: return 0x79; case kVK_F11: return 0x7a; case kVK_F12: return 0x7b;
    case kVK_Shift: case kVK_RightShift: return 0x10;
    case kVK_Control: case kVK_RightControl: return 0x11;
    case kVK_Option: case kVK_RightOption: return 0x12;
    default: return 0;
    }
}

@interface PetPanel : NSPanel
@end
@implementation PetPanel
- (BOOL)canBecomeKeyWindow { return YES; }
@end

@class KitchenApp;
@interface PetView : NSView
@property(nonatomic,weak) KitchenApp* host;
- (art::PetViewport)viewport;
@end
@interface ShopView : NSView <NSSearchFieldDelegate>
@property(nonatomic,weak) KitchenApp* host;
@property(nonatomic,strong) NSSearchField* search;
- (void)updateSearch;
@end

@interface KitchenApp : NSObject<NSApplicationDelegate, NSMenuDelegate, NSWindowDelegate> {
@public
    std::unique_ptr<player_files::Profile> files;
    std::unique_ptr<kitchen::Session> session;
    std::unique_ptr<desktop::Controls> controls;
    art::NoodleVisuals noodles;
    ObsSurface obsSurface;
    art::PetWindowLayout windowLayout;
    art::SceneLayout scene;
    PetPanel* panel;
    PetView* pet;
    NSWindow* shop;
    NSPanel* toolsPanel;
    NSTextField* toolsDescription;
    ShopView* page;
    NSMenu* petMenu;
    NSMenu* statusMenu;
    NSStatusItem* status;
    NSTimer* timer;
    id keyMonitor;
    CFMachPortRef tap;
    CFRunLoopSourceRef source;
    NSPoint previous;
    bool sampled, dragging, trackingMenu, passThrough;
}
- (void)connectTap;
- (void)refreshShop;
- (void)openShop:(id)sender;
- (void)openTrayLayout:(id)sender;
- (void)openTools:(id)sender;
- (void)performTool:(kitchen::ToolAction)action;
- (void)setObsMode:(kitchen::ObsMode)mode;
@end

@implementation PetView
- (BOOL)isFlipped { return YES; }
- (BOOL)isOpaque { return NO; }
- (BOOL)acceptsFirstResponder { return YES; }
- (BOOL)acceptsFirstMouse:(NSEvent*)event { return YES; }
- (art::PetViewport)viewport {
    return {self.host->scene, float(self.bounds.size.width), float(self.bounds.size.height)};
}
- (void)drawRect:(NSRect)dirty {
    KitchenApp* h=self.host;
    CGContextRef ctx=NSGraphicsContext.currentContext.CGContext;
    CGContextClearRect(ctx,dirty);
    macdraw::Graphics g(ctx);
    const auto viewport = [self viewport];
    int hovered = -1;
    if (!h->dragging && !h->passThrough && !h->trackingMenu && !NSApp.modalWindow) {
        const auto screen = NSEvent.mouseLocation;
        const auto local = [self convertPoint:[self.window convertPointFromScreen:screen] fromView:nil];
        hovered = viewport.ingredientAt(h->session->game, local.x, local.y);
        if (hovered >= 0 && [NSWindow windowNumberAtPoint:screen belowWindowWithWindowNumber:0] != self.window.windowNumber)
            hovered = -1;
    }
    viewport.draw(g, h->session->game, h->session->motion, h->noodles, hovered);
}
- (void)mouseDown:(NSEvent*)event {
    KitchenApp* h=self.host;
    auto& game=h->session->game;
    const auto point=[self convertPoint:event.locationInWindow fromView:nil];
    const int tray=[self viewport].ingredientAt(game,point.x,point.y);
    if (tray>=0) { if(!h->controls->kitchen.trayMode(game))h->session->preferIngredient(tray); [h refreshShop]; return; }
    [self.window makeKeyWindow];
    [self.window makeFirstResponder:self];
    h->dragging=true;
    [self.window performWindowDragWithEvent:event];
    h->dragging=false;
    h->sampled=false;
}
@end

@implementation ShopView
- (BOOL)isFlipped { return YES; }
- (BOOL)acceptsFirstResponder { return YES; }
- (void)updateSearch {
    auto& ui=self.host->controls->kitchen;
    bool visible=self.host->session->game.kitchenTab==2;
    self.search.hidden=!visible;
    if (!visible) return;
    const auto rect=ui.searchBox(int(self.bounds.size.width));
    self.search.frame=NSMakeRect(rect.X,rect.Y,rect.Width,rect.Height);
    NSString* value=macdraw::textString(ui.foodSearch.c_str(),-1);
    if (![self.search.stringValue isEqualToString:value]) self.search.stringValue=value;
}
- (void)controlTextDidChange:(NSNotification*)note {
    NSData* data=[self.search.stringValue dataUsingEncoding:NSUTF32LittleEndianStringEncoding];
    std::wstring query(data.length/sizeof(wchar_t),L'\0');
    if (data.length) [data getBytes:query.data() length:data.length];
    self.host->controls->kitchen.search(std::move(query));
    self.needsDisplay=YES;
}
- (BOOL)control:(NSControl*)control textView:(NSTextView*)view doCommandBySelector:(SEL)selector {
    if (selector!=@selector(insertNewline:) && selector!=@selector(cancelOperation:)) return NO;
    if (selector==@selector(cancelOperation:)) { self.host->controls->kitchen.search(L""); [self updateSearch]; }
    [self.window makeFirstResponder:self];
    self.needsDisplay=YES;
    return YES;
}
- (void)drawRect:(NSRect)dirty {
    macdraw::Graphics g(NSGraphicsContext.currentContext.CGContext);
    self.host->controls->kitchen.paint(g,self.host->session->game,int(self.bounds.size.width),int(self.bounds.size.height));
}
- (void)mouseDown:(NSEvent*)event {
    [self.window makeFirstResponder:self];
    const auto p=[self convertPoint:event.locationInWindow fromView:nil];
    if(event.clickCount==2 && backkitchen::onToolsTitle(p.x,p.y)){[self.host openTools:nil];return;}
    auto* host=self.host;
    host->controls->kitchen.pointerDown(host->session->game,p.x,p.y,int(self.bounds.size.width),int(self.bounds.size.height),now());
    self.needsDisplay=YES;
}
- (void)rightMouseDown:(NSEvent*)event {
    const auto p=[self convertPoint:event.locationInWindow fromView:nil];
    auto* host=self.host;
    if(host->controls->kitchen.trayRightClick(host->session->game,p.x,p.y,int(self.bounds.size.width),int(self.bounds.size.height)))self.needsDisplay=YES;
}
- (void)mouseDragged:(NSEvent*)event {
    const auto p=[self convertPoint:event.locationInWindow fromView:nil];
    auto* host=self.host;
    if(host->controls->kitchen.pointerMove(host->session->game,p.x,p.y,int(self.bounds.size.width),int(self.bounds.size.height),now()))self.needsDisplay=YES;
}
- (void)mouseUp:(NSEvent*)event {
    const auto p=[self convertPoint:event.locationInWindow fromView:nil];
    if(event.clickCount==2 && backkitchen::onToolsTitle(p.x,p.y))return;
    self.host->controls->pointerUp(p.x,p.y,int(self.bounds.size.width),int(self.bounds.size.height),now());
    [self.host refreshShop];
}
- (void)scrollWheel:(NSEvent*)event {
    const double delta=event.hasPreciseScrollingDeltas ? event.scrollingDeltaY : event.scrollingDeltaY*36;
    self.host->controls->scroll(int(std::lround(-delta)),int(self.bounds.size.height));
    self.needsDisplay=YES;
}
- (void)setFrameSize:(NSSize)size { [super setFrameSize:size]; if(self.host) [self updateSearch]; }
@end

static CGEventRef backgroundEvent(CGEventTapProxy,CGEventType type,CGEventRef event,void* info) {
    KitchenApp* h=(__bridge KitchenApp*)info;
    if(type==kCGEventTapDisabledByTimeout || type==kCGEventTapDisabledByUserInput) {
        h->controls->cancelInput(); CGEventTapEnable(h->tap,true); return event;
    }
    // Foreground keys use the local AppKit monitor, including input-method handling.
    if (type==kCGEventKeyUp) {
        h->controls->release(binding(CGEventGetIntegerValueField(event,kCGKeyboardEventKeycode)));
        return event;
    }
    if (h->trackingMenu || h->dragging || NSApp.modalWindow) return event;
    if (type==kCGEventKeyDown || type==kCGEventFlagsChanged) {
        if (NSApp.isActive && NSApp.keyWindow) return event;
        CGKeyCode key=CGEventGetIntegerValueField(event,kCGKeyboardEventKeycode);
        if (type==kCGEventFlagsChanged && !CGEventSourceKeyState(kCGEventSourceStateCombinedSessionState,key))
            h->controls->release(binding(key));
        else if (!CGEventGetIntegerValueField(event,kCGKeyboardEventAutorepeat))
            h->controls->press(binding(key),desktop::Focus::play,now(),0);
    } else {
        const auto p=NSEvent.mouseLocation;
        if ((h->panel.visible && NSPointInRect(p,h->panel.frame)) || (h->shop.visible && NSPointInRect(p,h->shop.frame)) ||
            (h->toolsPanel.visible && NSPointInRect(p,h->toolsPanel.frame))) return event;
        if (type==kCGEventOtherMouseDown && CGEventGetIntegerValueField(event,kCGMouseEventButtonNumber)!=2) return event;
        unsigned button=type==kCGEventLeftMouseDown?1:(type==kCGEventRightMouseDown?2:4);
        const bool editing=NSApp.isActive && (h->shop.isKeyWindow || h->toolsPanel.isKeyWindow);
        h->controls->mouseButton(button,editing?desktop::Focus::kitchen:desktop::Focus::play,now());
    }
    return event;
}

@implementation KitchenApp
- (void)applicationDidFinishLaunching:(NSNotification*)note {
    std::vector<std::string> languages;
    for (NSString* language in NSLocale.preferredLanguages) languages.emplace_back(language.UTF8String);
    i18n::selectLanguages(languages);
    try {
        files=std::make_unique<player_files::Profile>(saveLocation());
        session=std::make_unique<kitchen::Session>(files->save);
        controls.reset(new desktop::Controls{*session});
    } catch(const std::exception& error) {
        NSAlert* alert=[NSAlert new]; alert.messageText=localized(msg::saveDirectoryUnavailable);
        alert.informativeText=[NSString stringWithUTF8String:error.what()]; [alert runModal]; [NSApp terminate:nil]; return;
    }
    session->startClock(now());
    scene=art::sceneLayout(session->game);
    const float scale=session->game.scale/100.f;
    auto f=NSScreen.mainScreen.visibleFrame;
    NSSize size=NSMakeSize(scene.width*scale,scene.height*scale);
    NSRect frame=NSMakeRect(NSMaxX(f)-size.width-10,NSMinY(f)+6,size.width,size.height);
    if(session->game.x!=INT_MIN && session->game.y!=INT_MIN) {
        NSRect saved=frame; saved.origin=NSMakePoint(session->game.x,session->game.y);
        for(NSScreen* screen in NSScreen.screens) if(NSIntersectsRect(saved,screen.visibleFrame)){frame=saved;break;}
    }
    panel=[[PetPanel alloc] initWithContentRect:frame styleMask:NSWindowStyleMaskBorderless backing:NSBackingStoreBuffered defer:NO];
    panel.title=localized(msg::appTitle); panel.hidesOnDeactivate=NO; panel.opaque=NO; panel.hasShadow=NO;
    panel.backgroundColor=NSColor.clearColor; panel.level=NSFloatingWindowLevel; panel.delegate=self;
    panel.collectionBehavior=NSWindowCollectionBehaviorCanJoinAllSpaces|NSWindowCollectionBehaviorFullScreenAuxiliary;
    pet=[[PetView alloc] initWithFrame:NSMakeRect(0,0,size.width,size.height)]; pet.host=self; panel.contentView=pet;
    petMenu=[[NSMenu alloc] initWithTitle:localized(msg::appTitle)]; petMenu.delegate=self; pet.menu=petMenu;
    statusMenu=[[NSMenu alloc] initWithTitle:localized(msg::appTitle)]; statusMenu.delegate=self;
    status=[NSStatusBar.systemStatusBar statusItemWithLength:NSVariableStatusItemLength]; status.button.title=localized(msg::wokCat); status.menu=statusMenu;
    [self setObsMode:session->game.obsMode];
    [self connectTap];
    __weak KitchenApp* weakSelf=self;
    keyMonitor=[NSEvent addLocalMonitorForEventsMatchingMask:NSEventMaskKeyDown|NSEventMaskKeyUp|NSEventMaskFlagsChanged handler:^NSEvent*(NSEvent* event) {
        KitchenApp* h=weakSelf; if(!h) return event;
        const unsigned key=binding(event.keyCode);
        if(event.type==NSEventTypeKeyUp || (event.type==NSEventTypeFlagsChanged &&
           !CGEventSourceKeyState(kCGEventSourceStateCombinedSessionState,event.keyCode))){h->controls->release(key);return event;}
        if(h->trackingMenu) return event;
        const bool inShop=h->shop && event.window==h->shop;
        if(inShop && h->page.search.currentEditor) return event;
        if(event.window!=h->panel && !inShop) return event;
        if(event.type==NSEventTypeKeyDown && event.isARepeat) return nil;
        if(inShop && key==keycode::escape && !h->controls->kitchen.capturingKey){
            if(h->controls->kitchen.exitTrayMode(h->session->game))[h refreshShop];else [h->shop close];return nil;
        }
        if(h->controls->press(key,inShop?desktop::Focus::kitchen:desktop::Focus::play,now(),int(h->page.bounds.size.height))){
            if(inShop)[h refreshShop]; return nil;
        }
        return event;
    }];
    timer=[NSTimer timerWithTimeInterval:1./60 target:self selector:@selector(tick:) userInfo:nil repeats:YES];
    [NSRunLoop.mainRunLoop addTimer:timer forMode:NSRunLoopCommonModes];
}
- (void)connectTap {
    if(tap || !CGPreflightListenEventAccess())return;
    const CGEventMask mask=CGEventMaskBit(kCGEventKeyDown)|CGEventMaskBit(kCGEventKeyUp)|CGEventMaskBit(kCGEventFlagsChanged)|
        CGEventMaskBit(kCGEventLeftMouseDown)|CGEventMaskBit(kCGEventRightMouseDown)|CGEventMaskBit(kCGEventOtherMouseDown);
    tap=CGEventTapCreate(kCGSessionEventTap,kCGHeadInsertEventTap,kCGEventTapOptionListenOnly,mask,backgroundEvent,(__bridge void*)self);
    if(!tap)return;
    source=CFMachPortCreateRunLoopSource(nullptr,tap,0); CFRunLoopAddSource(CFRunLoopGetMain(),source,kCFRunLoopCommonModes); CGEventTapEnable(tap,true);
}
- (void)tick:(NSTimer*)sender {
    auto& game=session->game;
    const double t=now();
    if(shop.visible && controls->kitchen.tickTrayEffects(game,t))[self refreshShop];
    const NSPoint p=NSEvent.mouseLocation, local=[pet convertPoint:[panel convertPointFromScreen:p] fromView:nil];
    const float scale=game.scale/100.f;
    kitchen::FrameInput input;
    input.gazeFromEyes=[pet viewport].gaze(local.x,local.y);
    const bool overShop=(shop.visible && NSPointInRect(p,shop.frame)) ||
        (toolsPanel.visible && NSPointInRect(p,toolsPanel.frame));
    if(sampled && !trackingMenu && !dragging && !overShop && !toolsPanel.isKeyWindow && !controls->kitchen.capturingKey && !controls->kitchen.trayMode(game) && !NSApp.modalWindow) input.pointerDelta={float(p.x-previous.x),float(previous.y-p.y)};
    auto focus=desktop::Focus::play;
    if(trackingMenu || NSApp.modalWindow || toolsPanel.isKeyWindow || dragging)focus=desktop::Focus::menu;
    else if(shop.isKeyWindow)focus=page.search.currentEditor?desktop::Focus::textField:desktop::Focus::kitchen;
    input.tossKeyHeld=controls->holdingToss(focus);
    if(session->step(t,input)) [self refreshShop];
    previous=p; sampled=true;
    const auto next=windowLayout.update(game,session->motion);
    const NSSize size=NSMakeSize(next.width*scale,next.height*scale);
    if(!NSEqualSizes(size,panel.frame.size) || next.offsetX!=scene.offsetX || next.offsetY!=scene.offsetY) {
        auto f=panel.frame; f.origin.x+=(scene.offsetX-next.offsetX)*scale;
        f.origin.y+=f.size.height-size.height+(next.offsetY-scene.offsetY)*scale; f.size=size; [panel setFrame:f display:NO];
    }
    scene=next;
    if(panel.visible)pet.needsDisplay=YES;
    if(session->obs.hasClients())obsSurface.draw(*session,noodles);
}
- (void)refreshShop {
    if(shop.visible){[page updateSearch];page.needsDisplay=YES;}
    if(toolsPanel.visible)toolsDescription.stringValue=macdraw::textString(desktop::tools::description(session->game).c_str(),-1);
    pet.needsDisplay=YES;
}
- (void)openShop:(id)sender {
    if(!shop){
        const auto style=NSWindowStyleMaskTitled|NSWindowStyleMaskClosable|NSWindowStyleMaskResizable;
        shop=[[NSWindow alloc] initWithContentRect:NSMakeRect(0,0,820,650) styleMask:style backing:NSBackingStoreBuffered defer:NO];
        shop.title=localized(msg::kitchenTitle); shop.releasedWhenClosed=NO; shop.contentMinSize=NSMakeSize(750,500); shop.delegate=self;
        page=[[ShopView alloc] initWithFrame:NSMakeRect(0,0,820,650)]; page.host=self; shop.contentView=page;
        page.search=[NSSearchField new]; page.search.placeholderString=localized(msg::searchIngredients); page.search.delegate=page;
        page.search.font=macdraw::fontFor(14,false);
        [page addSubview:page.search]; [shop center];
    }
    controls->openPanel(now()); [NSApp activateIgnoringOtherApps:YES]; [shop makeKeyAndOrderFront:nil];
    [shop makeFirstResponder:page]; [self refreshShop];
}
- (void)openTrayLayout:(id)sender {
    controls->kitchen.openTrayEditor(session->game);[self openShop:sender];
}
- (void)openTools:(id)sender {
    controls->openPanel(now());
    if(!toolsPanel) {
        auto style=NSWindowStyleMaskTitled|NSWindowStyleMaskClosable;
        toolsPanel=[[NSPanel alloc] initWithContentRect:NSMakeRect(0,0,330,146)
            styleMask:style backing:NSBackingStoreBuffered defer:NO];
        toolsPanel.title=localized(desktop::tools::title);
        toolsPanel.releasedWhenClosed=NO;toolsPanel.delegate=self;
        toolsDescription=[NSTextField labelWithString:@""];
        toolsDescription.frame=NSMakeRect(18,98,294,30);
        [toolsPanel.contentView addSubview:toolsDescription];
        auto button=[&](i18n::Message caption,SEL action,int y) {
            auto* view=[NSButton buttonWithTitle:localized(caption) target:self action:action];
            view.frame=NSMakeRect(18,y,294,32);
            [toolsPanel.contentView addSubview:view];
        };
        button(desktop::tools::restart,@selector(restart:),58);
        if constexpr(kitchen::debugTools) button(desktop::tools::addCoins,@selector(credit:),18);
        NSRect f=shop.frame;
        [toolsPanel setFrameOrigin:NSMakePoint(NSMidX(f)-165,NSMidY(f)-73)];
    }
    if(!toolsPanel.parentWindow)[shop addChildWindow:toolsPanel ordered:NSWindowAbove];
    [toolsPanel makeKeyAndOrderFront:nil];[self refreshShop];
}
- (void)windowWillClose:(NSNotification*)note {
    if(note.object==shop)controls->kitchen.exitTrayMode(session->game);
    if(note.object==shop && toolsPanel.visible)[toolsPanel close];
    if(note.object==toolsPanel && toolsPanel.parentWindow)[shop removeChildWindow:toolsPanel];
    if(note.object==shop || note.object==toolsPanel)controls->cancelInput();
}
- (void)windowDidResignKey:(NSNotification*)note { if(controls) controls->cancelInput(); }
- (void)windowDidMove:(NSNotification*)note {
    if(note.object!=panel || !session)return;
    session->setWindowPosition(int(panel.frame.origin.x),int(panel.frame.origin.y));
}
- (void)menuWillOpen:(NSMenu*)sender {trackingMenu=true;controls->cancelInput();}
- (void)menuDidClose:(NSMenu*)sender {trackingMenu=false;sampled=false;}
// Two menus behind one set of selectors: the pet window carries kitchen actions, the status
// item carries session actions. Quit stays on both so pass-through can always be undone.
- (void)menuNeedsUpdate:(NSMenu*)sender {
    NSMenu* menu=(sender==petMenu)?petMenu:((sender==statusMenu)?statusMenu:nil);
    if(!menu)return;
    [menu removeAllItems];
    auto item=[&](NSString* title,SEL action){NSMenuItem* it=[menu addItemWithTitle:title action:action keyEquivalent:@""];it.target=self;return it;};
    if(sender==petMenu){
        item(localized(msg::kitchenTitle),@selector(openShop:));
        item(localized(msg::trayLayoutTitle),@selector(openTrayLayout:));
        NSMenu* sizes=[[NSMenu alloc] initWithTitle:localized(msg::scale)];
        for(int n:kitchen::windowScales) {
            auto it=[sizes addItemWithTitle:macdraw::textString(msg::percent.format(n).c_str(),-1) action:@selector(resize:) keyEquivalent:@""];
            it.tag=n;it.target=self;it.state=session->game.scale==n?NSControlStateValueOn:NSControlStateValueOff;
        }
        item(localized(msg::scale),nil).submenu=sizes;
        NSMenu* obsMenu=[[NSMenu alloc] initWithTitle:localized(msg::obsStream)];
        obsMenu.autoenablesItems=NO;
        for (int i=0;i<int(std::size(msg::obsModes));++i) {
            auto mode=[obsMenu addItemWithTitle:localized(msg::obsModes[i]) action:@selector(chooseObsMode:) keyEquivalent:@""];
            mode.target=self;
            mode.tag=i;
            mode.state=int(session->game.obsMode)==i?NSControlStateValueOn:NSControlStateValueOff;
            mode.enabled=i!=int(kitchen::ObsMode::only) || (status.visible && status.button);
        }
        [obsMenu addItem:NSMenuItem.separatorItem];
        auto copy=[obsMenu addItemWithTitle:localized(msg::obsCopyUrl) action:@selector(copyObsUrl:) keyEquivalent:@""];
        copy.target=self;
        const auto url=session->obs.url();
        copy.enabled=!url.empty();
        if(!url.empty()){
            const std::wstring wide(url.begin(),url.end());
            auto label=[obsMenu addItemWithTitle:macdraw::textString(msg::obsUrlLabel.format(wide).c_str(),-1)
                                         action:nil keyEquivalent:@""];
            label.enabled=NO;
        }
        item(localized(msg::obsStream),nil).submenu=obsMenu;
        item(localized(msg::moveToBottomRight),@selector(reposition:));
    }else{
        item(session->game.paused?localized(msg::resumeCooking):localized(msg::pauseCooking),@selector(pause:));
        item(localized(msg::letClicksPassThrough),@selector(pass:)).state=passThrough?NSControlStateValueOn:NSControlStateValueOff;
        const auto startup=login_startup::status();
        auto launch=item(localized(startup==login_startup::Status::approvalRequired?
            msg::launchAtLoginPending:msg::launchAtLogin),@selector(toggleLaunchAtLogin:));
        if(startup==login_startup::Status::enabled)launch.state=NSControlStateValueOn;
        else if(startup==login_startup::Status::approvalRequired)launch.state=NSControlStateValueMixed;
        if(!tap)item(localized(msg::enableBackgroundKeys),@selector(permission:));
        item(localized(msg::startOver),@selector(restart:));
        item(localized(msg::openSourceLicenses),@selector(license:));
    }
    [menu addItem:NSMenuItem.separatorItem];
    item(localized(msg::quit),@selector(quit:));
}
- (void)pause:(id)sender {controls->togglePause(now());sampled=false;}
- (void)pass:(id)sender {passThrough=!passThrough;panel.ignoresMouseEvents=passThrough;}
- (void)resize:(NSMenuItem*)sender {session->setScale(int(sender.tag));}
- (void)toggleLaunchAtLogin:(id)sender {
    const bool enable=login_startup::status()==login_startup::Status::off;
    if(!login_startup::setEnabled(enable)){
        NSAlert* alert=[NSAlert new];
        alert.messageText=localized(msg::launchAtLoginFailed);
        [alert runModal];
    }else if(enable && login_startup::status()==login_startup::Status::approvalRequired){
        NSAlert* alert=[NSAlert new];
        alert.messageText=localized(msg::launchAtLoginPending);
        alert.informativeText=localized(msg::launchAtLoginApproval);
        [alert addButtonWithTitle:localized(msg::openLoginItems)];
        [alert addButtonWithTitle:localized(msg::cancel)];
        if([alert runModal]==NSAlertFirstButtonReturn)login_startup::openSettings();
    }
}
- (void)chooseObsMode:(NSMenuItem*)sender { [self setObsMode:kitchen::ObsMode(sender.tag)]; }
- (void)copyObsUrl:(id)sender {
    const auto url=session->obs.url();
    if(url.empty())return;
    auto clipboard=NSPasteboard.generalPasteboard;
    [clipboard clearContents];
    [clipboard setString:[NSString stringWithUTF8String:url.c_str()] forType:NSPasteboardTypeString];
}
- (void)setObsMode:(kitchen::ObsMode)mode {
    const bool ready=session->setObsMode(mode,status.visible && status.button);
    if(session->game.obsMode==kitchen::ObsMode::only)[panel orderOut:nil];
    else if(!panel.visible)[panel orderFrontRegardless];
    if(session->game.obsMode==kitchen::ObsMode::off)obsSurface.reset();
    controls->cancelInput();
    sampled=false;
    if(!ready){
        NSAlert* alert=[NSAlert new];
        alert.messageText=localized(msg::obsStartFailed);
        [alert runModal];
    }
}
- (void)reposition:(id)sender {auto f=NSScreen.mainScreen.visibleFrame;[panel setFrameOrigin:NSMakePoint(NSMaxX(f)-panel.frame.size.width-10,NSMinY(f)+6)];}
- (void)permission:(id)sender {CGRequestListenEventAccess();[self connectTap];}
- (void)restart:(id)sender { [self performTool:kitchen::ToolAction::restart]; }
- (void)credit:(id)sender { [self performTool:kitchen::ToolAction::addCoins]; }
- (void)performTool:(kitchen::ToolAction)action {
    const auto result=controls->tool(action,now(),[] {
        NSAlert* alert=[NSAlert new];
        alert.messageText=localized(desktop::tools::confirmTitle);
        alert.informativeText=localized(desktop::tools::confirmMessage);
        [alert addButtonWithTitle:localized(desktop::tools::cancel)];
        [alert addButtonWithTitle:localized(desktop::tools::confirmButton)];
        return [alert runModal]==NSAlertSecondButtonReturn;
    });
    if(result==kitchen::ToolResult::saveFailed) {
        NSAlert* error=[NSAlert new];error.messageText=localized(desktop::tools::saveError);[error runModal];
    }
    if(result!=kitchen::ToolResult::applied)return;
    if(action==kitchen::ToolAction::restart) {
        noodles={};sampled=false;
        [self setObsMode:session->game.obsMode];
        if(passThrough)[self pass:nil];
        [self reposition:nil];
    }
    [self refreshShop];
}
- (void)license:(id)sender {
    NSAlert* alert=[NSAlert new];
    alert.messageText=localized(msg::openSourceLicenses);
    NSScrollView* scroll=[[NSScrollView alloc] initWithFrame:NSMakeRect(0,0,460,260)];
    scroll.hasVerticalScroller=YES;
    scroll.borderType=NSBezelBorder;
    NSTextView* text=[[NSTextView alloc] initWithFrame:scroll.contentView.bounds];
    text.editable=NO;
    text.autoresizingMask=NSViewWidthSizable;
    text.verticallyResizable=YES;
    text.textContainer.widthTracksTextView=YES;
    text.string=macdraw::textString(embedded_fonts::notices().c_str(),-1);
    scroll.documentView=text;
    alert.accessoryView=scroll;
    [alert runModal];
}
- (void)quit:(id)sender {[NSApp terminate:nil];}
- (void)applicationWillTerminate:(NSNotification*)note {
    [timer invalidate]; if(keyMonitor)[NSEvent removeMonitor:keyMonitor]; if(session)session->game.save();
    if(source){CFRunLoopRemoveSource(CFRunLoopGetMain(),source,kCFRunLoopCommonModes);CFRelease(source);}
    if(tap){CFMachPortInvalidate(tap);CFRelease(tap);}
}
@end

int main() {
    @autoreleasepool {
        NSApplication* app=NSApplication.sharedApplication;
        [app setActivationPolicy:NSApplicationActivationPolicyAccessory];
        __attribute__((objc_precise_lifetime)) KitchenApp* delegate=[KitchenApp new];
        app.delegate=delegate;
        [app run];
    }
    return 0;
}
