/*
 * MSDOSSettingsWindow -- see SettingsWindow.h.
 *
 * The panes come from msdossession_pref's table, as in the other frontends, and
 * a ROMs pane with every ROM is the last. Each machine keeps its own settings,
 * so every row follows the machine. The picture and the volume apply at once;
 * the rest is applied together when the window closes, by one reset, or by a
 * FujiNet restart.
 *
 * Copyright (C) 2026 Thomas Cherryhomes
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#import "SettingsWindow.h"

#import "help/HelpWindow.h"

#include <stdio.h>

/* ---- the table ----------------------------------------------------------- */

static FujiPref rowPref(int i)
{
    static const FujiPrefType types[] = {
        [MSDOS_PREF_BOOL] = FujiPrefBool, [MSDOS_PREF_CHOICE] = FujiPrefChoice,
        [MSDOS_PREF_INT] = FujiPrefInt, [MSDOS_PREF_FILE] = FujiPrefFile,
        [MSDOS_PREF_TEXT] = FujiPrefText,
    };
    const msdos_pref *p = msdossession_pref(i);
    return (FujiPref){ p->key, p->page, p->group, p->label, p->help, types[p->type], p->applies };
}

static int rowEnabled(void *session, int i) { return msdossession_pref_enabled(session, i); }
static const char *rowChoice(void *session, int i, int c) { return msdossession_pref_choice(session, i, c); }
static int rowChoiceEnabled(void *session, int i, int c) { return msdossession_pref_choice_enabled(session, i, c); }
static int rowGetChoice(void *session, int i) { return msdossession_pref_get_choice(session, i); }
static void rowSetChoice(void *session, int i, int c) { msdossession_pref_set_choice(session, i, c); }
static int rowGetInt(void *session, int i) { return msdossession_pref_get_int(session, i); }
static void rowSetInt(void *session, int i, int value) { msdossession_pref_set_int(session, i, value); }

static void rowRange(void *session, int i, int *min, int *max, int *step)
{
    msdossession_pref_int_range(session, i, min, max, step);
}

static void rowGetText(void *session, int i, char *text, int size)
{
    msdossession_pref_get_text(session, i, text, size);
}

static int rowSetText(void *session, int i, const char *text, char *why, int size)
{
    if (!msdossession_pref_text_valid(i, text)) {
        snprintf(why, (size_t)size, "That is not a host and port. Example: 192.168.1.20:11516");
        return -1;
    }
    msdossession_pref_set_text(session, i, text);
    return 0;
}

static const char *rowPlaceholder(int i) { (void)i; return "127.0.0.1:11516"; }
static int rowApply(void *session) { return msdossession_apply_settings(session); }
static void rowFlush(void *session) { msdossession_settings_flush(session); }

static const FujiSettingsRows rows = {
    msdossession_pref_count, rowPref, rowEnabled, rowChoice, rowChoiceEnabled, rowGetChoice, rowSetChoice,
    rowGetInt, rowSetInt, rowRange, rowGetText, rowSetText, rowPlaceholder, rowApply, rowFlush,
};

FUJI_SETTINGS_STORE(store, msdossession);
FUJI_SETTINGS_ROMS(roms, msdossession);

@implementation MSDOSSettingsWindow {
    msdossession *_session;
}

+ (NSArray<NSString *> *)paneNames
{
    return [FujiSettingsPages(&rows) arrayByAddingObject:@"ROMs"];
}

- (instancetype)initWithSession:(msdossession *)session
{
    self = [super initWithSession:session store:&store pads:NULL rows:&rows];
    if (!self) return nil;
    _session = session;
    __weak MSDOSSettingsWindow *weakSelf = self;
    self.onImport = ^(BOOL folder) { [weakSelf importRoms:folder]; };
    return self;
}

- (NSButton *)helpButton { return MSDOSHelpButton(nil); }
- (void)setHelpContext:(NSString *)context { MSDOSSetHelpContext(self.window, context); }

- (void)changed:(NSString *)key applies:(int)applies
{
    [super changed:key applies:applies];
    if ([key isEqual:@"machine"] && _onMachine) _onMachine();
}

- (void)endPane:(NSString *)name into:(FujiSettingsForm *)form
{
    if ([name isEqual:@"Machine"]) {
        [form beginGroup];
        [form addNote:@"The machine applies when this window closes: the PC resets once."];
    } else if ([name isEqual:@"ROMs"]) {
        [form addNote:@"The machines' BIOS chips and the cards' ROMs are not part of the app. Import them "
                      @"from files, a zip or a folder (an 86Box ROM set works); they are recognised by "
                      @"their checksums."];
        [form addLabel:nil control:[NSButton buttonWithTitle:@"Get the 86Box ROM Set" target:self
                                                      action:@selector(openRomSet:)]];
        [self addRoms:&roms path:msdossession_roms_path(_session) into:form];
    }
}

- (void)openRomSet:(id)sender
{
    (void)sender;
    [NSWorkspace.sharedWorkspace openURL:[NSURL URLWithString:@MSDOSSESSION_ROMS_URL]];
}

- (void)importRoms:(BOOL)folder
{
    NSOpenPanel *panel = [NSOpenPanel openPanel];
    panel.message = folder ? @"Import BIOS from a Folder (an 86Box ROM set works)"
                           : @"Import BIOS: an image or a zip";
    panel.canChooseDirectories = folder;
    panel.canChooseFiles = !folder;
    [panel beginSheetModalForWindow:self.window completionHandler:^(NSModalResponse response) {
        if (response != NSModalResponseOK || !panel.URL) return;
        char text[2048] = "";
        msdossession_rom_import(self->_session, panel.URL.fileSystemRepresentation, text, (int)sizeof text);
        if (self->_onImported) self->_onImported([NSString stringWithUTF8String:text] ?: @"");
        [self refreshRoms];
        [self refreshRows];
    }];
}
@end
