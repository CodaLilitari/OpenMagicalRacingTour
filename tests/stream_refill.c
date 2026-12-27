/* Test the native Audio64 adapter with a synthetic ring, real voice clock and
 * virtual interrupts. No disc, translated game code or audio device required. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../native/mrt_sound.c"

static uint8_t memory[0x1000000];
static uint8_t audio[KR_SOUND_MEMORY];
uint8_t *kr_ram = memory;
uint8_t kr_ram_pages[4096];
uint64_t kr_cycles;
unsigned kr_safe_point_held;
static kr_ctx cpu;
static unsigned callbacks, last_channel;
#define CHECK(expr) do { if (!(expr)) { fprintf(stderr, "Line %d: %s\n", __LINE__, #expr); exit(1); } } while (0)

void kr_sound_ram_written(uint32_t offset, size_t bytes) { (void)offset; (void)bytes; }
void kr_state_block(const char *name, void *data, size_t size, unsigned flags) {
    (void)name; (void)data; (void)size; (void)flags;
}
uint32_t kr_read32_slow(kr_ctx *c, uint32_t a) { (void)c; (void)a; exit(2); }
void kr_write32_slow(kr_ctx *c, uint32_t a, uint32_t v) { (void)c; (void)a; (void)v; exit(2); }

#define HANDLER 0x8C002000u
#define REQUEST 0x8C003000u

static void command(unsigned tag, unsigned channel, uint32_t a, uint32_t b, uint32_t d) {
    kr_write32(&cpu, REQUEST, tag | (channel << 16));
    kr_write32(&cpu, REQUEST + 4, a);
    kr_write32(&cpu, REQUEST + 8, b);
    kr_write32(&cpu, REQUEST + 12, d);
    cpu.r[4] = REQUEST;
    mrt_sound_send_command(&cpu);
    CHECK(cpu.r[0] == 1);
}

void kr_call(kr_ctx *c, uint32_t target) {
    if (target == CALL_ON_EVENT) {
        c->r[0] = 1;
    } else if (target == HANDLER) {
        last_channel = c->r[4];
        callbacks++;
        /* After refilling the first half, request a callback at wrap. */
        command(0x92, last_channel, callbacks % 2 ? 32768 : 16384, 0, 0);
    } else {
        CHECK(target == CALL_NO_MORE);
    }
}

static void to_sample(uint64_t sample) {
    kr_cycles = (sample * KR_CPU_HZ + 44099) / 44100;
    CHECK(kr_audio_tick() == sample);
    mrt_sound_vblank(&cpu);
    CHECK(!kr_safe_point_held);
}

static void prepare(unsigned ch) {
    /* PCM16 at half rate. Mark half of 32,768 samples, then start as a group. */
    command(0x90, ch, 0xA0830040, 65536, 0x7800);
    command(0x9d, 0, ch >= 32 ? 1u << (ch - 32) : 0, ch < 32 ? 1u << ch : 0, 0);
    command(0x92, ch, 16384, 0, 0);
}

int main(void) {
    kr_voice_reset(audio);
    cpu.r[4] = 1; cpu.r[5] = 1; cpu.r[6] = 64;
    mrt_sound_install_driver(&cpu);
    CHECK(cpu.r[0] == 1);
    mrt_sound_int_install(&cpu);
    kr_write32(&cpu, AC_USER_CB, HANDLER);
    prepare(0);
    command(0x9c, 255, 0, 1, 0);
    to_sample(32767);
    CHECK(!callbacks);
    to_sample(32768);
    CHECK(callbacks == 1 && last_channel == 0);
    to_sample(32768);
    CHECK(callbacks == 1);
    to_sample(65536);
    CHECK(callbacks == 2);
    to_sample(98304);
    CHECK(callbacks == 3);
    command(0x91, 0, 0, 0, 0);

    /* A stale request must never target a different recording. */
    prepare(0);
    command(0x91, 0, 0, 0, 0);
    command(0x90, 0, 0xA0830040, 65536, 0x7800);
    command(0x9c, 255, 0, 1, 0);
    to_sample(131072);
    CHECK(callbacks == 3);
    command(0x91, 0, 0, 0, 0);

    /* A masked start of another channel cannot consume this request. */
    prepare(37);
    command(0x9c, 255, 0, 2, 0);
    command(0x9c, 255, 32, 0, 0);
    to_sample(163840);
    CHECK(callbacks == 4 && last_channel == 37);
    command(0x91, 37, 0, 0, 0);

    /* Explicit stops cancel a queued mark. A new one can precede a single start. */
    prepare(2);
    command(0x94, 2, 0, 0, 0);
    command(0x93, 2, 0, 1, 0);
    to_sample(196608);
    CHECK(callbacks == 4);
    command(0x94, 2, 0, 0, 0);
    command(0x92, 2, 16384, 0, 0);
    command(0x93, 2, 0, 1, 0);
    to_sample(229376);
    CHECK(callbacks == 5 && last_channel == 2);
    mrt_sound_shutdown(&cpu);
    return 0;
}
