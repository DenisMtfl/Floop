/* SPDX-License-Identifier: GPL-3.0-only
 * SLOOP adapter for the fm1-base USB MIDI host driver.
 * The main loop owns enumeration; only the tick polls configured endpoints.
 */
#include "fm1_usb.h"
#include "sys.h"

static volatile uint32_t host_ms;
static uint8_t host_half_ms;
static void (*host_yield_audio)(void);
static void fm1_wdt_feed(void)
{
    static uint32_t last_feed;
    uint32_t now = host_ms;
    /* P33 serial operations are expensive. Feed only on clock progress;
     * a stopped TIMER5 must not keep the watchdog alive forever. */
    if ((uint32_t)(now - last_feed) >= 100u) {
        last_feed = now;
        sys_wdt_feed();
    }
    if (host_yield_audio) host_yield_audio();
}

/* Device-driver state used by the shared host implementation. */
static struct {
    uint8_t detached, up, config, suspended, sx_on;
    uint32_t timeouts;
} usb;
static uint32_t midi_links, usb_retry_ms;
static volatile uint8_t midi_usb_lost;

static void midi_enqueue(uint32_t packet, unsigned source)
{
    (void)source;
    uint8_t *dst = rxq[rx_w % RXN];
    for (unsigned i = 0; i < 4; ++i) dst[i] = (uint8_t)(packet >> (8u*i));
    CSYNC();
    ++rx_w;
}

static uint32_t host_out_packet(uint32_t index)
{
    const uint8_t *p = txq[index];
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

#define FELUCCA_USB_HOST 1
#define FELUCCA_USB_HOST_NAME 0
#define ep0buf ep0
#define ep1tx ep1_in
#define fm1_ms host_ms
#define RING_PUBLISH() CSYNC()
#define S_INTRUSBE S_INT_USBE
#define S_INTRTX1E S_INT_TX1E
#define S_INTRTX2E S_INT_TX2E
#define S_INTRRX1E S_INT_RX1E
#define S_INTRRX2E S_INT_RX2E
#define S_TXMAXP S_TX_MAX
#define S_TXCSR1 S_TX_CSR1
#define S_TXCSR2 S_TX_CSR2
#define S_RXMAXP S_RX_MAX
#define S_RXCSR1 S_RX_CSR1
#define S_RXCSR2 S_RX_CSR2
#define S_RXCOUNT1 S_RX_CNT1
#define S_RXCOUNT2 S_RX_CNT2
#define MQ RXN
#define EP1_ROOM (PKT / 4u)
#define mi_r rx_r
#define mi_w rx_w
#define mo_r tx_r
#define mo_w tx_w
#define UH_MIDI_OUT_PACKET(index) host_out_packet(index)
#define UH_SESSION_END_RX() (rx_r = rx_w)
#define UH_ON_FAIL() (midi_usb_lost = 1)
#define UH_STORAGE "msc.inc"
#include "usb_host.c"

static int s3_usb_host_tick(void)
{
    if ((host_half_ms ^= 1u) == 0) ++host_ms;
    if (!uh.on) return 0;
    if (uh.run) uh_poll();
    return 1;
}

int s3_usb_host_enabled(void) { return uh.want || uh.on; }

void s3_usb_host_request(int on) { usb_host_switch(on != 0); }

__attribute__((section(".xtext.usbhost"))) void s3_usb_host_task(void (*yield_audio)(void))
{
    if (!uh.on && !uh.want) return;
    if (uh.want != uh.on) {
        open_ = 0;
        CSYNC();
        conf = 0;
        rx_r = rx_w;
        ua_stream(0);
    }
    host_yield_audio = yield_audio;
    usb_host_task(host_ms);
    if (!uh.on) usb_midi_open();
    host_yield_audio = 0;
}

int s3_usb_host_lost(void)
{
    int lost_session = midi_usb_lost;
    midi_usb_lost = 0;
    return lost_session;
}

const char *s3_usb_host_status(void)
{
    if (!uh.on) return uh.want ? "STARTING" : "DEVICE MODE";
    if (!uh.want) return "STOPPING";
    if (uh.run) return "MIDI CONNECTED";
    if (disk_attached) return "USB STICK";
    if (uh.msg == UH_MSG_LOW) return "LOW SPEED";
    if (uh.msg == UH_MSG_NOMIDI && uh.tried) return "NO MIDI DEVICE";
    if (uh.msg == UH_MSG_LOST) return "RECONNECTING";
    return "PLUG IN USB";
}
