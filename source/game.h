#ifndef GAME_H
#define GAME_H
#include <stdint.h>
#define W 640
#define H 360
/* lx: strafe, ly: forward, rx: turn, all -1..1 */
typedef struct { float lx, ly, rx; int attack, throw_, sneak, light, start; } Input;
void game_init(void);
void game_update(const Input *in, float dt);
void game_render(uint32_t *fb); /* 0x00RRGGBB, W*H */
#endif
