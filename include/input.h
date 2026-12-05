#ifndef INPUT_H
#define INPUT_H

#include <stdint.h>

/* FabGL virtual key codes from the Agon VK_ key table. */
#define KEY_ESCAPE 0x7D
#define KEY_UP     0x96
#define KEY_DOWN   0x98
#define KEY_LEFT   0x9A
#define KEY_RIGHT  0x9C
#define KEY_KP_4   0x10
#define KEY_KP_6   0x12
#define KEY_SPACE  0x01
#define KEY_X      0x2D
#define KEY_Z      0x2F
#define KEY_P      0x25
#define KEY_Q      0x26
#define KEY_ENTER  0x8F
#define KEY_NONE   0

void input_init(void);
void input_deinit(void);

/* Edge-triggered: a key is returned once per press. */
uint8_t input_press(void);

/* Level-triggered with auto-repeat, like the original game's movement keys. */
uint8_t input_repeat(void);

bool input_is_move(uint8_t key);
bool input_is_rotate(uint8_t key);

#endif
