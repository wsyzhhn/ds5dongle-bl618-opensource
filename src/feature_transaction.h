#ifndef FEATURE_TRANSACTION_H
#define FEATURE_TRANSACTION_H

#include <stdbool.h>
#include <stdint.h>

/*
 * Pure single-outstanding HIDP GET_REPORT transaction tracker.
 *
 * Time is supplied by the caller in monotonically incrementing uint32_t
 * ticks. timeout_ticks must be non-zero and less than 2^31 so wrap-safe
 * deadline comparisons remain valid.
 */

typedef enum {
    FEATURE_TXN_UNEXPECTED = 0,
    FEATURE_TXN_DATA_MATCH,
    FEATURE_TXN_DATA_MISMATCH,
    FEATURE_TXN_HANDSHAKE,
    FEATURE_TXN_HANDSHAKE_TOLERATED,
    FEATURE_TXN_HANDSHAKE_REJECTED,
    FEATURE_TXN_SEND_RETRY,
    FEATURE_TXN_SEND_FAILED,
    FEATURE_TXN_TIMEOUT_RETRY,
    FEATURE_TXN_TIMEOUT_FAILED
} feature_txn_result_t;

typedef struct {
    uint8_t requested_report_id;
    uint8_t retries;
    uint8_t max_retries;
    uint32_t timeout_ticks;
    uint32_t response_deadline;
    bool pending;
    bool awaiting_response;
} feature_transaction_t;

/* Initialize before first use or after the containing connection is reset. */
void feature_txn_init(feature_transaction_t *txn);

/* Start a new request. Returns false for invalid arguments or a busy tracker. */
bool feature_txn_begin(feature_transaction_t *txn, uint8_t report_id,
                       uint32_t timeout_ticks,
                       uint8_t max_retries);

/* Mark a successful transport submission and start its response deadline. */
bool feature_txn_mark_sent(feature_transaction_t *txn, uint32_t now);

/* Record a local GET_REPORT submission failure. */
feature_txn_result_t feature_txn_send_failed(feature_transaction_t *txn);

/* Only a DATA response with the requested report ID completes the request. */
feature_txn_result_t feature_txn_on_data(feature_transaction_t *txn,
                                         uint8_t response_report_id);

/* With one outstanding request, a HIDP HANDSHAKE belongs to that request.
 * The caller must interpret its status; it is not controller identity data. */
feature_txn_result_t feature_txn_on_handshake(feature_transaction_t *txn,
                                              uint8_t status,
                                              uint8_t tolerated_status,
                                              uint8_t tolerated_report_id);

/* Poll from task context. A timeout returns RETRY while retry budget remains. */
feature_txn_result_t feature_txn_poll(feature_transaction_t *txn,
                                      uint32_t now);

void feature_txn_cancel(feature_transaction_t *txn);

#endif
