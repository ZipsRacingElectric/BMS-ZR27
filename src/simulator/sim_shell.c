// SD1 shell for the isolated BMS bench. Keep parsing and printing here.
// Setters change input profiles only. Readouts operate on copies.
#include <math.h>
#include "ch.h"
#include "hal.h"
#include "shell.h"
#include "chprintf.h"
#include "accumulator_sim.h"

static void usage (BaseSequentialStream* out)
{
    chprintf (out, "\r\nBMS-ZR27 | ISOLATED CAN BENCH ONLY | No HV or charger\r\n"
        "Shutdown open, positive IR off. No physical cell monitoring.\r\n"
        "voltage   Max, min, band below max (V)   e.g. voltage 3.70 2.40 0.02\r\n"
        "temp      Max, min, band below max (C)   e.g. temp 30 24 3\r\n"
        "Omit arguments for prompts. Each setter starts a 5-minute timer.\r\n"
        "Channel 0 = min, 1 = max, others within band. Latches persist.\r\n"
        "diag      Inspect EEPROM and healthy limits (read only)\r\n"
        "monitor   Show measurements, input limits and BMS flags\r\n"
        "emeter    CAN2 startup and TX counters (0x60D, 500 kbit/s, 100 ms)\r\n"
        "          Try temp 25 25 0. Negative temperatures suppress CAN2 TX.\r\n"
        "stop      Stop simulated telemetry\r\n"
        "help      List shell commands\r\n"
        "guide     Repeat this page\r\n");
}

// Parse decimal values directly into thousandths. No libc float parser.
static bool parseValue (const char* text, int* result)
{
    bool negative = *text == '-';
    if (negative || *text == '+')
        ++text;
    int value = 0, digits = 0;
    while (*text >= '0' && *text <= '9')
    {
        value = value * 10 + (*text++ - '0');
        if (value > 256)
            return false;
        ++digits;
    }
    value *= 1000;
    if (*text == '.')
    {
        ++text;
        for (int scale = 100; scale && *text >= '0' && *text <= '9'; scale /= 10)
        {
            value += (*text++ - '0') * scale;
            ++digits;
        }
    }
    if (!digits || *text)
        return false;
    *result = negative ? -value : value;
    return true;
}

// Interactive mode reads SD1 directly. Escape or Ctrl-C cancels the edit.
// EOF or a serial error also stops the current profile.
static bool prompt (BaseSequentialStream* out, const char* label, int* result)
{
    char line[12];
    unsigned n = 0;
    bool overflow = false;
    chprintf (out, "%s", label);
    while (true)
    {
        int c = sdGet (&SD1);
        if (c < 0 || c == 3 || c == 4 || c == 27)
        {
            if (c == 4 || c < 0)
                simStop ();
            return false;
        }
        if (c == '\n')
            continue;
        if (c == '\r')
            break;
        if (c == 8 || c == 127)
        {
            if (n)
            {
                --n;
                chprintf (out, "\b \b");
            }
            continue;
        }
        if (n == sizeof line - 1)
            overflow = true;
        else
        {
            line[n++] = (char)c;
            chprintf (out, "%c", c);
        }
    }
    chprintf (out, "\r\n");
    line[n] = 0;
    return !overflow && parseValue (line, result);
}

#define COMMAND(name) static void name (BaseSequentialStream* out, int argc, char* argv[])

static void showValue (BaseSequentialStream* out, const char* name, float value)
{
    // Avoid passing NaNs or huge corrupt values to embedded float formatting.
    if (!isfinite (value) || value < -1000000 || value > 1000000)
        chprintf (out, "%s = invalid or out of range\r\n", name);
    else
        chprintf (out, "%s = %.4f\r\n", name, value);
}

// CAN driver acceptance does not establish that the emulator decoded a frame.
COMMAND (showEmeter)
{
    (void) argc;
    (void) argv;
    SimEmeterStatus tx = simEmeterStatus ();
    SimStatus s = simStatus ();
    chprintf (out, "CAN2 0x60D | 500 kbit/s | 100 ms | %s\r\n",
              tx.started ? "worker started" : "CAN2 init failed, standby");
    chprintf (out, "Since boot | queued %u | send failures %u | invalid samples %u\r\n",
              tx.queued, tx.failed, tx.invalid);
    if (!s.active)
        chprintf (out, "Idle. Try temp 25 25 0.\r\n");
    else if (!s.cycles)
        chprintf (out, "Waiting for first complete vehicle cycle.\r\n");
    else if (s.tMin < 0.0f)
        chprintf (out, "TX suppressed. Unsigned E-Meter fields cannot encode negative C.\r\n");
    else
        chprintf (out, "Profile max %.2f min %.2f avg %.2f C. Verify emulator count.\r\n",
                  s.tMax, s.tMin, s.tAvg);
}

COMMAND (diag)
{
    (void) argc;
    (void) argv;
    SimDiagnostics d = simDiagnostics ();
    chprintf (out, "EEPROM state %u (0 failed, 1 invalid, 3 ready)\r\n", d.state);
    if (d.ready)
    {
        showValue (out, "cellVoltageMin", d.minV);
        showValue (out, "cellVoltageMax", d.maxV);
        showValue (out, "limpVoltageMargin", d.marginV);
        showValue (out, "temperatureMin", d.minT);
        showValue (out, "temperatureMax", d.maxT);
        showValue (out, "limpTempMargin", d.marginT);
        showValue (out, "ltcTemperatureMax", d.maxDie);
        chprintf (out, "powerRollingAverageCount = %u\r\n", d.averageCount);
    }
    chprintf (out, "%s\r\n", d.error ? d.error : "Healthy limits OK.");
}

static void setProfile (BaseSequentialStream* out, int argc, char* argv[], bool temperature)
{
    int maximum, minimum, band;
    bool ok;
    if (argc == 0)
    {
        chprintf (out, "All entries in %s. Up to 3 decimal places.\r\n",
                  temperature ? "degrees C" : "volts");
        ok = prompt (out, "Maximum: ", &maximum) &&
             prompt (out, "Minimum: ", &minimum) &&
             prompt (out, "Random band below maximum: ", &band);
    }
    else
    {
        ok = argc == 3 && parseValue (argv[0], &maximum) &&
             parseValue (argv[1], &minimum) && parseValue (argv[2], &band);
    }
    if (!ok)
    {
        chprintf (out, "\r\nCancelled or invalid. Use %s MAX MIN BAND (up to 3 decimals).\r\n",
                  temperature ? "temp" : "voltage");
        return;
    }
    const char* error = simSet (temperature, maximum, minimum, band);
    if (error)
        chprintf (out, "Rejected. %s\r\n", error);
    else
        chprintf (out, "%s updated. Run monitor after the BMS debounce interval.\r\n",
                  temperature ? "Temperature" : "Voltage");
}

COMMAND (setVoltage)
{
    setProfile (out, argc, argv, false);
}

COMMAND (setTemperature)
{
    setProfile (out, argc, argv, true);
}

static const char* flag (bool value)
{
    return value ? "YES" : "no ";
}

COMMAND (monitor)
{
    (void) argc;
    (void) argv;
    SimStatus s = simStatus ();
    if (!s.active)
    {
        chprintf (out, "Idle. Use voltage or temp. Stop does not clear latches.\r\n");
        return;
    }
    if (!s.cycles)
    {
        chprintf (out, "Waiting for first complete cycle. Repeat monitor.\r\n");
        return;
    }
    static const char* const modes[] = { "OFF", "VOLTAGE", "TEMP", "BOTH" };
    chprintf (out, "\r\nBENCH | Cycle %u | Pack %.2f V | BMS fault %s | Limp %s\r\n",
              s.cycles, s.pack, flag (s.fault), s.limp < 4 ? modes[s.limp] : "UNKNOWN");
    chprintf (out, "Cells V    min %.3f   max %.3f   avg %.3f   delta %.3f\r\n",
              s.vMin, s.vMax, s.vAvg, s.vDelta);
    chprintf (out, "Temps C    min %.3f   max %.3f   avg %.3f   delta %.3f\r\n",
              s.tMin, s.tMax, s.tAvg, s.tMax - s.tMin);
    chprintf (out, "Cell avg minus min %.3f V\r\n", s.vAvgDelta);
    chprintf (out, "\r\nCondition           Outside limit now    BMS flag\r\n"
                   "Undervoltage        %s                  %s\r\n"
                   "Overvoltage         %s                  %s\r\n"
                   "Undertemperature    %s                  %s\r\n"
                   "Overtemperature     %s                  %s\r\n",
              flag (s.belowV), flag (s.uv), flag (s.aboveV), flag (s.ov),
              flag (s.belowT), flag (s.ut), flag (s.aboveT), flag (s.ot));
    chprintf (out, "Other flags | isoSPI %s | self-test %s | sense line %s | IMD %s\r\n",
              flag (s.iso), flag (s.selfTest), flag (s.sense), flag (s.imd));
    chprintf (out, "Closed | vehicle %s | IMD %s | BMS %s | MSD/TSMS %s | blip %s\r\n",
              flag (s.vehicle), flag (s.imdClosed), flag (s.bmsClosed), flag (s.msd), flag (s.blip));
    chprintf (out, "Logic | charge %s | balance %s | IR- %s | IR+ %s | force closed %s\r\n",
              flag (s.charging), flag (s.balancing), flag (s.negativeIr),
              flag (s.positiveIr), flag (s.forceClosed));
    showValue (out, "Rolling power (W)", s.power);
    showValue (out, "Energy since boot (kWh)", s.energy);
    chprintf (out, "Hardware held open. Returning inputs to nominal preserves latched flags.\r\n");
}

COMMAND (stop)
{
    (void) argc;
    (void) argv;
    simStop ();
    chprintf (out, "Stopping after any current cycle. Outputs remain inhibited.\r\n");
}

COMMAND (guide)
{
    (void) argc;
    (void) argv;
    usage (out);
}

static const ShellCommand commands[] = {
    { "voltage", setVoltage },
    { "temp",    setTemperature },
    { "monitor", monitor },
    { "emeter",  showEmeter },
    { "stop",    stop },
    { "diag",    diag },
    { "guide",   guide },
    { NULL, NULL }
};
static ShellConfig config = {
    .sc_channel = (BaseSequentialStream*) &SD1,
    .sc_commands = commands
};
static THD_WORKING_AREA (shellWa, 3072);
static THD_WORKING_AREA (managerWa, 1024);

// Restart after logout. Waiting for exit before reusing shellWa also gives
// us one place to invalidate the session's profile on disconnect via Ctrl-D.
static void manageShell (void* arg)
{
    (void) arg;
    while (true)
    {
        usage (config.sc_channel);
        thread_t* shell = chThdCreateStatic (shellWa, sizeof shellWa, LOWPRIO, shellThread, &config);
        chThdWait (shell);
        simStop ();
    }
}

void simShellStart (void)
{
    static const SerialConfig serial = { .speed = 115200U };
    sdStart (&SD1, &serial);
    shellInit ();
    chThdCreateStatic (managerWa, sizeof managerWa, LOWPRIO, manageShell, NULL);
}
