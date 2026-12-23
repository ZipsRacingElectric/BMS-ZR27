#include "accumulator_sim.h"
#include "peripherals.h"
#include <math.h>
#include <stddef.h>

#define PROFILE_LIFETIME TIME_S2I (300)
#define NOMINAL_CELL_V 3.7f
#define NOMINAL_TEMP_C 25.0f
#define SIM_DIE_TEMP_C 25.0f

// Profile ownership and EEPROM validation -----------------------------------

// Only the monitoring thread writes the actual sensor objects. The shell
// prepares one fixed profile at a time under peripheralMutex.
static struct {
    float cells[CELL_COUNT], temperatures[TEMP_COUNT];
    systime_t started;
    SimStatus status;
} request;
// A setter or stop invalidates any cycle already in progress.
static uint32_t generation, sampledGeneration;

// Caller holds peripheralMutex. Do not interpret an invalid map.
static SimDiagnostics snapshot (void)
{
    SimDiagnostics d = { .state = physicalEeprom.state };
    if (d.state != MC24LC32_STATE_READY)
    {
        d.error = d.state == MC24LC32_STATE_INVALID ?
            "EEPROM INVALID. Expected map " EEPROM_MAP_STRING :
            "EEPROM not ready. Check read status.";
        return d;
    }
    d.ready = true;
    const eepromMap_t* map = physicalEepromMap;
    d.minV = map->cellVoltageMin;
    d.maxV = map->cellVoltageMax;
    d.minT = map->thermistorConfig.temperatureMin;
    d.maxT = map->thermistorConfig.temperatureMax;
    d.marginV = map->limpVoltageMargin;
    d.marginT = map->limpTempMargin;
    d.maxDie = map->ltcTemperatureMax;
    // rollingAverageCalculate returns the instantaneous value for n <= 1.
    d.averageCount = map->powerRollingAverageCount;
    return d;
}

static const char* validate (SimDiagnostics d)
{
    if (d.error)
        return d.error;
    if (!isfinite (d.marginV) || d.marginV < 0)
        return "limpVoltageMargin must be finite and nonnegative.";
    if (!isfinite (d.marginT) || d.marginT < 0)
        return "limpTempMargin must be finite and nonnegative.";
    if (!isfinite (d.minV) || !isfinite (d.maxV) ||
        d.minV < 0 || d.maxV > 6.54f || d.maxV <= d.minV)
        return "Check cellVoltageMin/Max. Simulator requires 0 <= min < max <= 6.54 V.";
    if (!isfinite (d.minT) || !isfinite (d.maxT) ||
        d.minT < -106 || d.maxT >= 150 || d.maxT <= d.minT)
        return "Check thermistor limits. Simulator requires -106 <= min < max < 150 C.";
    if (!isfinite (d.maxDie) || d.maxDie <= SIM_DIE_TEMP_C)
        return "ltcTemperatureMax must exceed the simulated 25 C die temperature.";
    if (d.minV + d.marginV + 0.001f >= d.maxV - 0.001f || d.maxV > 5.8f)
        return "Check healthy voltage window and pack CAN range.";
    if (d.minT + 0.1f >= d.maxT - d.marginT - 0.1f)
        return "No healthy temperature window after limp margin.";
    return NULL;
}

SimDiagnostics simDiagnostics (void)
{
    chMtxLock (&peripheralMutex);
    SimDiagnostics d = snapshot ();
    chMtxUnlock (&peripheralMutex);
    d.error = validate (d);
    return d;
}

// Profile construction ------------------------------------------------------

static float simClamp (float x, float lo, float hi)
{
    return x < lo ? lo : (x > hi ? hi : x);
}

static bool expired (systime_t now)
{
    return chTimeDiffX (request.started, now) >= PROFILE_LIFETIME;
}

// Guarantee both endpoints. A narrow band isolates a single low outlier.
// Separate arrays preserve the other profile across setter commands.
static void populate (float* values, unsigned count, int maximum, int minimum,
                      int band, uint32_t x)
{
    values[0] = minimum / 1000.0f;
    values[1] = maximum / 1000.0f;
    for (unsigned i = 2; i < count; ++i)
    {
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        int offset = (int)(x % (unsigned)(band + 1));
        values[i] = (maximum - offset) / 1000.0f;
    }
}

const char* simSet (bool temperature, int maximum, int minimum, int band)
{
    if (minimum > maximum)
        return "Minimum exceeds maximum.";
    // Keep all readings and the 140-cell pack representable in CAN frames.
    if (temperature ? (minimum < -106000 || maximum > 149900)
                    : (minimum < 0 || maximum > 5800))
        return temperature ? "Use -106 to 149.9 C." : "Use 0 to 5.800 V.";
    if (band < 0 || band > maximum - minimum)
        return "Band must be between zero and max minus min.";

    chMtxLock (&peripheralMutex);
    SimDiagnostics d = snapshot ();
    const char* error = validate (d);
    if (!error)
    {
        systime_t now = chVTGetSystemTimeX ();
        if (!request.status.active || expired (now))
        {
            float v = simClamp (NOMINAL_CELL_V, d.minV + d.marginV + 0.001f, d.maxV - 0.001f);
            float t = simClamp (NOMINAL_TEMP_C, d.minT + 0.1f, d.maxT - d.marginT - 0.1f);
            for (unsigned i = 0; i < CELL_COUNT; ++i)
                request.cells[i] = v;
            for (unsigned i = 0; i < TEMP_COUNT; ++i)
                request.temperatures[i] = t;
        }
        uint32_t seed = (now ^ (++generation * 2654435761u)) | 1u;
        populate (temperature ? request.temperatures : request.cells,
                  temperature ? TEMP_COUNT : CELL_COUNT, maximum, minimum, band, seed);
        request.started = now;
        request.status = (SimStatus) { .active = true };
    }
    chMtxUnlock (&peripheralMutex);
    return error;
}

void simStop (void)
{
    chMtxLock (&peripheralMutex);
    ++generation;
    request.status = (SimStatus) { 0 };
    chMtxUnlock (&peripheralMutex);
}

// All consumers check the same lifetime, even between vehicle cycles.
// Caller holds peripheralMutex. Requiring a new setter prevents reactivation.
static bool profileActive (void)
{
    if (request.status.active && (physicalEeprom.state != MC24LC32_STATE_READY ||
                                  expired (chVTGetSystemTimeX ())))
        request.status.active = false;
    return request.status.active;
}

SimStatus simStatus (void)
{
    chMtxLock (&peripheralMutex);
    profileActive ();
    SimStatus status = request.status;
    chMtxUnlock (&peripheralMutex);
    return status;
}

// Vehicle thread boundary ---------------------------------------------------
// Inject raw channels only. The BMS owns aggregation, thresholds and latches.
bool simSample (void)
{
    if (!profileActive ())
        return false;

    sampledGeneration = generation;
    for (unsigned i = 0; i < LTC_COUNT; ++i)
    {
        ltcs[i].dieTemperature = SIM_DIE_TEMP_C;
        for (unsigned j = 0; j < CELLS_PER_LTC; ++j)
            ltcs[i].cellVoltages[j] = request.cells[i * CELLS_PER_LTC + j];
        for (unsigned j = 0; j < TEMPS_PER_LTC; ++j)
        {
            thermistorSteinhartHartPulldown_t* t = &thermistors[i][j];
            t->temperature = request.temperatures[i * TEMPS_PER_LTC + j];
            t->undertemperatureFault = t->temperature < t->config->temperatureMin;
            t->overtemperatureFault = t->temperature > t->config->temperatureMax;
        }
    }
    return true;
}

void simPublish (void)
{
    chMtxLock (&peripheralMutex);
    // A stop or new setter can arrive while CAN is transmitting.
    if (generation == sampledGeneration && profileActive ())
        request.status = (SimStatus) {
            .active = true, .cycles = request.status.cycles + 1,
            .fault = bmsFault, .limp = limpModeState, .pack = packVoltage,
            .vMin = cellVoltageMin, .vMax = cellVoltageMax,
            .vAvg = cellVoltageAverage, .vDelta = cellDeltaMax, .vAvgDelta = cellDeltaAverage,
            .tMin = senseLineTempMin, .tMax = senseLineTempMax, .tAvg = senseLineTempAverage,
            .power = powerRollingAverage, .energy = energyDelivered,
            .iso = isospiFault, .selfTest = selfTestFault, .sense = senseLineFault,
            .uv = undervoltageFault, .ov = overvoltageFault, .ut = undertemperatureFault,
            .ot = overtemperatureFault, .imd = imdFault, .charging = charging,
            .balancing = balancing, .negativeIr = negativeIrEnabled, .positiveIr = positiveIrEnabled,
            .forceClosed = bmsForceClosed, .vehicle = shutdownVehicleClosed,
            .imdClosed = shutdownImdClosed, .bmsClosed = shutdownBmsClosed,
            .msd = shutdownMsdTsmsClosed, .blip = shutdownLoopBlip,
            .belowV = cellVoltageMin < physicalEepromMap->cellVoltageMin,
            .aboveV = cellVoltageMax > physicalEepromMap->cellVoltageMax,
            .belowT = senseLineTempMin < physicalEepromMap->thermistorConfig.temperatureMin,
            .aboveT = senseLineTempMax > physicalEepromMap->thermistorConfig.temperatureMax
        };
    chMtxUnlock (&peripheralMutex);
}
