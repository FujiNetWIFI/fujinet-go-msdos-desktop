/* The ISA card in a PCjr: its ROM keeps its RAM block (the timer's and the
   disk's vectors point there) on the card. That is out of 96K-128K, the screen
   of the 16-colour modes, so the PC runs on after a program clears it, and DOS
   keeps its 112K. CI has no PCjr BIOS: set MSDOS_TEST_ROMS to a folder with
   machines/ibmpcjr/bios.rom (an 86Box ROM set), else SKIP (77). */
#include "test_util.h"
#include "msdosdebug.h"

#define SCREEN      0x18000u
#define SCREEN_SIZE 0x8000u

static uint32_t bios_ticks(msdosdebug *d)
{
    uint8_t b[4] = {0};
    msdosdebug_read(d, 0x46C, b, 4);
    return b[0] | b[1] << 8 | b[2] << 16 | (uint32_t)b[3] << 24;
}

/* The segment an interrupt vector points at, as an address. */
static uint32_t vector_seg(msdosdebug *d, int n)
{
    uint8_t v[4] = {0};
    msdosdebug_read(d, (uint32_t)n * 4, v, 4);
    return (uint32_t)(v[2] | v[3] << 8) << 4;
}

static uint32_t vector_addr(msdosdebug *d, int n)
{
    uint8_t v[4] = {0};
    msdosdebug_read(d, (uint32_t)n * 4, v, 4);
    return ((uint32_t)(v[2] | v[3] << 8) << 4) + (uint32_t)(v[0] | v[1] << 8);
}

/* INT F5h goes in last, as the ROM starts the disk. */
static int wait_card(msdosdebug *d, int ms)
{
    for (int t = 0; t < ms; t += 100) {
        uint8_t name[7] = {0};
        msdosdebug_read(d, vector_seg(d, 0xF5) + 0x0B, name, 7);
        if (!memcmp(name, "FUJIROM", 7))
            return 1;
        test_sleep_ms(100);
    }
    return 0;
}

/* CONFIG, which AUTOEXEC runs; no FujiNet answers it here. Until then
   COMMAND.COM runs at the top of DOS's memory, inside the 16-colour screen,
   with INT 24h there, card or not. */
static int wait_config(msdossession *s, int ms)
{
    char text[8192];
    for (int t = 0; t < ms; t += 100) {
        if (msdossession_copy_screen_text(s, text, sizeof text) > 0
            && strstr(text, "COULD NOT READ SLOTS"))
            return 1;
        test_sleep_ms(100);
    }
    return 0;
}

static void check_screen_free(const char *rom, int ram_kb)
{
    static const uint8_t clear[SCREEN_SIZE];
    char msg[1024], tag[32];
    msdossession *s;
    msdosdebug *d;
    uint32_t before, now;
    uint8_t dos_kb[2] = {0};
    snprintf(tag, sizeof tag, "pcjrcard%d", ram_kb);
    s = test_session_iface(tag, 0, 0, "isa");
    CHECK(s, "new");
    CHECK(msdossession_rom_import(s, rom, msg, sizeof msg) == 0, "import: %s", msg);
    test_set_pref(s, "machine", MSDOS_M_PCJR);
    test_set_pref(s, "ram", ram_kb);
    test_start(s, 0);
    d = msdossession_debugger(s);
    msdossession_set_warp(s, 1);
    CHECK(wait_card(d, 120000), "%dK: the card's ROM never set INT F5h", ram_kb);
    CHECK(wait_config(s, 60000), "%dK: CONFIG never came up", ram_kb);
    test_sleep_ms(500);

    for (int n = 0; n <= 0xF5; n = n == 0x7F ? 0xF5 : n + 1) {
        const uint32_t at = vector_addr(d, n);
        CHECK(at < SCREEN || at >= SCREEN + SCREEN_SIZE,
              "%dK: INT %02Xh is at %05Xh, in the 16-colour screen", ram_kb, n, at);
    }

    CHECK(msdosdebug_write(d, SCREEN, clear, SCREEN_SIZE) == (int)SCREEN_SIZE, "clear the screen");
    msdosdebug_read(d, 0x413, dos_kb, 2);
    CHECK((dos_kb[0] | dos_kb[1] << 8) == 112, "%dK: the card leaves DOS %dK, not 112K", ram_kb,
          dos_kb[0] | dos_kb[1] << 8);
    before = now = bios_ticks(d);
    for (int t = 0; t < 10000 && now - before < 18; t += 100) {
        test_sleep_ms(100);
        now = bios_ticks(d);
    }
    CHECK(now - before >= 18, "%dK: the PC's clock stopped after the screen was cleared", ram_kb);
    msdossession_stop(s);
    msdossession_free(s);
}

int main(int argc, char **argv)
{
    const char *roms = getenv("MSDOS_TEST_ROMS");
    char rom[800];
    FILE *f;
    if (!roms || !*roms) {
        puts("pcjr_card: MSDOS_TEST_ROMS is not set; skipped");
        return 77;
    }
    snprintf(rom, sizeof rom, "%s/machines/ibmpcjr/bios.rom", roms);
    if (!(f = fopen(rom, "rb"))) {
        printf("pcjr_card: no %s; skipped\n", rom);
        return 77;
    }
    fclose(f);
    check_screen_free(rom, argc > 1 ? atoi(argv[1]) : 128);
    puts("pcjr_card: ok");
    return 0;
}
