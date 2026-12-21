#include <xc.h>
#include <stdint.h>

typedef struct {
    uint8_t ckp;
    uint8_t cmp;
    uint16_t preload;
} signal_step_t;

static const signal_step_t signal_steps[6] = {
    {0, 0, 0xFBB4},
    {1, 0, 0xFBB4},
    {0, 0, 0xFBB4},
    {1, 1, 0xFBB4},
    {0, 1, 0xFBB4},
    {0, 0, 0xFBB4}
};
