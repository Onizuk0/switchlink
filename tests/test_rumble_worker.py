#!/usr/bin/env python3
"""Deterministic host tests of the actual Switch rumble worker using fake HID/time."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
src = (root / "third_party/ihslib/src/hid/sdl/src/sdl_hid_write.c").read_text()
def section(start, end):
    return src[src.index(start):src.index(end, src.index(start))]

prefix = r"""
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <pthread.h>
#include <time.h>
#include <math.h>
#include <assert.h>
#include <stdlib.h>
typedef struct { float amp_low,freq_low,amp_high,freq_high; } HidVibrationValue;
typedef int HidVibrationDeviceHandle;
typedef int HidNpadIdType;
typedef int Service;
typedef int Result;
typedef uint32_t u32;
typedef struct { int amplitude[2],frequency[2]; } IHS_HIDRumbleState;
#define HidNpadStyleTag_NpadJoyRight 16
#define CUR_THREAD_HANDLE 0
#define R_SUCCEEDED(rc) ((rc)==0)
#define svcSetThreadCoreMask(...) ((void)0)
#define smGetService(...) (-1)
#define serviceDispatchIn(...) (-1)
#define serviceClose(...) ((void)0)
static uint64_t clock_ns=1000000000ULL;
static unsigned n;
struct Record { uint64_t t; HidVibrationValue value; } out[5000];
static int fake_now(clockid_t id,struct timespec *ts) {
    (void)id; ts->tv_sec=clock_ns/1000000000ULL; ts->tv_nsec=clock_ns%1000000000ULL; return 0;
}
static int hidSendVibrationValues(const HidVibrationDeviceHandle *h, const HidVibrationValue *v,int count) {
    (void)h;(void)count;assert(n<5000);out[n++]=(struct Record){clock_ns,v[0]};return 0;
}
static int fake_wait(pthread_cond_t *c,pthread_mutex_t *m);
static int fake_timedwait(pthread_cond_t *c,pthread_mutex_t *m,const struct timespec *ts);
#define clock_gettime fake_now
#define pthread_cond_wait fake_wait
#define pthread_cond_timedwait fake_timedwait
"""
suffix = r"""
static HidVibrationValue body={0.4f,160,0.2f,320}, zero={0,160,0,320}, trigger={0,160,0.5f,320};
static uint64_t event_time;
static unsigned events_remaining, maxqueue;
static bool active_triggers;
static void inject(void) {
    if (events_remaining) {
        PushRumbleFrameLocked(body,body,200,false,BODY);
        HidVibrationValue v=active_triggers ? trigger : zero;
        PushRumbleFrameLocked(v,v,active_triggers ? 100 : 0,!active_triggers,TRIGGER);
        if(g_rumble.count>maxqueue)maxqueue=g_rumble.count;
        --events_remaining;
        event_time+=8333333;
    }
}
static int fake_wait(pthread_cond_t *c,pthread_mutex_t *m) {
    (void)c;(void)m;
    if(events_remaining){clock_ns=event_time;inject();}else g_rumble.stopping=true;return 0;
}
static int fake_timedwait(pthread_cond_t *c,pthread_mutex_t *m,const struct timespec *ts) {
    (void)c;(void)m;
    uint64_t until=ts->tv_sec*1000000000ULL+ts->tv_nsec;
    assert(until >= clock_ns);
    if(events_remaining&&event_time<until){clock_ns=event_time;inject();}
    else clock_ns=until;
    return 0;
}
static void reset(void) {
    n=0;g_rumble.count=0;g_rumble.head=0;g_rumble.devReady=true;g_rumble.handleCount=1;
    g_rumble.stopping=false;g_rumble.running=false;events_remaining=0;maxqueue=0;
    clock_ns=1000000000ULL;
}
static void stress(bool active) {
    reset();active_triggers=active;
    events_remaining=360;
    event_time=clock_ns;
    inject();
    SwitchRumbleWorker(NULL);
    uint64_t last=event_time-8333333;
    assert(maxqueue<=4);
    assert(out[n-1].t-last<=205000000ULL);
    printf("PASS: 120 body+%s trigger batches/s, 3 s, peak queue %u\n",active?"active":"stop",maxqueue);
}
int main(void) {
    reset();
    PushRumbleFrameLocked(body,body,200,false,BODY);
    PushRumbleFrameLocked(zero,zero,0,true,TRIGGER);
    SwitchRumbleWorker(NULL);
    assert(n==3 && out[0].value.amp_low==body.amp_low);
    assert(out[1].t==1200000000ULL && out[1].value.amp_low==0);
    puts("PASS: redundant trigger stop leaves body active for 200 ms");
    reset();
    PushRumbleFrameLocked(body,body,200,false,BODY);
    PushRumbleFrameLocked(zero,zero,0,true,BODY);
    SwitchRumbleWorker(NULL);
    assert(out[0].value.amp_low>0 && out[1].value.amp_low==0 && out[1].t-out[0].t==5000000ULL);
    puts("PASS: body start+stop yields a 5 ms pulse");
    reset();
    PushRumbleFrameLocked(body,body,200,false,BODY);
    PushRumbleFrameLocked(trigger,trigger,50,false,TRIGGER);
    PushRumbleFrameLocked(zero,zero,0,true,BODY);
    SwitchRumbleWorker(NULL);
    assert(out[0].value.amp_low>0 && out[0].value.amp_high==trigger.amp_high);
    assert(out[1].value.amp_low==0 && out[1].value.amp_high==trigger.amp_high);
    assert(out[2].t==1050000000ULL && out[2].value.amp_high==0);
    puts("PASS: body stop does not cancel the trigger layer");
    reset();
    PushRumbleFrameLocked(body,body,200,false,BODY);
    PushRumbleFrameLocked(trigger,trigger,50,false,TRIGGER);
    PushRumbleFrameLocked(zero,zero,0,true,TRIGGER);
    SwitchRumbleWorker(NULL);
    assert(out[0].value.amp_high==trigger.amp_high && out[1].value.amp_high==body.amp_high);
    assert(out[1].t-out[0].t==5000000ULL && out[2].t==1200000000ULL);
    puts("PASS: trigger stop restores body amplitude");
    IHS_HIDRumbleState state={{-32,-64},{0,32}};
    HidVibrationValue hd=HdCurrentValue(&state);
    assert(fabsf(hd.amp_high-0.25f)<0.0001f && fabsf(hd.freq_high-640.f)<0.001f);
    puts("PASS: high-band amplitude uses amplitude, not frequency");
    reset();
    PushRumbleFrameLocked(body,body,200,false,BODY);
    clock_ns+=251000000ULL;
    SwitchRumbleWorker(NULL);
    assert(n==1 && out[0].value.amp_low==0);
    puts("PASS: stale pulse discarded without HID write");
    reset();
    PushRumbleFrameLocked(body,body,200,false,BODY);
    PushRumbleFrameLocked(trigger,trigger,200,false,TRIGGER);
    PushRumbleFrameLocked(zero,zero,0,true,RESET_ALL);
    SwitchRumbleWorker(NULL);
    assert(out[0].value.amp_low==0 && out[0].value.amp_high==0);
    puts("PASS: global reset silences both layers");
    stress(false);
    stress(true);
    return 0;
}
"""
with tempfile.TemporaryDirectory(prefix="switchlink-rumble-tests-") as temp:
    source = Path(temp) / "worker.c"
    exe = Path(temp) / "worker"
    source.write_text(prefix +
        section("#define RUMBLE_STEP_NS", "static void EnsureRumbleWorkerStarted") +
        section("static HidVibrationValue HdCurrentValue", "static int HdAmplitude") +
        section("static void PushRumbleFrameLocked", "static void EnqueueRumbleCmdLocked") + suffix)
    subprocess.run(["gcc", "-std=gnu11", "-O2", "-pthread", str(source), "-lm", "-o", str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
