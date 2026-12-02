#include <assert.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include "passcode_trace.h"
static uintptr_t native[2+0x800/4];
static uintptr_t *object;
static uintptr_t view_native[2+0x800/4];
static uintptr_t *view_object;
static unsigned draws;
static unsigned calls, records;
static int expect_restored;
static uint64_t method(void *self, uintptr_t arg)
{
    assert(self == &object && arg == 0x1234);
    if (expect_restored) assert(object == native+2);
    ++calls;
    return UINT64_C(0x123456789abcdef0);
}
static void sink(const char *phase, void *self, uintptr_t arg)
{
    assert(phase && (self == &object || self == &view_object) && arg == 0x1234);
    ++records;
}
static uint64_t dispatch(void *self, uintptr_t name, uintptr_t message)
{
    assert(self == &object && name == 0x1234 && message == 0x5678);
    return UINT64_C(0xfedcba9876543210);
}
static void paint(void *self, void *model, const void *rect)
{
    assert(self == &view_object && view_object == view_native+2);
    assert((uintptr_t)model == 0x1234 && (uintptr_t)rect == 0x5678);
    ++draws;
}
int main(void)
{
    native[0]=0xfffffff0;native[1]=0xabcdef;
    for(unsigned i=2;i<sizeof(native)/sizeof(*native);++i) native[i]=(uintptr_t)method;
    native[2+0x190/4]=(uintptr_t)dispatch;
    object=native+2;
    assert(!passcode_trace_install(0,sink));
    assert(passcode_trace_install(&object,sink));
    assert(!passcode_trace_install(&object,sink));
    assert(object[-2]==native[0] && object[-1]==native[1]);
    assert(((uint64_t(*)(void*,uintptr_t,uintptr_t))object[0x190/4])(&object,0x1234,0x5678)==UINT64_C(0xfedcba9876543210));
    for (unsigned i=2;i<sizeof(view_native)/sizeof(*view_native);++i)
        view_native[i]=(uintptr_t)method;
    view_native[0]=0;view_native[1]=0x7777;
    view_native[2+0xbc/4]=(uintptr_t)paint;
    view_object=view_native+2;
    assert(passcode_trace_watch_view(&view_object));
    assert(view_object[-1]==0x7777);
    ((void(*)(void*,void*,const void*))view_object[0xbc/4])(&view_object,(void*)0x1234,(void*)0x5678);
    assert(draws==1 && view_object==view_native+2);
    assert(passcode_trace_watch_view(&view_object));
    unsigned slots[]={0x40/4,0x10c/4,0x110/4};
    for(unsigned i=0;i<3;++i) {
        expect_restored=i==2;
        assert(((uint64_t(*)(void*,uintptr_t))object[slots[i]])(&object,0x1234)==UINT64_C(0x123456789abcdef0));
    }
    assert(object==native+2 && view_object==view_native+2 && calls==3 && records==10);
    assert(passcode_trace_install(&object,sink));
    expect_restored=1;
    ((uint64_t(*)(void*,uintptr_t))object[1])(&object,0x1234);
    assert(object==native+2 && calls==4 && records==12);
    puts("Passcode trace: argument/return forwarding, RTTI, hide/destruction restoration, and one-shot draw forwarding passed");
}
