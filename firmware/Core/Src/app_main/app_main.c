#include "app_main.h"
#include "channels.h"
#include "ledfx.h"
#include "mcp.h"
#include "hal/ina226.h"

void app_main(void)
{
    ina226_init();
    channels_init();
    ledfx_init();
    mcp_init();

    while (1) {
        channels_poll();
        ledfx_tick();
        mcp_poll();
    }
}
