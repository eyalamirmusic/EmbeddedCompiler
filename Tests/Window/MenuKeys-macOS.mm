#import <AppKit/AppKit.h>

#include "MenuKeys.h"

namespace MenuKeys
{
namespace
{
NSMenuItem* findItem(NSMenu* menu, NSString* key)
{
    for (NSMenuItem* item in menu.itemArray)
    {
        if ([item.keyEquivalent isEqualToString:key])
            return item;

        if (auto* found = findItem(item.submenu, key))
            return found;
    }

    return nil;
}
} // namespace

bool press(const std::string& key, bool shift)
{
    auto* characters = @(key.c_str());
    auto modifiers = NSEventModifierFlags {NSEventModifierFlagCommand};

    if (shift)
        modifiers |= NSEventModifierFlagShift;

    auto* event = [NSEvent keyEventWithType:NSEventTypeKeyDown
                                   location:NSZeroPoint
                              modifierFlags:modifiers
                                  timestamp:0
                               windowNumber:0
                                    context:nil
                                 characters:characters
                charactersIgnoringModifiers:characters
                                  isARepeat:NO
                                    keyCode:0];

    return [NSApp.mainMenu performKeyEquivalent:event];
}

bool sendAction(const std::string& key, eacp::Graphics::Window& window)
{
    auto* item = findItem(NSApp.mainMenu, @(key.c_str()));

    if (item == nil)
        return false;

    return [NSApp sendAction:item.action to:(id) window.getHandle() from:item];
}
} // namespace MenuKeys
