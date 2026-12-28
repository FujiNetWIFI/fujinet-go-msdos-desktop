/*
 * MSDOSSettingsWindow -- the Settings window: Machine, Display, Sound, Storage,
 * Ports, FujiNet and ROMs. A toolbar picks the pane, and the window is as tall as it.
 * SettingsWindow.m says when each setting applies; the panes are made from
 * msdossession_pref's table.
 *
 * Copyright (C) 2026 Thomas Cherryhomes
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once

#import "settings/SettingsTable.h"

#include "msdossession.h"

@interface MSDOSSettingsWindow : FujiSettingsTable
- (instancetype)initWithSession:(msdossession *)session;

/* The machine changed: the Controllers window's keyboard follows. */
@property (nonatomic, copy) void (^onMachine)(void);
/* ROMs were imported; message is what came of it. */
@property (nonatomic, copy) void (^onImported)(NSString *message);
@end
