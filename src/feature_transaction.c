#include "feature_transaction.h"

#include <limits.h>
#include <string.h>

static feature_txn_result_t retry_or_fail(feature_transaction_t *txn,
                                          feature_txn_result_t retry_result,
                                          feature_txn_result_t fail_result)
{
    txn->awaiting_response = false;
    if (txn->retries < txn->max_retries) {
        txn->retries++;
        return retry_result;
    }

    txn->pending = false;
    return fail_result;
}

void feature_txn_init(feature_transaction_t *txn)
{
    if (txn)
        memset(txn, 0, sizeof(*txn));
}

bool feature_txn_begin(feature_transaction_t *txn, uint8_t report_id,
                       uint32_t timeout_ticks, uint8_t max_retries)
{
    if (!txn || timeout_ticks == 0 || timeout_ticks > (uint32_t)INT32_MAX)
        return false;
    if (txn->pending)
        return false;

    memset(txn, 0, sizeof(*txn));
    txn->requested_report_id = report_id;
    txn->max_retries = max_retries;
    txn->timeout_ticks = timeout_ticks;
    txn->pending = true;
    return true;
}

bool feature_txn_mark_sent(feature_transaction_t *txn, uint32_t now)
{
    if (!txn || !txn->pending || txn->awaiting_response)
        return false;

    txn->response_deadline = now + txn->timeout_ticks;
    txn->awaiting_response = true;
    return true;
}

feature_txn_result_t feature_txn_send_failed(feature_transaction_t *txn)
{
    if (!txn || !txn->pending || txn->awaiting_response)
        return FEATURE_TXN_UNEXPECTED;

    return retry_or_fail(txn, FEATURE_TXN_SEND_RETRY,
                         FEATURE_TXN_SEND_FAILED);
}

feature_txn_result_t feature_txn_on_data(feature_transaction_t *txn,
                                         uint8_t response_report_id)
{
    if (!txn || !txn->pending || !txn->awaiting_response)
        return FEATURE_TXN_UNEXPECTED;
    if (response_report_id != txn->requested_report_id)
        return FEATURE_TXN_DATA_MISMATCH;

    txn->pending = false;
    txn->awaiting_response = false;
    return FEATURE_TXN_DATA_MATCH;
}

feature_txn_result_t feature_txn_on_handshake(feature_transaction_t *txn,
                                              uint8_t status,
                                              uint8_t tolerated_status,
                                              uint8_t tolerated_report_id)
{
    if (!txn || !txn->pending || !txn->awaiting_response)
        return FEATURE_TXN_UNEXPECTED;

    txn->pending = false;
    txn->awaiting_response = false;

    if (status == tolerated_status &&
        txn->requested_report_id == tolerated_report_id)
        return FEATURE_TXN_HANDSHAKE_TOLERATED;

    if (status == tolerated_status)
        return FEATURE_TXN_HANDSHAKE_REJECTED;

    return FEATURE_TXN_HANDSHAKE_REJECTED;
}

feature_txn_result_t feature_txn_poll(feature_transaction_t *txn,
                                      uint32_t now)
{
    if (!txn || !txn->pending || !txn->awaiting_response)
        return FEATURE_TXN_UNEXPECTED;

    /* Signed subtraction is wrap-safe for deadlines less than 2^31 ticks away. */
    if ((int32_t)(now - txn->response_deadline) < 0)
        return FEATURE_TXN_UNEXPECTED;

    return retry_or_fail(txn, FEATURE_TXN_TIMEOUT_RETRY,
                         FEATURE_TXN_TIMEOUT_FAILED);
}

void feature_txn_cancel(feature_transaction_t *txn)
{
    if (txn)
        memset(txn, 0, sizeof(*txn));
}
