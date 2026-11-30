/* FujiNet on the ISA card: the default for every machine, kept per machine
   with the card's jumpers; the COM settings grey out and the card's come
   in; addresses a PCjr or an XT disk controller can't have are not offered;
   86box.cfg fits the card (one [Other peripherals] beside the 5150's RAM
   card) and no serial FujiNet; CONFIG.SYS loads no driver. No PC runs. */
#include "test_util.h"

int cfg86_write(struct msdossession *s, const char *path);
void prefs_reset_signature(struct msdossession *s, char *out, int outsz);

static char *read_all(const char *path, int *n)
{
    FILE *f = fopen(path, "rb");
    char *buf;
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    *n = (int)ftell(f);
    fseek(f, 0, SEEK_SET);
    buf = malloc((size_t)*n + 1);
    if (fread(buf, 1, (size_t)*n, f) != (size_t)*n) *n = 0;
    buf[*n] = 0;
    fclose(f);
    return buf;
}

/* 86box.cfg is written in text mode: CRLF on Windows. Read it the same way. */
static char *read_text(const char *path)
{
    FILE *f = fopen(path, "r");
    char *buf = malloc(65536);
    size_t n;
    if (!f) { free(buf); return NULL; }
    n = fread(buf, 1, 65535, f);
    buf[n] = 0;
    fclose(f);
    return buf;
}

static int count(const char *hay, const char *needle)
{
    int k = 0;
    for (const char *p = hay; (p = strstr(p, needle)) != NULL; p++)
        k++;
    return k;
}

static int choice_named(msdossession *s, const char *key, const char *label)
{
    int i = msdossession_pref_find(key), c;
    const char *l;
    for (c = 0; (l = msdossession_pref_choice(s, i, c)) != NULL; c++)
        if (!strncmp(l, label, strlen(label)))
            return c;
    CHECK(0, "%s has no choice %s", key, label);
    return -1;
}

static int offered(msdossession *s, const char *key, const char *label)
{
    return msdossession_pref_choice_enabled(s, msdossession_pref_find(key),
                                            choice_named(s, key, label));
}

static int enabled(msdossession *s, const char *key)
{
    return msdossession_pref_enabled(s, msdossession_pref_find(key));
}

static char *cfg_text(msdossession *s, const char *dir)
{
    char path[700];
    snprintf(path, sizeof path, "%s/86box.cfg", dir);
    CHECK(cfg86_write(s, path) == 0, "cfg86_write: %s", msdossession_last_error(s));
    return read_text(path);
}

static char *config_sys(msdossession *s)
{
    msdos_floppy_info fi;
    int n = 0;
    char *img;
    CHECK(msdossession_floppy_info(s, 0, &fi) == 0 && fi.boot_disk, "A: has the boot disk");
    img = read_all(fi.path, &n);
    CHECK(img && n > 0, "read %s", fi.path);
    for (int i = 0; i < n; i++)     /* the image as text: NULs end nothing */
        if (!img[i]) img[i] = ' ';
    return img;
}

int main(void)
{
    char dir[600], key[128], sig[2][1024], where[64];
    msdossession *s = test_session_iface("fnisa", 0, 0, NULL);
    char *t;
    int m;
    CHECK(s, "new");
    test_tmpdir(dir, sizeof dir, "fnisa-cfg");

    /* the card, at the jumpers' defaults, on every machine */
    for (m = 0; m < MSDOS_M_COUNT; m++) {
        test_set_pref(s, "machine", m);
        CHECK(msdossession_fujinet_isa(s), "%s: not on the card", msdos_machine_name(m));
        CHECK(!enabled(s, "fujinet_com") && !enabled(s, "fujinet_bps"),
              "%s: COM settings not greyed", msdos_machine_name(m));
        CHECK(enabled(s, "fujinet_isa_io") && enabled(s, "fujinet_isa_rom"),
              "%s: card settings greyed", msdos_machine_name(m));
        CHECK(enabled(s, "fujinet_isa_fd4") == (m != MSDOS_M_PCJR), "%s: FD4",
              msdos_machine_name(m));
        msdossession_fujinet_where(s, where, sizeof where);
        CHECK(!strcmp(where, "the ISA card (2C0h, ROM CC000h)"), "%s: %s", msdos_machine_name(m),
              where);
    }

    /* the XT: per machine keys; its card at 300h, C8000h, FD4 */
    test_set_pref(s, "machine", MSDOS_M_5160);
    CHECK(msdossession_pref_key(s, msdossession_pref_find("fujinet_isa_io"), key, sizeof key) == 0
          && !strcmp(key, "fujinet_isa_io.ibmxt86"), "key %s", key);
    prefs_reset_signature(s, sig[0], sizeof sig[0]);
    test_set_pref(s, "fujinet_isa_io", choice_named(s, "fujinet_isa_io", "300h"));
    prefs_reset_signature(s, sig[1], sizeof sig[1]);
    CHECK(strcmp(sig[0], sig[1]) != 0, "I/O address not in the reset signature");
    test_set_pref(s, "fujinet_isa_rom", choice_named(s, "fujinet_isa_rom", "C8000h"));
    prefs_reset_signature(s, sig[0], sizeof sig[0]);
    CHECK(strcmp(sig[0], sig[1]) != 0, "ROM address not in the reset signature");
    test_set_pref(s, "fujinet_isa_fd4", 1);
    prefs_reset_signature(s, sig[1], sizeof sig[1]);
    CHECK(strcmp(sig[0], sig[1]) != 0, "FD4 not in the reset signature");
    msdossession_fujinet_where(s, where, sizeof where);
    CHECK(!strcmp(where, "the ISA card (300h, ROM C8000h)"), "XT: %s", where);

    t = cfg_text(s, dir);
    CHECK(count(t, "[Other peripherals]") == 1 && strstr(t, "isarom0_type = fujinet_isa\n"),
          "no card:\n%s", t);
    CHECK(strstr(t, "[FujiNet ISA #1]\nbase = 0300\nbios_addr = C8000\nfd4 = 1\nrom_file = "),
          "card section:\n%s", t);
    CHECK(strstr(t, "fujiisa.rom\nhost = 127.0.0.1\nport = 11516\n"), "card link:\n%s", t);
    CHECK(!strstr(t, "= fujinet\n") && !strstr(t, "[FujiNet (BoIP)"), "serial FujiNet:\n%s", t);
    {
        const char *rf = strstr(t, "rom_file = ") + 11;
        char rom[700];
        int n = 0;
        char *bytes;
        snprintf(rom, sizeof rom, "%.*s", (int)(strchr(rf, '\n') - rf), rf);
        bytes = read_all(rom, &n);
        CHECK(bytes && n == 8192 && (unsigned char)bytes[0] == 0x55
              && (unsigned char)bytes[1] == 0xAA, "ROM %s: %d bytes", rom, n);
        free(bytes);
    }
    free(t);

    /* the boot floppy loads no driver: the ROM is FUJINET.SYS and FUJIPRN.SYS */
    t = config_sys(s);
    CHECK(!strstr(t, "DEVICE=FUJINET.SYS") && !strstr(t, "DEVICE=FUJIPRN.SYS")
          && strstr(t, "LASTDRIVE=Z\r\nFILES=20\r\n"), "CONFIG.SYS with a driver");
    free(t);

    /* with a hard disk the ROM has no unit for a slot: FUJINET.SYS loads (over the ROM) */
    {
        char msg[256];
        CHECK(msdossession_hd_attach(s, 0, "/nonexistent/c.img", msg, sizeof msg) == 0, "%s", msg);
    }
    t = config_sys(s);
    CHECK(strstr(t, "DEVICE=FUJINET.SYS\r\nLASTDRIVE=Z\r\nFILES=20\r\n")
          && !strstr(t, "DEVICE=FUJIPRN.SYS") && !strstr(t, "FUJI_PORT=2"),
          "CONFIG.SYS with a hard disk");
    free(t);
    msdossession_hd_detach(s, 0);

    /* an XT disk controller has its ROM at C8000h; the XT-IDE also 300h and
       D0000h. With no disk, the XT has no controller. */
    CHECK(offered(s, "fujinet_isa_rom", "C8000h") && offered(s, "fujinet_isa_io", "300h"),
          "XT without a disk");
    {
        char msg[256];
        CHECK(msdossession_hd_attach(s, 0, "/nonexistent/c.img", msg, sizeof msg) == 0, "%s", msg);
    }
    test_set_pref(s, "hdc", choice_named(s, "hdc", "IBM Fixed Disk"));
    CHECK(!offered(s, "fujinet_isa_rom", "C8000h") && offered(s, "fujinet_isa_rom", "CC000h"),
          "C8000h beside the Xebec");
    test_set_pref(s, "hdc", choice_named(s, "hdc", "XT-IDE"));
    CHECK(offered(s, "fujinet_isa_rom", "C8000h") && !offered(s, "fujinet_isa_rom", "D0000h")
          && !offered(s, "fujinet_isa_io", "300h") && offered(s, "fujinet_isa_io", "2C0h"),
          "the XT-IDE's ports and ROM");
    test_set_pref(s, "hdc", choice_named(s, "hdc", "None"));
    msdossession_hd_detach(s, 0);

    /* the 5150 past 256K: the RAM card and the card under one header */
    test_set_pref(s, "machine", MSDOS_M_5150);
    test_set_pref(s, "ram", 640);
    t = cfg_text(s, dir);
    CHECK(count(t, "[Other peripherals]") == 1 && strstr(t, "isamem0_type = genericxt\n")
          && strstr(t, "isarom0_type = fujinet_isa\n"), "5150:\n%s", t);
    CHECK(strstr(t, "[FujiNet ISA #1]\nbase = 02C0\nbios_addr = CC000\nfd4 = 0\n"),
          "the 5150 has the XT's card:\n%s", t);
    free(t);

    /* the PCjr's side bus only reaches C0000h-CFFFFh */
    test_set_pref(s, "machine", MSDOS_M_PCJR);
    CHECK(offered(s, "fujinet_isa_rom", "CC000h") && offered(s, "fujinet_isa_rom", "C8000h")
          && !offered(s, "fujinet_isa_rom", "D0000h") && !offered(s, "fujinet_isa_rom", "D8000h"),
          "PCjr ROM addresses");
    t = cfg_text(s, dir);
    CHECK(strstr(t, "isarom0_type = fujinet_isa\n") && !strstr(t, "serial1_device"),
          "PCjr:\n%s", t);
    free(t);

    /* a serial mouse takes COM1 when FujiNet has no COM port */
    test_set_pref(s, "machine", MSDOS_M_286);
    test_set_pref(s, "mouse", choice_named(s, "mouse", "Microsoft serial"));
    t = cfg_text(s, dir);
    CHECK(strstr(t, "[Microsoft Serial Mouse]\nport = 0\n"), "mouse:\n%s", t);
    free(t);

    /* serial: the COM device as before, no card, the drivers back */
    test_set_pref(s, "fujinet_iface", choice_named(s, "fujinet_iface", "Serial port"));
    CHECK(!msdossession_fujinet_isa(s) && enabled(s, "fujinet_com") && enabled(s, "fujinet_bps")
          && !enabled(s, "fujinet_isa_io") && !enabled(s, "fujinet_isa_rom")
          && !enabled(s, "fujinet_isa_fd4"), "serial greying");
    msdossession_fujinet_where(s, where, sizeof where);
    CHECK(!strcmp(where, "COM2"), "serial: %s", where);
    t = cfg_text(s, dir);
    CHECK(strstr(t, "serial2_device = fujinet\n") && strstr(t, "[FujiNet (BoIP) #2]")
          && !strstr(t, "fujinet_isa") && !strstr(t, "[Other peripherals]"),
          "serial cfg:\n%s", t);
    free(t);
    t = config_sys(s);
    CHECK(strstr(t, "DEVICE=FUJINET.SYS FUJI_PORT=2 FUJI_BPS=115200\r\nDEVICE=FUJIPRN.SYS\r\n"),
          "serial CONFIG.SYS");
    free(t);
    test_set_pref(s, "machine", MSDOS_M_5160);
    CHECK(msdossession_fujinet_isa(s), "the 286's serial reached the XT");

    msdossession_free(s);
    puts("fujinet_isa: ok");
    return 0;
}
