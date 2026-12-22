#include <stdint.h>
#include <xenos/xenos.h>
#include <input/input.h>
#include <usb/usbmain.h>
#include <ppc/cache.h>
#include <ppc/timebase.h>
#include <xenon_soc/xenon_power.h>
#include "game.h"

struct ati_info { uint32_t a[4]; uint32_t base; uint32_t b[8]; uint32_t width, height; } __attribute__((__packed__));
static uint32_t back[W * H];

static void present(void) {
    struct ati_info *ai = (struct ati_info *)0xec806100ULL;
    uint32_t *fb = (uint32_t *)(long)(ai->base | 0x80000000);
    int sw = ai->width, sh = ai->height, cw = ((sw + 31) >> 5) << 5, ch = ((sh + 31) >> 5) << 5;
    static int mapx[2048];
    for (int x = 0; x < sw && x < 2048; x++) mapx[x] = x * W / sw;
    for (int y = 0; y < sh; y++) {
        const uint32_t *src = back + (y * H / sh) * W;
        for (int x = 0; x < sw && x < 2048; x++) {
            uint32_t c = src[mapx[x]];
            /* Xenos tiled layout, BGRA */
            unsigned o = (((y >> 5) * 32 * cw + ((x >> 5) << 10) + (x & 3) + ((y & 1) << 2)
                          + (((x & 31) >> 2) << 3) + (((y & 31) >> 1) << 6)) ^ ((y & 8) << 2));
            fb[o] = ((c & 0xff) << 24) | ((c & 0xff00) << 8) | ((c >> 8) & 0xff00);
        }
    }
    memdcbst(fb, cw * ch * 4);
}
static float axis(int v) { float f = v / 32767.f; return f > -0.22f && f < 0.22f ? 0 : f; }

int main(void) {
    xenon_make_it_faster(XENON_SPEED_FULL);
    xenos_init(VIDEO_MODE_AUTO);
    usb_init();
    usb_do_poll();
    game_init();
    struct controller_data_s pad = {0};
    uint64_t last = mftb();
    const uint64_t frame = PPC_TIMEBASE_FREQ / 30;
    for (;;) {
        usb_do_poll();
        get_controller_data(&pad, 0);
        uint64_t now = mftb();
        float dt = (float)(now - last) / PPC_TIMEBASE_FREQ;
        last = now;
        Input in = { axis(pad.s1_x), axis(pad.s1_y), axis(pad.s2_x),
                     pad.a, pad.x, pad.lb, pad.y, pad.start };
        game_update(&in, dt);
        game_render(back);
        present();
        while (mftb() - now < frame) usb_do_poll(); /* 30 fps cap */
    }
}
