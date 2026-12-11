/*
 * t14kbl - keyboard backlight on input, off after a timeout (ThinkPad T14 Gen 2, macOS)
 *
 * Input detection: HIDIdleTime from IOHIDSystem. macOS resets it on any HID
 * event (internal keyboard, trackpad, external keyboard/mouse), so no event
 * tap or Accessibility permission is needed and it works from a root daemon.
 *
 * Backlight control: YogaSMC ThinkVPC "BacklightLevel" property (0-2), which
 * YogaSMC turns into the ACPI HKEY MLCS call.
 *
 * Behaviour:
 *   - idle < timeout and lid open  -> backlight at LEVEL
 *   - idle >= timeout or lid shut  -> backlight off
 *   - only writes on a change, so Fn+Space still works while the light is on
 *     (the next timeout turns it off, the next input brings LEVEL back)
 *   - while lit it sleeps until the timeout would expire; while dark it polls
 *     HIDIdleTime every POLL ms (one IORegistry read, no measurable cost)
 *
 * Build: clang -O2 -Wall -o t14kbl t14kbl.c -framework IOKit -framework CoreFoundation
 * Usage: t14kbl [-l level] [-t seconds] [-p ms] [-v] | status | set LEVEL
 */
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOKitLib.h>
#include <IOKit/IOMessage.h>
#include <IOKit/pwr_mgt/IOPMLib.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <syslog.h>
#include <unistd.h>

static io_service_t hid, vpc, pmrd;

static io_service_t service(const char *name) {
    return IOServiceGetMatchingService(kIOMainPortDefault, IOServiceMatching(name));
}

static int open_services(void) {
    if (!hid) hid = service("IOHIDSystem");
    if (!vpc) vpc = service("ThinkVPC");
    if (!pmrd) pmrd = service("IOPMrootDomain");
    return hid && vpc ? 0 : -1;
}

/* Nanoseconds since the last HID event, or -1. */
static long long idle_ns(void) {
    CFTypeRef p = IORegistryEntryCreateCFProperty(hid, CFSTR("HIDIdleTime"), kCFAllocatorDefault, 0);
    long long ns = -1;
    if (!p) return -1;
    if (CFGetTypeID(p) == CFNumberGetTypeID())
        CFNumberGetValue(p, kCFNumberSInt64Type, &ns);
    else if (CFGetTypeID(p) == CFDataGetTypeID() && CFDataGetLength(p) == sizeof(ns))
        CFDataGetBytes(p, CFRangeMake(0, sizeof(ns)), (UInt8 *)&ns);
    CFRelease(p);
    return ns;
}

static int lid_closed(void) {
    if (!pmrd) return 0;
    CFTypeRef p = IORegistryEntryCreateCFProperty(pmrd, CFSTR("AppleClamshellState"), kCFAllocatorDefault, 0);
    int closed = p && CFGetTypeID(p) == CFBooleanGetTypeID() && CFBooleanGetValue(p);
    if (p) CFRelease(p);
    return closed;
}

static int get_level(void) {
    CFTypeRef p = IORegistryEntryCreateCFProperty(vpc, CFSTR("BacklightLevel"), kCFAllocatorDefault, 0);
    int v = -1;
    if (p && CFGetTypeID(p) == CFNumberGetTypeID()) CFNumberGetValue(p, kCFNumberIntType, &v);
    if (p) CFRelease(p);
    return v;
}

static int set_level(int level) {
    CFNumberRef n = CFNumberCreate(kCFAllocatorDefault, kCFNumberIntType, &level);
    kern_return_t kr = IORegistryEntrySetCFProperty(vpc, CFSTR("BacklightLevel"), n);
    CFRelease(n);
    return kr == KERN_SUCCESS ? 0 : -1;
}

/* ---------- Main loop with sleep/wake and signal handling ---------- */
static volatile sig_atomic_t stop;
static int sleeping;
static io_connect_t pmRoot;

static void on_signal(int sig) { (void)sig; stop = 1; CFRunLoopStop(CFRunLoopGetMain()); }

static void on_power(void *ref, io_service_t svc, natural_t msg, void *arg) {
    (void)svc;
    int *lit = ref;
    switch (msg) {
    case kIOMessageCanSystemSleep:
        IOAllowPowerChange(pmRoot, (long)arg); break;
    case kIOMessageSystemWillSleep:
        set_level(0); *lit = -1; sleeping = 1;
        IOAllowPowerChange(pmRoot, (long)arg); break;
    case kIOMessageSystemHasPoweredOn:
        sleeping = 0; *lit = -1; break;
    }
}

int main(int argc, char **argv) {
    int level = 2, timeout = 10, poll_ms = 200, verbose = 0;

    if (open_services()) {
        fprintf(stderr, "%s not found\n", hid ? "YogaSMC ThinkVPC" : "IOHIDSystem");
        return 1;
    }

    if (argc >= 2 && !strcmp(argv[1], "status")) {
        printf("idle %.1f s, backlight %d, lid %s\n", idle_ns() / 1e9, get_level(), lid_closed() ? "closed" : "open");
        return 0;
    }
    if (argc == 3 && !strcmp(argv[1], "set")) {
        int l = atoi(argv[2]);
        if (l < 0 || l > 2) { fprintf(stderr, "level: 0-2\n"); return 2; }
        if (set_level(l)) { fprintf(stderr, "write refused\n"); return 1; }
        printf("backlight %d\n", get_level());
        return 0;
    }

    int opt;
    while ((opt = getopt(argc, argv, "l:t:p:v")) != -1) {
        if (opt == 'l') level = atoi(optarg);
        else if (opt == 't') timeout = atoi(optarg);
        else if (opt == 'p') poll_ms = atoi(optarg);
        else if (opt == 'v') verbose = 1;
        else { fprintf(stderr, "usage: t14kbl [-l 1-2] [-t seconds] [-p ms] [-v] | status | set 0-2\n"); return 2; }
    }
    if (level < 1 || level > 2 || timeout < 1 || poll_ms < 50 || poll_ms > 5000) {
        fprintf(stderr, "invalid option: level 1-2, timeout >= 1 s, poll 50-5000 ms\n");
        return 2;
    }

    openlog("t14kbl", LOG_PID, LOG_DAEMON);
    signal(SIGTERM, on_signal); signal(SIGINT, on_signal); signal(SIGHUP, on_signal);

    int lit = -1; /* -1 = unknown, write on the next pass */
    IONotificationPortRef port; io_object_t notifier;
    pmRoot = IORegisterForSystemPower(&lit, &port, on_power, &notifier);
    if (pmRoot) CFRunLoopAddSource(CFRunLoopGetCurrent(), IONotificationPortGetRunLoopSource(port), kCFRunLoopDefaultMode);

    syslog(LOG_NOTICE, "started: level %d, timeout %d s, poll %d ms", level, timeout, poll_ms);
    const long long tmo_ns = (long long)timeout * 1000000000LL;

    while (!stop) {
        double wait = poll_ms / 1000.0;
        if (!sleeping) {
            long long idle = idle_ns();
            int want = idle >= 0 && idle < tmo_ns && !lid_closed();
            if (want != lit) {
                if (set_level(want ? level : 0) == 0) {
                    if (verbose) syslog(LOG_NOTICE, "%s (idle %.1f s)", want ? "on" : "off", idle / 1e9);
                    lit = want;
                } else {
                    syslog(LOG_ERR, "backlight write refused");
                }
            }
            /* While lit, nothing can change before the timeout runs out,
             * except the lid: cap the wait at 1 s so a closed lid is seen fast. */
            if (lit == 1 && idle >= 0) {
                double left = (tmo_ns - idle) / 1e9 + 0.05;
                wait = left > 1.0 ? 1.0 : (left > wait ? left : wait);
            }
        }
        CFRunLoopRunInMode(kCFRunLoopDefaultMode, wait, false);
    }
    syslog(LOG_NOTICE, "stopped");
    return 0;
}
