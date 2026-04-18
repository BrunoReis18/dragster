#ifndef TUNE_SERVER_H
#define TUNE_SERVER_H

/*
 * Wi-Fi Tuning Server — Dragster 2026
 *
 * TCP server on port 4244 for live parameter tuning.
 *
 * Protocol (text-based, one command per line):
 *
 *   GET <param>             → returns "param=value\n"
 *   SET <param> <value>     → sets parameter, returns "OK param=value\n"
 *   LIST                    → returns all parameters, one per line
 *   SAVE                    → persists current parameters to flash
 *   LOAD                    → reloads parameters from flash
 *   DEFAULTS                → resets all parameters to compile-time defaults
 *
 * Example session:
 *   → GET lambda_accel
 *   ← lambda_accel=0.080000
 *   → SET lambda_accel 0.12
 *   ← OK lambda_accel=0.120000
 *   → SAVE
 *   ← OK saved
 */

#define TUNE_TCP_PORT  4244

/*
 * Initialize the tuning server.
 * Call after Wi-Fi is connected and lwIP is running.
 * Also call tune_params_init() before this.
 *
 * Returns 0 on success, -1 on failure.
 */
int tune_server_init(void);

#endif /* TUNE_SERVER_H */
