/*
 * Wi-Fi Tuning Server — Dragster 2026
 *
 * Text-based TCP server on port 4244 for live parameter tuning.
 * Accepts GET/SET/LIST/SAVE/LOAD/DEFAULTS commands.
 */

#include "tune_server.h"
#include "tune_params.h"

#include "pico/stdlib.h"
#include "lwip/tcp.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define TUNE_BUF_SIZE   256     /* Max command line length */
#define TUNE_RESP_SIZE  4096    /* Response buffer (LIST can be large) */

typedef struct {
    struct tcp_pcb *listen_pcb;
    struct tcp_pcb *client_pcb;
    char cmd_buf[TUNE_BUF_SIZE];
    uint32_t cmd_len;
} tune_ctx_t;

static tune_ctx_t *tune_ctx = NULL;

/* ---- Helpers ---- */

static void tune_send(struct tcp_pcb *tpcb, const char *msg, uint32_t len) {
    /* Send in chunks if needed */
    uint32_t sent = 0;
    while (sent < len) {
        uint32_t avail = tcp_sndbuf(tpcb);
        if (avail == 0) {
            tcp_output(tpcb);
            break;  /* Can't send more right now */
        }
        uint32_t chunk = (len - sent < avail) ? (len - sent) : avail;
        err_t err = tcp_write(tpcb, msg + sent, chunk, TCP_WRITE_FLAG_COPY);
        if (err != ERR_OK) break;
        sent += chunk;
    }
    tcp_output(tpcb);
}

static void tune_respond(struct tcp_pcb *tpcb, const char *fmt, ...) {
    char buf[TUNE_RESP_SIZE];
    va_list args;
    va_start(args, fmt);
    int len = vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    if (len > 0) {
        tune_send(tpcb, buf, (uint32_t)len);
    }
}

/* Find a parameter by name, returns index or -1 */
static int find_param(const char *name) {
    for (uint32_t i = 0; i < PARAM_COUNT; i++) {
        if (strcmp(PARAM_TABLE[i].name, name) == 0) {
            return (int)i;
        }
    }
    return -1;
}

/* Read a parameter value as string */
static void format_param(int idx, char *buf, size_t buf_size) {
    const param_entry_t *p = &PARAM_TABLE[idx];
    uint8_t *base = (uint8_t *)(void *)&g_params;

    if (p->type == 'f') {
        float val;
        memcpy(&val, base + p->offset, sizeof(float));
        snprintf(buf, buf_size, "%s=%f", p->name, val);
    } else {
        uint32_t val;
        memcpy(&val, base + p->offset, sizeof(uint32_t));
        snprintf(buf, buf_size, "%s=%lu", p->name, val);
    }
}

/* Set a parameter from a string value */
static bool set_param(int idx, const char *value_str) {
    const param_entry_t *p = &PARAM_TABLE[idx];
    uint8_t *base = (uint8_t *)(void *)&g_params;

    if (p->type == 'f') {
        char *end;
        float val = strtof(value_str, &end);
        if (end == value_str) return false;
        memcpy(base + p->offset, &val, sizeof(float));
    } else {
        char *end;
        unsigned long val = strtoul(value_str, &end, 10);
        if (end == value_str) return false;
        uint32_t v32 = (uint32_t)val;
        memcpy(base + p->offset, &v32, sizeof(uint32_t));
    }
    return true;
}

/* ---- Command processing ---- */

static void process_command(struct tcp_pcb *tpcb, char *line) {
    /* Trim trailing whitespace/newline */
    size_t len = strlen(line);
    while (len > 0 && (line[len-1] == '\n' || line[len-1] == '\r' || line[len-1] == ' ')) {
        line[--len] = '\0';
    }

    if (len == 0) return;

    /* Parse command */
    char *cmd = line;
    char *arg1 = NULL;
    char *arg2 = NULL;

    /* Split on spaces */
    char *space = strchr(cmd, ' ');
    if (space) {
        *space = '\0';
        arg1 = space + 1;
        /* Skip extra spaces */
        while (*arg1 == ' ') arg1++;

        space = strchr(arg1, ' ');
        if (space) {
            *space = '\0';
            arg2 = space + 1;
            while (*arg2 == ' ') arg2++;
        }
    }

    /* ---- GET ---- */
    if (strcasecmp(cmd, "GET") == 0) {
        if (!arg1) {
            tune_respond(tpcb, "ERR usage: GET <param>\n");
            return;
        }
        int idx = find_param(arg1);
        if (idx < 0) {
            tune_respond(tpcb, "ERR unknown parameter: %s\n", arg1);
            return;
        }
        char buf[128];
        format_param(idx, buf, sizeof(buf));
        tune_respond(tpcb, "%s\n", buf);
    }

    /* ---- SET ---- */
    else if (strcasecmp(cmd, "SET") == 0) {
        if (!arg1 || !arg2) {
            tune_respond(tpcb, "ERR usage: SET <param> <value>\n");
            return;
        }
        int idx = find_param(arg1);
        if (idx < 0) {
            tune_respond(tpcb, "ERR unknown parameter: %s\n", arg1);
            return;
        }
        if (!set_param(idx, arg2)) {
            tune_respond(tpcb, "ERR invalid value: %s\n", arg2);
            return;
        }
        char buf[128];
        format_param(idx, buf, sizeof(buf));
        printf("[TUNE] %s\n", buf);
        tune_respond(tpcb, "OK %s\n", buf);
    }

    /* ---- LIST ---- */
    else if (strcasecmp(cmd, "LIST") == 0) {
        for (uint32_t i = 0; i < PARAM_COUNT; i++) {
            char buf[128];
            format_param(i, buf, sizeof(buf));
            tune_respond(tpcb, "%-28s  # %s\n", buf, PARAM_TABLE[i].description);
        }
        tune_respond(tpcb, "---\n");
    }

    /* ---- SAVE ---- */
    else if (strcasecmp(cmd, "SAVE") == 0) {
        tune_params_save();
        tune_respond(tpcb, "OK saved\n");
    }

    /* ---- LOAD ---- */
    else if (strcasecmp(cmd, "LOAD") == 0) {
        if (tune_params_load()) {
            tune_respond(tpcb, "OK loaded\n");
        } else {
            tune_respond(tpcb, "ERR no saved parameters (using current)\n");
        }
    }

    /* ---- DEFAULTS ---- */
    else if (strcasecmp(cmd, "DEFAULTS") == 0) {
        tune_params_init();
        tune_respond(tpcb, "OK defaults restored\n");
    }

    /* ---- Unknown ---- */
    else {
        tune_respond(tpcb, "ERR unknown command: %s (try GET, SET, LIST, SAVE, LOAD, DEFAULTS)\n", cmd);
    }
}

/* ---- TCP callbacks ---- */

static err_t tune_tcp_recv(void *arg, struct tcp_pcb *tpcb, struct pbuf *p, err_t err) {
    tune_ctx_t *ctx = (tune_ctx_t *)arg;

    if (!p) {
        /* Client disconnected */
        printf("[TUNE] Client disconnected\n");
        ctx->client_pcb = NULL;
        ctx->cmd_len = 0;
        return ERR_OK;
    }

    tcp_recved(tpcb, p->tot_len);

    /* Accumulate received data into command buffer, process on newline */
    struct pbuf *q = p;
    while (q) {
        const char *data = (const char *)q->payload;
        for (uint32_t i = 0; i < q->len; i++) {
            char c = data[i];
            if (c == '\n' || c == '\r') {
                if (ctx->cmd_len > 0) {
                    ctx->cmd_buf[ctx->cmd_len] = '\0';
                    process_command(tpcb, ctx->cmd_buf);
                    ctx->cmd_len = 0;
                }
            } else if (ctx->cmd_len < TUNE_BUF_SIZE - 1) {
                ctx->cmd_buf[ctx->cmd_len++] = c;
            }
        }
        q = q->next;
    }

    pbuf_free(p);
    return ERR_OK;
}

static void tune_tcp_err(void *arg, err_t err) {
    tune_ctx_t *ctx = (tune_ctx_t *)arg;
    printf("[TUNE] TCP error: %d\n", err);
    if (ctx) {
        ctx->client_pcb = NULL;
        ctx->cmd_len = 0;
    }
}

static err_t tune_tcp_accept(void *arg, struct tcp_pcb *newpcb, err_t err) {
    tune_ctx_t *ctx = (tune_ctx_t *)arg;

    if (ctx->client_pcb != NULL) {
        /* Close previous connection (allow reconnect) */
        tcp_arg(ctx->client_pcb, NULL);
        tcp_recv(ctx->client_pcb, NULL);
        tcp_err(ctx->client_pcb, NULL);
        tcp_close(ctx->client_pcb);
    }

    printf("[TUNE] Client connected\n");
    ctx->client_pcb = newpcb;
    ctx->cmd_len = 0;

    tcp_arg(newpcb, ctx);
    tcp_recv(newpcb, tune_tcp_recv);
    tcp_err(newpcb, tune_tcp_err);

    /* Send a welcome/prompt */
    tune_respond(newpcb, "DRAGSTER TUNE v1 — GET/SET/LIST/SAVE/LOAD/DEFAULTS\n");

    return ERR_OK;
}

/* ---- Public API ---- */

int tune_server_init(void) {
    tune_ctx = calloc(1, sizeof(tune_ctx_t));
    if (!tune_ctx) {
        printf("[TUNE] Failed to allocate context\n");
        return -1;
    }

    struct tcp_pcb *pcb = tcp_new_ip_type(IPADDR_TYPE_ANY);
    if (!pcb) {
        printf("[TUNE] Failed to create PCB\n");
        free(tune_ctx);
        tune_ctx = NULL;
        return -1;
    }

    err_t e = tcp_bind(pcb, IP_ANY_TYPE, TUNE_TCP_PORT);
    if (e != ERR_OK) {
        printf("[TUNE] Bind failed: %d\n", e);
        tcp_close(pcb);
        free(tune_ctx);
        tune_ctx = NULL;
        return -1;
    }

    struct tcp_pcb *listen_pcb = tcp_listen(pcb);
    if (!listen_pcb) {
        printf("[TUNE] Listen failed\n");
        tcp_close(pcb);
        free(tune_ctx);
        tune_ctx = NULL;
        return -1;
    }

    tune_ctx->listen_pcb = listen_pcb;
    tcp_arg(listen_pcb, tune_ctx);
    tcp_accept(listen_pcb, tune_tcp_accept);

    printf("[TUNE] Server listening on port %d\n", TUNE_TCP_PORT);
    return 0;
}
