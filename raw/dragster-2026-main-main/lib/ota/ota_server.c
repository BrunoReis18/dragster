/*
 * OTA Update Server — Dragster 2026
 *
 * Uses the RP2350 bootrom's A/B partition mechanism. The running app
 * receives new firmware on TCP port 4243, writes it into the inactive
 * partition (discovered at runtime via rom_get_boot_info +
 * rom_get_b_partition), then reboots with REBOOT_TYPE_FLASH_UPDATE so
 * the bootrom picks up the new image.
 *
 * Rollback: the new image must be built with the TBYB bit set in its
 * IMAGE_DEF. After booting, the app calls ota_confirm_boot() which
 * invokes rom_explicit_buy() to clear the TBYB bit. If that never
 * happens (crash, hang, power loss) the bootrom reverts to the previous
 * image on the next reset.
 *
 * Hash validation is handled by the bootrom automatically — the OTA
 * server no longer maintains a CRC32 over the whole image.
 */

#include "ota_server.h"
#include "flash_layout.h"

#include "pico/stdlib.h"
#include "pico/bootrom.h"
#include "hardware/flash.h"
#include "hardware/sync.h"
#include "boot/bootrom_constants.h"
#include "boot/picoboot_constants.h"
#include "lwip/tcp.h"

#include <stdio.h>
#include <string.h>

#define APP_PARTITION_MAX_SIZE  (2040u * 1024u)

typedef enum {
    OTA_STATE_WAIT_HEADER,
    OTA_STATE_RECEIVING,
    OTA_STATE_DONE,
    OTA_STATE_ERROR
} ota_state_e;

typedef struct {
    struct tcp_pcb *listen_pcb;
    struct tcp_pcb *client_pcb;
    ota_state_e     state;

    uint32_t fw_size;

    uint32_t received;
    uint32_t flash_offset;      /* storage offset (from FLASH_BASE) — moves as pages are written */
    uint32_t target_offset;     /* storage offset of the inactive partition's first byte */
    int      target_partition;  /* partition index of the inactive slot */

    uint8_t  page_buf[FLASH_PAGE_SIZE];
    uint32_t page_buf_len;

    uint32_t erased_up_to;

    uint8_t  header_buf[8];
    uint32_t header_len;
} ota_ctx_t;

static ota_ctx_t *ota_ctx = NULL;

/* Decode a PICOBIN partition location/flags word pair into storage offset + size. */
static bool partition_bounds(int partition_index, uint32_t *out_offset, uint32_t *out_size) {
    uint32_t buf[4] = {0};
    uint32_t flags = PT_INFO_PARTITION_LOCATION_AND_FLAGS
                   | PT_INFO_SINGLE_PARTITION
                   | ((uint32_t)partition_index << 24);
    int rc = rom_get_partition_table_info(buf, 4, flags);
    if (rc < 3) {
        printf("[OTA] rom_get_partition_table_info rc=%d\n", rc);
        return false;
    }
    /* buf[0] = supported flags echo, buf[1] = location word, buf[2] = flags word */
    uint32_t loc = buf[1];
    uint32_t first_sector = loc & 0x1FFFu;
    uint32_t last_sector  = (loc >> 13) & 0x1FFFu;
    *out_offset = first_sector * 4096u;
    *out_size   = (last_sector - first_sector + 1u) * 4096u;
    return true;
}

/* Find the inactive app partition (the one we're NOT running from).
 *
 * rom_get_b_partition(a) returns the B partner of an A partition. If we are
 * running in a B partition, that call returns BOOTROM_ERROR_NOT_FOUND (-17),
 * so in that case we scan partitions for the one whose B partner is us. */
static bool find_target_partition(int *out_partition, uint32_t *out_offset, uint32_t *out_size) {
    boot_info_t info;
    if (!rom_get_boot_info(&info)) {
        printf("[OTA] rom_get_boot_info failed\n");
        return false;
    }
    int self = info.partition;
    if (self < 0) {
        printf("[OTA] boot_info.partition = %d (not running from a partition)\n", self);
        return false;
    }

    int other = rom_get_b_partition((uint)self);
    if (other < 0) {
        /* self is likely the B side — scan for the A whose B is self. */
        for (int i = 0; i < 16; i++) {
            if (i == self) continue;
            if (rom_get_b_partition((uint)i) == self) { other = i; break; }
        }
    }
    if (other < 0) {
        printf("[OTA] could not locate A/B partner of partition %d\n", self);
        return false;
    }
    if (!partition_bounds(other, out_offset, out_size)) {
        return false;
    }
    *out_partition = other;
    printf("[OTA] running in partition %d, target partition %d @ offset 0x%08lx size %lu\n",
           self, other, *out_offset, *out_size);
    return true;
}

static void ota_erase_sector(uint32_t offset) {
    uint32_t ints = save_and_disable_interrupts();
    flash_range_erase(offset, FLASH_SECTOR_SIZE);
    restore_interrupts(ints);
}

static void ota_write_page(uint32_t offset, const uint8_t *data) {
    uint32_t ints = save_and_disable_interrupts();
    flash_range_program(offset, data, FLASH_PAGE_SIZE);
    restore_interrupts(ints);
}

static void ota_ensure_erased(ota_ctx_t *ctx, uint32_t up_to_offset) {
    while (ctx->erased_up_to < up_to_offset) {
        ota_erase_sector(ctx->erased_up_to);
        ctx->erased_up_to += FLASH_SECTOR_SIZE;
    }
}

static void ota_send_response(struct tcp_pcb *tpcb, const char *msg) {
    tcp_write(tpcb, msg, strlen(msg), TCP_WRITE_FLAG_COPY);
    tcp_output(tpcb);
}

static void ota_close_connection(ota_ctx_t *ctx) {
    if (ctx->client_pcb) {
        tcp_arg(ctx->client_pcb, NULL);
        tcp_sent(ctx->client_pcb, NULL);
        tcp_recv(ctx->client_pcb, NULL);
        tcp_err(ctx->client_pcb, NULL);
        tcp_close(ctx->client_pcb);
        ctx->client_pcb = NULL;
    }
    ctx->state = OTA_STATE_WAIT_HEADER;
    ctx->header_len = 0;
    ctx->received = 0;
    ctx->page_buf_len = 0;
}

static void ota_process_header(ota_ctx_t *ctx) {
    uint32_t magic;
    memcpy(&magic, ctx->header_buf, 4);
    magic = ntohl(magic);
    if (magic != OTA_MAGIC) {
        printf("[OTA] invalid magic: 0x%08lx\n", magic);
        ota_send_response(ctx->client_pcb, "ERR bad magic\n");
        ctx->state = OTA_STATE_ERROR;
        return;
    }

    memcpy(&ctx->fw_size, ctx->header_buf + 4, 4);
    ctx->fw_size = ntohl(ctx->fw_size);

    uint32_t target_size;
    if (!find_target_partition(&ctx->target_partition, &ctx->target_offset, &target_size)) {
        ota_send_response(ctx->client_pcb, "ERR no target partition\n");
        ctx->state = OTA_STATE_ERROR;
        return;
    }
    if (ctx->fw_size == 0 || ctx->fw_size > target_size || ctx->fw_size > APP_PARTITION_MAX_SIZE) {
        printf("[OTA] invalid firmware size: %lu (partition size %lu)\n", ctx->fw_size, target_size);
        ota_send_response(ctx->client_pcb, "ERR bad size\n");
        ctx->state = OTA_STATE_ERROR;
        return;
    }

    ctx->flash_offset  = ctx->target_offset;
    ctx->erased_up_to  = ctx->target_offset;
    ctx->received      = 0;
    ctx->page_buf_len  = 0;

    printf("[OTA] receiving %lu bytes into partition %d @ 0x%08lx\n",
           ctx->fw_size, ctx->target_partition, ctx->target_offset);

    ctx->state = OTA_STATE_RECEIVING;
}

static void ota_process_data(ota_ctx_t *ctx, const uint8_t *data, uint32_t len) {
    uint32_t remaining = ctx->fw_size - ctx->received;
    if (len > remaining) len = remaining;

    uint32_t off = 0;
    while (off < len) {
        uint32_t space = FLASH_PAGE_SIZE - ctx->page_buf_len;
        uint32_t chunk = (len - off < space) ? (len - off) : space;
        memcpy(ctx->page_buf + ctx->page_buf_len, data + off, chunk);
        ctx->page_buf_len += chunk;
        off += chunk;
        ctx->received += chunk;

        if (ctx->page_buf_len == FLASH_PAGE_SIZE) {
            ota_ensure_erased(ctx, ctx->flash_offset + FLASH_PAGE_SIZE);
            ota_write_page(ctx->flash_offset, ctx->page_buf);
            ctx->flash_offset += FLASH_PAGE_SIZE;
            ctx->page_buf_len = 0;
        }
    }

    if (ctx->received >= ctx->fw_size) {
        if (ctx->page_buf_len > 0) {
            memset(ctx->page_buf + ctx->page_buf_len, 0xFF, FLASH_PAGE_SIZE - ctx->page_buf_len);
            ota_ensure_erased(ctx, ctx->flash_offset + FLASH_PAGE_SIZE);
            ota_write_page(ctx->flash_offset, ctx->page_buf);
            ctx->page_buf_len = 0;
        }

        printf("[OTA] write complete; rebooting into partition %d\n", ctx->target_partition);
        ota_send_response(ctx->client_pcb, "OK\n");
        ctx->state = OTA_STATE_DONE;

        sleep_ms(500);
        uint32_t update_base = FLASH_BASE + ctx->target_offset;
        uint32_t flags = REBOOT2_FLAG_REBOOT_TYPE_FLASH_UPDATE;
        rom_reboot(flags, 10, update_base, 0);
        /* If we somehow return, fall through to watchdog-style loop */
        while (1) { tight_loop_contents(); }
    }
}

static err_t ota_tcp_recv(void *arg, struct tcp_pcb *tpcb, struct pbuf *p, err_t err) {
    (void)err;
    ota_ctx_t *ctx = (ota_ctx_t *)arg;
    if (!p) {
        printf("[OTA] client disconnected\n");
        ota_close_connection(ctx);
        return ERR_OK;
    }
    tcp_recved(tpcb, p->tot_len);

    if (ctx->state == OTA_STATE_ERROR || ctx->state == OTA_STATE_DONE) {
        pbuf_free(p);
        return ERR_OK;
    }

    for (struct pbuf *q = p; q != NULL; q = q->next) {
        uint8_t *data = (uint8_t *)q->payload;
        uint32_t len = q->len;
        if (ctx->state == OTA_STATE_WAIT_HEADER) {
            while (ctx->header_len < sizeof(ctx->header_buf) && len > 0) {
                ctx->header_buf[ctx->header_len++] = *data++;
                len--;
            }
            if (ctx->header_len == sizeof(ctx->header_buf)) {
                ota_process_header(ctx);
                if (ctx->state == OTA_STATE_ERROR) {
                    pbuf_free(p);
                    return ERR_OK;
                }
                if (len > 0) ota_process_data(ctx, data, len);
            }
        } else if (ctx->state == OTA_STATE_RECEIVING) {
            ota_process_data(ctx, data, len);
        }
    }
    pbuf_free(p);

    if (ctx->state == OTA_STATE_RECEIVING && ctx->fw_size > 0) {
        static uint32_t last_report = 0;
        if (ctx->received - last_report >= 65536 || ctx->received >= ctx->fw_size) {
            printf("[OTA] progress: %lu / %lu (%lu%%)\n",
                   ctx->received, ctx->fw_size, (ctx->received * 100) / ctx->fw_size);
            last_report = ctx->received;
        }
    }
    return ERR_OK;
}

static void ota_tcp_err(void *arg, err_t err) {
    ota_ctx_t *ctx = (ota_ctx_t *)arg;
    printf("[OTA] TCP error: %d\n", err);
    if (ctx) {
        ctx->client_pcb = NULL;
        ctx->state = OTA_STATE_WAIT_HEADER;
        ctx->header_len = 0;
    }
}

static err_t ota_tcp_accept(void *arg, struct tcp_pcb *newpcb, err_t err) {
    (void)err;
    ota_ctx_t *ctx = (ota_ctx_t *)arg;
    if (ctx->client_pcb != NULL) {
        printf("[OTA] rejecting — session already active\n");
        tcp_abort(newpcb);
        return ERR_ABRT;
    }
    printf("[OTA] client connected\n");
    ctx->client_pcb = newpcb;
    ctx->state = OTA_STATE_WAIT_HEADER;
    ctx->header_len = 0;
    ctx->received = 0;
    ctx->page_buf_len = 0;
    tcp_arg(newpcb, ctx);
    tcp_recv(newpcb, ota_tcp_recv);
    tcp_err(newpcb, ota_tcp_err);
    return ERR_OK;
}

int ota_server_init(void) {
    ota_ctx = calloc(1, sizeof(ota_ctx_t));
    if (!ota_ctx) return -1;

    struct tcp_pcb *pcb = tcp_new_ip_type(IPADDR_TYPE_ANY);
    if (!pcb) { free(ota_ctx); ota_ctx = NULL; return -1; }
    if (tcp_bind(pcb, IP_ANY_TYPE, OTA_TCP_PORT) != ERR_OK) {
        tcp_close(pcb); free(ota_ctx); ota_ctx = NULL; return -1;
    }
    struct tcp_pcb *listen_pcb = tcp_listen(pcb);
    if (!listen_pcb) { tcp_close(pcb); free(ota_ctx); ota_ctx = NULL; return -1; }

    ota_ctx->listen_pcb = listen_pcb;
    tcp_arg(listen_pcb, ota_ctx);
    tcp_accept(listen_pcb, ota_tcp_accept);
    printf("[OTA] server listening on port %d\n", OTA_TCP_PORT);
    return 0;
}

void ota_confirm_boot(void) {
    boot_info_t info;
    if (!rom_get_boot_info(&info)) {
        printf("[OTA] confirm_boot: cannot read boot_info\n");
        return;
    }
    if (!(info.tbyb_and_update_info & BOOT_TBYB_AND_UPDATE_FLAG_BUY_PENDING)) {
        return;
    }
    printf("[OTA] confirming TBYB image in partition %d\n", info.partition);
#ifdef OTA_SKIP_CONFIRM
    printf("[OTA] SKIP_CONFIRM set — NOT calling rom_explicit_buy; next reboot reverts\n");
    return;
#endif
    static uint8_t scratch[4096] __attribute__((aligned(4)));
    int rc = rom_explicit_buy(scratch, sizeof(scratch));
    if (rc != 0) {
        printf("[OTA] rom_explicit_buy failed: %d\n", rc);
    } else {
        printf("[OTA] image bought — rollback armed\n");
    }
}
