// Header
#include "emeter_thread.h"

// Includes
#include "can_emeter.h"
#include "peripherals.h"
#ifdef BMS_SIM
#include "simulator/accumulator_sim.h"
#endif

// Constants ------------------------------------------------------------------------------------------------------------------

#define EMETER_PERIOD           TIME_MS2I (100)
#define EMETER_TX_TIMEOUT       TIME_MS2I (5)

// Globals --------------------------------------------------------------------------------------------------------------------

#ifdef BMS_SIM
// Allow room for a full SimStatus snapshot and the encoder call.
static THD_WORKING_AREA (emeterThreadWa, 1024);
#else
static THD_WORKING_AREA (emeterThreadWa, 512);
#endif

// Functions ------------------------------------------------------------------------------------------------------------------

#ifdef BMS_SIM
// Single TX writer. Protect the shell's snapshot with the existing mutex.
static SimEmeterStatus tx;

SimEmeterStatus simEmeterStatus (void)
{
    chMtxLock (&peripheralMutex);
    SimEmeterStatus copy = tx;
    chMtxUnlock (&peripheralMutex);
    return copy;
}
#endif

static void emeterTransmitTemperatures (void)
{
#ifdef BMS_SIM
    // Use the same completed cycle as monitor. A setter resets cycles until
    // the vehicle worker publishes the replacement profile.
    SimStatus sample = simStatus ();
    if (!sample.active || !sample.cycles)
        return;

    float minimum = sample.tMin;
    float maximum = sample.tMax;
    float average = sample.tAvg;
#else
    // Production continues to read the live accumulator.
    chMtxLock (&peripheralMutex);

    float minimum = senseLineTempMin;
    float maximum = senseLineTempMax;
    float average = senseLineTempAverage;

    chMtxUnlock (&peripheralMutex);

#endif
    // Verify temperatures can be encoded as unsigned 16-bit values.
    if (!(minimum >= 0.0f && maximum <= 6553.5f &&
        average >= 0.0f && average <= 6553.5f &&
        minimum <= maximum))
    {
#ifdef BMS_SIM
        chMtxLock (&peripheralMutex);
        ++tx.invalid;
        chMtxUnlock (&peripheralMutex);
#endif
        return;
    }

    // The shared encoder owns the CAN ID, scaling and wire order.
    msg_t result = emeterSendTemperatures (&emeter, minimum, maximum, average, EMETER_TX_TIMEOUT);
#ifdef BMS_SIM
    chMtxLock (&peripheralMutex);
    if (result == MSG_OK)
        ++tx.queued;
    else
        ++tx.failed;
    chMtxUnlock (&peripheralMutex);
#else
    (void) result;
#endif
}

// Thread ---------------------------------------------------------------------------------------------------------------------

static void emeterThread (void* arg)
{
    (void) arg;

    chRegSetThreadName ("emeter_tx");

    while (true)
    {
        systime_t start = chVTGetSystemTimeX ();

        emeterTransmitTemperatures ();

        chThdSleepUntilWindowed (
            start,
            chTimeAddX (start, EMETER_PERIOD)
        );
    }
}

void emeterThreadStart (tprio_t priority)
{
#ifdef BMS_SIM
    // main calls this only after canEmeterInit succeeds, before shell startup.
    tx.started = true;
#endif
    chThdCreateStatic (emeterThreadWa, sizeof (emeterThreadWa), priority, emeterThread, NULL);
}
