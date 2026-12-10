// FCP HOMER - finestra dell'Audio Unit: l'host chiede la vista a questa classe (kAudioUnitProperty_CocoaUI).
// Copyright (C) 2026 Feliciano Chiriaco - AGPL-3.0-only
#import <AudioToolbox/AudioToolbox.h>
#import <AudioUnit/AUCocoaUIView.h>
#import <Cocoa/Cocoa.h>

#include "../ui/WebEditor.h"
#include "HomerAU.h"

@interface FCPHomerAUViewFactory : NSObject <AUCocoaUIBase>
@end

@implementation FCPHomerAUViewFactory
- (unsigned)interfaceVersion { return 0; }
- (NSString*)description { return @"FCP HOMER"; }
- (NSView*)uiViewForAudioUnit:(AudioUnit)au withSize:(NSSize)size {
    void* core = nullptr;
    UInt32 sz = sizeof core;
    if (AudioUnitGetProperty(au, kHomerAUPropertyCore, kAudioUnitScope_Global, 0, &core, &sz) || !core) return nil;
    // il rack si scala da solo; sotto la misura predefinita le scritte diventano troppo piccole
    double w = size.width >= kHomerEditorWidth ? size.width : kHomerEditorWidth;
    double h = size.height >= kHomerEditorHeight ? size.height : kHomerEditorHeight;
    void* v = homerCreateEditor((homer::HomerCore*)core, homerUiDir(), w, h);
    return (__bridge_transfer NSView*)v;
}
@end
