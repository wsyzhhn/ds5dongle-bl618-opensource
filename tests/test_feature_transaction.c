#include "feature_transaction.h"

#include <assert.h>
#include <stdio.h>

static void test_matching_data_completes(void)
{
    feature_transaction_t txn;
    feature_txn_init(&txn);
    assert(feature_txn_begin(&txn, 0x05, 20, 2));
    assert(feature_txn_mark_sent(&txn, 100));
    assert(feature_txn_on_data(&txn, 0x05) == FEATURE_TXN_DATA_MATCH);
    assert(!txn.pending);
    assert(!txn.awaiting_response);
}

static void test_mismatched_data_does_not_advance_or_extend_deadline(void)
{
    feature_transaction_t txn;
    feature_txn_init(&txn);
    assert(feature_txn_begin(&txn, 0x05, 20, 2));
    assert(feature_txn_mark_sent(&txn, 100));
    uint32_t deadline = txn.response_deadline;
    assert(feature_txn_on_data(&txn, 0xA3) == FEATURE_TXN_DATA_MISMATCH);
    assert(txn.pending);
    assert(txn.awaiting_response);
    assert(txn.response_deadline == deadline);
    assert(txn.requested_report_id == 0x05);
}

static void test_handshake_status_is_report_specific(void)
{
    feature_transaction_t txn;
    feature_txn_init(&txn);

    assert(feature_txn_begin(&txn, 0x70, 10, 0));
    assert(feature_txn_mark_sent(&txn, 0));
    assert(feature_txn_on_handshake(&txn, 0x02, 0x02, 0x70) ==
           FEATURE_TXN_HANDSHAKE_TOLERATED);
    assert(!txn.pending);

    assert(feature_txn_begin(&txn, 0x09, 10, 0));
    assert(feature_txn_mark_sent(&txn, 1));
    assert(feature_txn_on_handshake(&txn, 0x02, 0x02, 0x70) ==
           FEATURE_TXN_HANDSHAKE_REJECTED);
    assert(!txn.pending);

    assert(feature_txn_begin(&txn, 0x70, 10, 0));
    assert(feature_txn_mark_sent(&txn, 2));
    assert(feature_txn_on_handshake(&txn, 0x0F, 0x02, 0x70) ==
           FEATURE_TXN_HANDSHAKE_REJECTED);
    assert(!txn.pending);

    assert(feature_txn_on_handshake(&txn, 0x02, 0x02, 0x70) ==
           FEATURE_TXN_UNEXPECTED);
}

static void test_timeout_retry_then_fail(void)
{
    feature_transaction_t txn;
    feature_txn_init(&txn);
    assert(feature_txn_begin(&txn, 0x09, 5, 1));
    assert(feature_txn_mark_sent(&txn, 10));
    assert(feature_txn_poll(&txn, 14) == FEATURE_TXN_UNEXPECTED);
    assert(feature_txn_poll(&txn, 15) == FEATURE_TXN_TIMEOUT_RETRY);
    assert(txn.pending);
    assert(!txn.awaiting_response);
    assert(txn.retries == 1);

    assert(feature_txn_mark_sent(&txn, 20));
    assert(feature_txn_poll(&txn, 25) == FEATURE_TXN_TIMEOUT_FAILED);
    assert(!txn.pending);
}

static void test_send_failure_retry_budget(void)
{
    feature_transaction_t txn;
    feature_txn_init(&txn);
    assert(feature_txn_begin(&txn, 0x20, 10, 1));
    assert(feature_txn_send_failed(&txn) == FEATURE_TXN_SEND_RETRY);
    assert(txn.pending && !txn.awaiting_response);
    assert(feature_txn_send_failed(&txn) == FEATURE_TXN_SEND_FAILED);
    assert(!txn.pending);
}

static void test_deadline_wraparound(void)
{
    feature_transaction_t txn;
    feature_txn_init(&txn);
    assert(feature_txn_begin(&txn, 0x05, 8, 0));
    assert(feature_txn_mark_sent(&txn, UINT32_MAX - 3U));
    assert(txn.response_deadline == 4U);
    assert(feature_txn_poll(&txn, 3U) == FEATURE_TXN_UNEXPECTED);
    assert(feature_txn_poll(&txn, 4U) == FEATURE_TXN_TIMEOUT_FAILED);
}

static void test_invalid_busy_and_cancel(void)
{
    feature_transaction_t txn;
    feature_txn_init(&txn);
    assert(!feature_txn_begin(&txn, 0x05, 0, 1));
    assert(feature_txn_begin(&txn, 0x05, 10, 1));
    assert(!feature_txn_begin(&txn, 0x06, 10, 1));
    feature_txn_cancel(&txn);
    assert(!txn.pending);
    assert(!txn.awaiting_response);
}

int main(void)
{
    test_matching_data_completes();
    test_mismatched_data_does_not_advance_or_extend_deadline();
    test_handshake_status_is_report_specific();
    test_timeout_retry_then_fail();
    test_send_failure_retry_budget();
    test_deadline_wraparound();
    test_invalid_busy_and_cancel();
    puts("feature transaction tests: OK");
    return 0;
}
