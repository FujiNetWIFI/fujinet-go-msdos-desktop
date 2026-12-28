/*
 * settings_test: every pane of the Settings window is laid out cleanly; what applies
 * at once does; the rest waits and is applied once when the window closes; an
 * address that is not one is not saved; and the controls still work when the
 * window is opened again.
 *
 * Copyright (C) 2026 Thomas Cherryhomes
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#import "SettingsWindow.h"
#import "settings/SettingsChecks.h"

#include <string.h>

static void test(BOOL window, NSString *config, NSString *data, NSString *folder)
{
    msdossession_paths paths;
    memset(&paths, 0, sizeof paths);
    paths.config_dir = config.fileSystemRepresentation;
    paths.data_dir = data.fileSystemRepresentation;
    paths.fujinet_lib = "";
    msdossession *session = msdossession_new(&paths);
    check(session != NULL, @"a session");
    if (!session) return;

    __block int closes = 0, lives = 0;
    MSDOSSettingsWindow *settings = [[MSDOSSettingsWindow alloc] initWithSession:session];
    settings.onLive = ^{ lives++; };
    settings.onClosed = ^(int applied) { (void)applied; closes++; };
    __block int machines = 0;
    settings.onMachine = ^{ machines++; };

    checkPanes(settings, window, folder, @"msdos");
    if (window) {
        [settings.window close];
        check(closes == 1 && settings.pending == 0, @"closed, with nothing to apply");

        [settings showPane:@"Display"];
        const int smooth = msdossession_pref_find("smooth");
        const int was = msdossession_pref_get_int(session, smooth);
        check(toggle(settings.pane, @"Smooth scaling") && lives == 1 &&
              msdossession_pref_get_int(session, smooth) == !was, @"the smoothing applies at once");
        check(settings.pending == 0, @"nothing waits for what applies at once");
        [settings showPane:@"Machine"];
        const int machine = msdossession_pref_find("machine");
        const int next = msdossession_pref_get_choice(session, machine) == 0 ? 1 : 0;
        msdossession_pref_set_choice(session, machine, next);
        [settings changed:@"machine" applies:MSDOS_APPLY_RESET];
        check(machines == 1 && settings.pending == MSDOS_APPLY_RESET, @"the machine waits");
        [settings.window close];
        check(closes == 2 && settings.pending == 0, @"closing applies what waited");

        [settings showPane:@"FujiNet"];
        check(toggle(settings.pane, @"Use external FujiNet") &&
              msdossession_get_int(session, "fujinet_external", 0) == 1, @"the external FujiNet is stored");
        check(enterText(settings.pane, @"nonsense:") && strcmp(msdossession_get_str(session, "fujinet_external_addr", ""),
                                                         "") == 0, @"an address that is not one is not saved");
        check(![settings mayClose], @"and keeps the window open");
        [settings.window endSheet:settings.window.attachedSheet];
        check(enterText(settings.pane, @"127.0.0.1:4000") &&
              strcmp(msdossession_get_str(session, "fujinet_external_addr", ""), "127.0.0.1:4000") == 0 &&
              [settings mayClose], @"a good one is saved");

        [settings.window close];
        check(closes == 3, @"closed again");
    }
    msdossession_free(session);
}

int main(int argc, const char *argv[])
{
    return settingsTestMain(argc, argv, test);
}
