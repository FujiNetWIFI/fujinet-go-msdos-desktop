/*
 * The FujiNet ISA card's option ROM: FujiNet's own (fujinet-msdos, GPL-3.0),
 * embedded, and written to <data>/86box/roms/network/fujinet/fujiisa.rom
 * for the card, which takes it by that absolute path. The card patches its
 * copy at power-on (ports, flags, checksum), as the real card does.
 *
 * Copyright (C) 2026 Thomas Cherryhomes
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "session_internal.h"

extern const unsigned char msdos_fujiisa_rom[];
extern const unsigned msdos_fujiisa_rom_size;

static int
same_as_embedded(const char *path)
{
    FILE *f = fopen(path, "rb");
    unsigned char buf[16384];
    size_t n;
    int same;
    if (!f)
        return 0;
    n = fread(buf, 1, sizeof buf, f);
    same = n == msdos_fujiisa_rom_size && fgetc(f) == EOF
        && memcmp(buf, msdos_fujiisa_rom, n) == 0;
    fclose(f);
    return same;
}

int
fujiisa_rom_path(struct msdossession *s, char *out, int outsz)
{
    char dir[MSDOS_PATH_MAX + 32], path[MSDOS_PATH_MAX + 48];
    FILE *f;
    snprintf(dir, sizeof dir, "%s/roms/network/fujinet", s->vm_dir);
    snprintf(path, sizeof path, "%s/fujiisa.rom", dir);
    if (!same_as_embedded(path)) {
        if (paths_mkdir_p(dir) != 0 || !(f = fopen(path, "wb"))) {
            session_set_error(s, "cannot write the FujiNet ISA ROM %s", path);
            return -1;
        }
        if (fwrite(msdos_fujiisa_rom, 1, msdos_fujiisa_rom_size, f) != msdos_fujiisa_rom_size
            || fclose(f) != 0) {
            remove(path);
            session_set_error(s, "cannot write the FujiNet ISA ROM %s", path);
            return -1;
        }
    }
    snprintf(out, (size_t) outsz, "%s", path);
    return 0;
}
