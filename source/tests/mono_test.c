/* SPDX-License-Identifier: GPL-3.0-only */
/* MONO measured (tests/run_mono_test.sh): the master's lows made mono below a corner (80, 120 or 160 Hz, MIX, master,
 * PRESETS). What is the same on both sides is not touched; what differs between them goes, low down, and stays,
 * high up. 0, the default and what every project of 0.3 holds, changes nothing. */
#define main kawa_host_main
#include "../firmware/src/kawa.c"
#undef main
#include <math.h>

#define MONO_OF ((&prj.grv.on)[1])              /* the byte after the groove's on: 0.3's padding */
#define NF 44096u
#define FROM 22048u
static int32_t ol[NF], or_[NF];
static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL  " __VA_ARGS__); printf("\n"); fails++; } } while (0)

static void master(double hz, double a, double sign, uint32_t mono, uint32_t on_at)
{
    int32_t L[CHUNK], R[CHUNK], E[CHUNK], V[CHUNK];
    uint32_t i, k;
    MONO_OF = 0;
    for (k = 0; k < 600u; k++) {                /* the echo, the reverb and the last tone: gone */
        for (i = 0; i < CHUNK; i++) L[i] = R[i] = E[i] = V[i] = 0;
        fx_master(L, R, E, V);
    }
    for (i = 0; i < NF; i += CHUNK) {
        MONO_OF = (uint8_t)(i >= on_at ? mono : 0u);
        for (k = 0; k < CHUNK; k++) {
            double x = a * sin(2 * M_PI * hz * (i + k) / 44100.0);
            L[k] = (int32_t)lrint(x); R[k] = (int32_t)lrint(sign * x); E[k] = V[k] = 0;
        }
        fx_master(L, R, E, V);
        for (k = 0; k < CHUNK; k++) { ol[i + k] = L[k]; or_[i + k] = R[k]; }
    }
}

static double rms(int sidepart)                 /* the side (L - R) or the mid (L + R) of what came out, settled */
{
    double s = 0;
    uint32_t i;
    for (i = FROM; i < NF; i++) { double v = sidepart ? ol[i] - or_[i] : ol[i] + or_[i]; s += v * v; }
    return sqrt(s / (NF - FROM));
}
static double db(double a, double b) { return 20 * log10((a + 1e-9) / (b + 1e-9)); }

int main(void)
{
    static const double CORNER[4] = {0, 80, 120, 160};
    uint32_t m, i;
    double ref;
    FILE *f;
    app_init();
    prj_new();
    for (m = 1; m <= 3u; m++) {
        double c = CORNER[m], lo, hi;
        master(c / 2, 8000, -1, 0, 0); ref = rms(1);
        master(c / 2, 8000, -1, m, 0); lo = db(rms(1), ref);
        master(c * 8, 8000, -1, 0, 0); ref = rms(1);
        master(c * 8, 8000, -1, m, 0); hi = db(rms(1), ref);
        printf("MONO %3.0f Hz: what differs at %3.0f Hz %6.1f dB, at %4.0f Hz %+5.2f dB\n", c, c / 2, lo, c * 8, hi);
        CHECK(lo <= -18.0, "1. MONO %.0f: the side at %.0f Hz only %.1f dB down (want -18 or lower)", c, c / 2, lo);
        CHECK(fabs(hi) <= 0.5, "2. MONO %.0f: the side at %.0f Hz moved %+.2f dB (want 0.5 or less)", c, c * 8, hi);
        master(c / 2, 8000, 1, 0, 0); ref = rms(0);
        master(c / 2, 8000, 1, m, 0);
        CHECK(fabs(db(rms(0), ref)) <= 0.05 && rms(1) < 2.0, "3. MONO %.0f: a centred bass changed (%+.3f dB, side %.1f)", c, db(rms(0), ref), rms(1));
    }
    {                                           /* 4. off: not one sample changed */
        static int32_t al[NF], ar[NF];
        master(55, 8000, -.5, 0, 0);
        memcpy(al, ol, sizeof al); memcpy(ar, or_, sizeof ar);
        MONO_OF = 0;
        master(55, 8000, -.5, 0, 0);
        CHECK(!memcmp(al, ol, sizeof al) && !memcmp(ar, or_, sizeof ar), "4. MONO off is not bit-identical");
    }
    {                                           /* 5. turned on while it plays: no click */
        double steady = 0, jump = 0;
        master(55, 12000, -1, 0, 0);
        for (i = FROM; i < NF; i++) steady = fmax(steady, fabs((double)(ol[i] - ol[i - 1])));
        master(55, 12000, -1, 2, 11200);
        for (i = 8000; i < NF; i++) jump = fmax(jump, fabs((double)(ol[i] - ol[i - 1])));
        CHECK(jump <= steady * 1.3 + 30, "5. switched on: a step of %.0f (the wave's own %.0f): a click", jump, steady);
    }
    memset(host_flash[1], 0xFF, SLOT_SIZE);
    f = fopen("tests/fixtures/volt-0.3.baile", "rb");
    CHECK(f != NULL, "6. no tests/fixtures/volt-0.3.baile");
    if (f) {
        size_t n = fread(host_flash[1], 1, SLOT_SIZE, f);
        fclose(f);
        CHECK(n == sizeof prj && prj_load(1) == 0 && MONO_OF == 0u, "6. 0.3's project: loaded with MONO %u", MONO_OF);
        MONO_OF = 3;
        CHECK(prj_save(2) == 0, "7. no save");
        MONO_OF = 0;
        CHECK(prj_load(2) == 0 && MONO_OF == 3u, "7. MONO did not come back from its slot (%u)", MONO_OF);
        MONO_OF = 9;
        prj_sanitize();
        CHECK(MONO_OF == 0u, "8. a damaged MONO is let through (%u)", MONO_OF);
    }
    prj_new();                                  /* 9. the panel: MIX, the master, PRESETS */
    set_page(PG_MIX);
    cur_trk = MASTER;
    host_enc[ENC_PRESETS] += 2;
    for (i = 0; i < 8u; i++) ui_input();
    CHECK(MONO_OF == 2u, "9. PRESETS on the master of MIX: MONO %u (want 2, 120 Hz)", MONO_OF);
    printf(fails ? "mono_test: %d failed\n" : "mono_test: passed\n", fails);
    return fails != 0;
}
