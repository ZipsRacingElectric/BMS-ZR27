// Header
#include "emeter_thread.h"

// Includes 
#include "can_emeter.h"
#include "peripherals.h"

// Constants ------------------------------------------------------------------------------------------------------------------

#define EMETER_PERIOD           TIME_MS2I (100)
#define EMETER_TX_TIMEOUT       TIME_MS2I (5)
#define EMETER_MAX_AGE          TIME_MS2I (500)

// Globals --------------------------------------------------------------------------------------------------------------------

static THD_WORKING_AREA (emeterThreadWa, 512);

// Functions ------------------------------------------------------------------------------------------------------------------

static void emeterTransmitTemperatures (void)
{
    // Retrieve accumulator temperatures.
    chMtxLock (&peripheralMutex);

    float minimum = senseLineTempMin;
    float maximum = senseLineTempMax;
    float average = senseLineTempAverage;

    chMtxUnlock (&peripheralMutex);

    // Verify temperatures can be encoded as unsigned 16-bit values.
    if (!(minimum >= 0.0f && maximum <= 6553.5f &&
        average >= 0.0f && average <= 6553.5f &&
        minimum <= maximum))
        return;

    // Transmit temperatures to the E-Meter.
    if (emeterSendTemperatures (&emeter, minimum, maximum, average, EMETER_TX_TIMEOUT) != MSG_OK);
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
    chThdCreateStatic (emeterThreadWa, sizeof (emeterThreadWa), priority, emeterThread, NULL);
}