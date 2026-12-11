/*
 * t14fan: a small thinkfan-style fan controller for a ThinkPad hackintosh.
 *
 * Reads the CPU temperature from the SMC (VirtualSMC's SMCProcessor keys) and
 * sets the ThinkPad fan level through YogaSMC (ThinkVPC "FanSpeed" property,
 * which writes EC register 0x2F). Needs SSDT-ECRW so YogaSMC has EC write access.
 *
 * Levels (like thinkfan): each line is "LEVEL LOW HIGH". The fan moves up one
 * step when the temperature goes above HIGH of the current step, and down one
 * step when it falls below LOW. LEVEL is 0-7, "auto" (EC curve) or "full".
 *
 * Safety: the EC keeps a manual level until told otherwise, so t14fan hands the
 * fan back to "auto" when it exits (SIGTERM/SIGINT/SIGHUP), before system sleep,
 * when the temperature can't be read, and above the panic temperature.
 *
 * Usage:  t14fan [-c config] [-i seconds] [-v]   run the controller
 *         t14fan status                           print temperature and fan
 *         t14fan set auto|full|0..7               set once and exit (for tests)
 */
#include <IOKit/IOKitLib.h>
#include <IOKit/pwr_mgt/IOPMLib.h>
#include <IOKit/IOMessage.h>
#include <CoreFoundation/CoreFoundation.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <syslog.h>
#include <unistd.h>

#define LEVEL_AUTO 0x80
#define LEVEL_FULL 0x40
#define MAX_STEPS 16
#define PANIC_TEMP 90.0

/* ---------- SMC access (same layout as Apple's AppleSMC user client) ---------- */
typedef struct { char major, minor, build, reserved; UInt16 release; } SMCVers;
typedef struct { UInt16 version, length; UInt32 cpuPLimit, gpuPLimit, memPLimit; } SMCPLimit;
typedef struct { UInt32 dataSize, dataType; char dataAttributes; } SMCKeyInfo;
typedef struct {
    UInt32 key; SMCVers vers; SMCPLimit pLimitData; SMCKeyInfo keyInfo;
    char result, status, data8; UInt32 data32; unsigned char bytes[32];
} SMCKeyData;

static io_connect_t smc;

static UInt32 fourcc(const char *s) { return ((UInt32)s[0] << 24) | ((UInt32)s[1] << 16) | ((UInt32)s[2] << 8) | (UInt32)s[3]; }

static int smc_open(void) {
    io_service_t svc = IOServiceGetMatchingService(kIOMainPortDefault, IOServiceMatching("AppleSMC"));
    if (!svc) return -1;
    kern_return_t kr = IOServiceOpen(svc, mach_task_self(), 0, &smc);
    IOObjectRelease(svc);
    return kr == KERN_SUCCESS ? 0 : -1;
}

static int smc_call(SMCKeyData *in, SMCKeyData *out) {
    size_t outSize = sizeof(*out);
    return IOConnectCallStructMethod(smc, 2, in, sizeof(*in), out, &outSize) == KERN_SUCCESS ? 0 : -1;
}

/* Read a temperature key; returns 1 and sets *t on success. */
static int smc_temp(const char *key, double *t) {
    SMCKeyData in = {0}, out = {0};
    in.key = fourcc(key);
    in.data8 = 9; /* read key info */
    if (smc_call(&in, &out) || out.result) return 0;
    SMCKeyInfo info = out.keyInfo;
    memset(&in, 0, sizeof(in)); memset(&out, 0, sizeof(out));
    in.key = fourcc(key);
    in.keyInfo.dataSize = info.dataSize;
    in.data8 = 5; /* read bytes */
    if (smc_call(&in, &out) || out.result) return 0;
    if (info.dataType == fourcc("sp78") && info.dataSize == 2) {
        *t = (double)(signed char)out.bytes[0] + out.bytes[1] / 256.0;
    } else if (info.dataType == fourcc("flt ") && info.dataSize == 4) {
        float f; memcpy(&f, out.bytes, 4); *t = f;
    } else if (info.dataType == fourcc("ui8 ") && info.dataSize == 1) {
        *t = out.bytes[0];
    } else return 0;
    return *t > 0 && *t < 130;
}

static int smc_fan_rpm(int *rpm) {
    SMCKeyData in = {0}, out = {0};
    in.key = fourcc("F0Ac"); in.data8 = 9;
    if (smc_call(&in, &out) || out.result) return 0;
    SMCKeyInfo info = out.keyInfo;
    memset(&in, 0, sizeof(in)); memset(&out, 0, sizeof(out));
    in.key = fourcc("F0Ac"); in.keyInfo.dataSize = info.dataSize; in.data8 = 5;
    if (smc_call(&in, &out) || out.result) return 0;
    if (info.dataType == fourcc("fpe2")) *rpm = ((out.bytes[0] << 8) | out.bytes[1]) >> 2;
    else if (info.dataType == fourcc("flt ")) { float f; memcpy(&f, out.bytes, 4); *rpm = (int)f; }
    else return 0;
    return 1;
}

/* CPU temperature = highest of the package/core keys VirtualSMC publishes. */
static const char *temp_keys[] = {"TC0P", "TCXC", "TC0D", "TC0E", "TC0F", "TC0C", "TC1C", "TC2C", "TC3C", "TC4C", "TC5C", "TC6C", "TC7C"};

static int cpu_temp(double *t) {
    int found = 0; double best = 0, v;
    for (size_t i = 0; i < sizeof(temp_keys) / sizeof(*temp_keys); i++)
        if (smc_temp(temp_keys[i], &v)) { if (!found || v > best) best = v; found = 1; }
    if (found) *t = best;
    return found;
}

/* ---------- Fan level through YogaSMC ---------- */
static int set_level(int level) {
    io_service_t vpc = IOServiceGetMatchingService(kIOMainPortDefault, IOServiceMatching("ThinkVPC"));
    if (!vpc) return -1;
    int v = level;
    CFNumberRef num = CFNumberCreate(NULL, kCFNumberIntType, &v);
    kern_return_t kr = IORegistryEntrySetCFProperty(vpc, CFSTR("FanSpeed"), num);
    CFRelease(num);
    IOObjectRelease(vpc);
    return kr == KERN_SUCCESS ? 0 : -1;
}

static const char *level_name(int level) {
    static char buf[8];
    if (level == LEVEL_AUTO) return "auto";
    if (level == LEVEL_FULL) return "full";
    snprintf(buf, sizeof(buf), "%d", level);
    return buf;
}

static int parse_level(const char *s) {
    if (!strcmp(s, "auto")) return LEVEL_AUTO;
    if (!strcmp(s, "full")) return LEVEL_FULL;
    char *end; long l = strtol(s, &end, 10);
    return (*end || l < 0 || l > 7) ? -1 : (int)l;
}

/* ---------- Curve ---------- */
typedef struct { int level; double low, high; } Step;
static Step steps[MAX_STEPS] = {
    {0,  0, 50},
    {1, 45, 58},
    {2, 53, 64},
    {3, 59, 70},
    {5, 65, 76},
    {7, 71, 84},
    {LEVEL_AUTO, 79, 999},
};
static int nsteps = 7;

static int load_config(const char *path) {
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    char line[256], lv[16]; double lo, hi; int n = 0;
    while (fgets(line, sizeof(line), f) && n < MAX_STEPS) {
        if (line[0] == '#' || line[0] == '\n') continue;
        if (sscanf(line, "%15s %lf %lf", lv, &lo, &hi) != 3) continue;
        int l = parse_level(lv);
        if (l < 0 || lo > hi) { fprintf(stderr, "bad config line: %s", line); fclose(f); return -1; }
        steps[n++] = (Step){l, lo, hi};
    }
    fclose(f);
    if (n == 0) return -1;
    nsteps = n;
    return 1;
}

/* ---------- Main loop with sleep/wake and signal handling ---------- */
static volatile sig_atomic_t stop;
static volatile int sleeping;
static io_connect_t pmRoot;

static void on_signal(int sig) { (void)sig; stop = 1; }

static void on_power(void *ref, io_service_t svc, natural_t msg, void *arg) {
    (void)ref; (void)svc;
    switch (msg) {
    case kIOMessageCanSystemSleep:
        IOAllowPowerChange(pmRoot, (long)arg); break;
    case kIOMessageSystemWillSleep:
        set_level(LEVEL_AUTO); sleeping = 1;
        syslog(LOG_NOTICE, "system sleep: fan back to auto");
        IOAllowPowerChange(pmRoot, (long)arg); break;
    case kIOMessageSystemHasPoweredOn:
        sleeping = 0; syslog(LOG_NOTICE, "system wake: curve resumes"); break;
    }
}

int main(int argc, char **argv) {
    const char *cfg = "/usr/local/etc/t14fan.conf";
    int interval = 2, verbose = 0;

    if (smc_open()) { fprintf(stderr, "cannot open AppleSMC\n"); return 1; }

    if (argc >= 2 && !strcmp(argv[1], "status")) {
        double t; int rpm;
        for (size_t i = 0; i < sizeof(temp_keys) / sizeof(*temp_keys); i++)
            if (smc_temp(temp_keys[i], &t)) printf("%s %.1f C\n", temp_keys[i], t);
        if (smc_fan_rpm(&rpm)) printf("F0Ac %d rpm\n", rpm); else printf("F0Ac not available\n");
        return 0;
    }
    if (argc == 3 && !strcmp(argv[1], "set")) {
        int l = parse_level(argv[2]);
        if (l < 0) { fprintf(stderr, "level: auto, full or 0-7\n"); return 2; }
        if (set_level(l)) { fprintf(stderr, "YogaSMC ThinkVPC not found or write refused\n"); return 1; }
        printf("fan set to %s\n", level_name(l));
        return 0;
    }

    int opt;
    while ((opt = getopt(argc, argv, "c:i:v")) != -1) {
        if (opt == 'c') cfg = optarg;
        else if (opt == 'i') interval = atoi(optarg) > 0 ? atoi(optarg) : 2;
        else if (opt == 'v') verbose = 1;
        else { fprintf(stderr, "usage: t14fan [-c config] [-i seconds] [-v] | status | set LEVEL\n"); return 2; }
    }
    if (load_config(cfg) < 0) { fprintf(stderr, "invalid config %s\n", cfg); return 2; }

    openlog("t14fan", LOG_PID, LOG_DAEMON);
    signal(SIGTERM, on_signal); signal(SIGINT, on_signal); signal(SIGHUP, on_signal);

    IONotificationPortRef port; io_object_t notifier;
    pmRoot = IORegisterForSystemPower(NULL, &port, on_power, &notifier);
    if (pmRoot) CFRunLoopAddSource(CFRunLoopGetCurrent(), IONotificationPortGetRunLoopSource(port), kCFRunLoopDefaultMode);

    /* Start from the step that fits the current temperature. */
    double t = 0;
    int cur = nsteps - 1, applied = -1;
    if (cpu_temp(&t)) { cur = 0; while (cur < nsteps - 1 && t > steps[cur].high) cur++; }
    syslog(LOG_NOTICE, "started: %d steps, %.1f C, step %d", nsteps, t, cur);

    while (!stop) {
        CFRunLoopRunInMode(kCFRunLoopDefaultMode, interval, false);
        if (stop) break;
        if (sleeping) { applied = -1; continue; }
        int want;
        if (!cpu_temp(&t)) {
            want = LEVEL_AUTO;
            if (applied != LEVEL_AUTO) syslog(LOG_WARNING, "temperature unreadable: fan to auto");
        } else if (t >= PANIC_TEMP) {
            want = LEVEL_AUTO; cur = nsteps - 1;
        } else {
            while (cur < nsteps - 1 && t > steps[cur].high) cur++;
            while (cur > 0 && t < steps[cur].low) cur--;
            want = steps[cur].level;
        }
        if (want != applied) {
            if (set_level(want) == 0) {
                if (verbose) syslog(LOG_NOTICE, "%.1f C -> fan %s", t, level_name(want));
                applied = want;
            } else {
                syslog(LOG_ERR, "fan write refused (YogaSMC EC write access?)");
                applied = -1;
            }
        }
    }
    set_level(LEVEL_AUTO);
    syslog(LOG_NOTICE, "stopped: fan back to auto");
    return 0;
}
