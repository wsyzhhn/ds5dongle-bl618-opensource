#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "ds4_audio_proto.h"

static p0_state_t state;
static uint64_t now_us;
static uint32_t lock_depth;
static uint32_t spk_arm_calls;
static uint32_t ep_cancel_calls;
static uint32_t ep_close_calls;
static uint32_t mic_submit_calls;
static uint32_t sem_wake_calls;
static uint32_t mic_on_calls;
static uint32_t mic_off_calls;
static int16_t submitted_mic[P0_MIC_PKT_SAMPLES];
static uint32_t submitted_mic_samples;

uint32_t p0_host_lock_enter(void)
{
    assert(lock_depth == 0);
    return ++lock_depth;
}

void p0_host_lock_leave(uint32_t depth)
{
    assert(lock_depth == depth && depth == 1);
    lock_depth = 0;
}

uint64_t p0_host_now_us(void)
{
    return now_us;
}

void p0_host_test_hook(int point)
{
    (void)point;
}

static int ep_cancel(uint8_t ep)
{
    (void)ep;
    ep_cancel_calls++;
    return 0;
}

static bool ep_cancel_settled(uint8_t ep)
{
    (void)ep;
    return true;
}

static int ep_close(uint8_t ep)
{
    (void)ep;
    ep_close_calls++;
    return 0;
}

static int ep_arm_spk(void)
{
    spk_arm_calls++;
    return 0;
}

static int submit_mic(const int16_t *buf, uint32_t samples)
{
    mic_submit_calls++;
    submitted_mic_samples = samples;
    assert(samples == P0_MIC_PKT_SAMPLES);
    memcpy(submitted_mic, buf, sizeof(submitted_mic));
    return 0;
}

static void sem_wake(void)
{
    sem_wake_calls++;
}

static void notify_mic(bool on)
{
    if (on)
        mic_on_calls++;
    else
        mic_off_calls++;
}

static void notify_mic_fault(void) {}
static void notify_spk_fault(void) {}

static const p0_platform_t platform = {
    .ep_cancel = ep_cancel,
    .ep_cancel_settled = ep_cancel_settled,
    .ep_close = ep_close,
    .ep_arm_spk = ep_arm_spk,
    .submit_mic = submit_mic,
    .sem_wake = sem_wake,
    .notify_mic = notify_mic,
    .notify_mic_fault = notify_mic_fault,
    .notify_spk_fault = notify_spk_fault,
    .test_hook = NULL,
};

static void reset_counters(void)
{
    spk_arm_calls = 0;
    ep_cancel_calls = 0;
    ep_close_calls = 0;
    mic_submit_calls = 0;
    sem_wake_calls = 0;
    mic_on_calls = 0;
    mic_off_calls = 0;
    submitted_mic_samples = 0;
    memset(submitted_mic, 0, sizeof(submitted_mic));
}

static void test_speaker_pcm_roundtrip(void)
{
    int16_t source[P0_PCM_FRAMES * 2];
    int16_t result[P0_PCM_FRAMES * 2];

    reset_counters();
    p0_init(&state);
    p0_bus_link(&state, true);
    p0_host_alt(&state, P0_INTF_SPK, true);
    p0_service(&state, &platform);
    assert(spk_arm_calls == 1);
    assert(state.intf[P0_INTF_SPK].applied == 1);

    for (uint32_t i = 0; i < P0_PCM_FRAMES * 2; i++)
        source[i] = (int16_t)(i * 13u - 2000u);

    assert(p0_pcm_write(&state, source, P0_PCM_FRAMES * 2, &platform));
    assert(sem_wake_calls == 1);
    assert(state.pcm_pending == 1);
    assert(p0_pcm_take(&state, result));
    assert(memcmp(source, result, sizeof(source)) == 0);
    assert(state.pcm_pending == 0);

    p0_host_alt(&state, P0_INTF_SPK, false);
    p0_service(&state, &platform);
    assert(state.intf[P0_INTF_SPK].applied == 0);
    assert(ep_cancel_calls == 1);
    assert(ep_close_calls == 1);
}

static void test_mic_session_generation_and_submit(void)
{
    int16_t source[P0_MIC_RING_SAMPLES / 2];
    uint32_t gen;

    reset_counters();
    p0_init(&state);
    p0_bus_link(&state, true);
    p0_host_alt(&state, P0_INTF_MIC, true);
    p0_service(&state, &platform);
    assert(mic_on_calls == 1);
    assert(state.intf[P0_INTF_MIC].applied == 1);

    gen = p0_session_gen(&state);
    for (uint32_t i = 0; i < P0_MIC_RING_SAMPLES / 2; i++)
        source[i] = (int16_t)(100 + i);

    assert(p0_mic_publish(&state, source, P0_MIC_RING_SAMPLES / 2, gen) ==
           P0_MIC_RING_SAMPLES / 2);
    p0_mic_feed(&state, &platform);
    assert(mic_submit_calls == 1);
    assert(submitted_mic_samples == P0_MIC_PKT_SAMPLES);
    assert(memcmp(submitted_mic, source, sizeof(submitted_mic)) == 0);
    assert(state.mic_state == P0_MIC_INFLIGHT);

    p0_mic_complete(&state);
    assert(state.mic_state == P0_MIC_IDLE);

    p0_host_alt(&state, P0_INTF_MIC, false);
    assert(p0_mic_publish(&state, source, 8, gen) == 0);
    p0_service(&state, &platform);
    assert(mic_off_calls == 1);
    p0_mic_feed(&state, &platform);
    assert(mic_submit_calls == 1);
    assert(state.mic_frozen == 1);
}

int main(void)
{
    test_speaker_pcm_roundtrip();
    test_mic_session_generation_and_submit();
    assert(lock_depth == 0);
    puts("DS4 audio protocol core tests: OK");
    return 0;
}
