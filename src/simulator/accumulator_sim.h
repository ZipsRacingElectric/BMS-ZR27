#ifndef ACCUMULATOR_SIM_H
#define ACCUMULATOR_SIM_H

#include <stdbool.h>
#include <stdint.h>

// Copy of one complete vehicle cycle. Voltages in V, temperatures in C.
// active with zero cycles means a setter is waiting for its first publication.
typedef struct {
    bool active, fault;
    unsigned limp, cycles;
    float pack, power, energy;
    float vMin, vMax, vAvg, vDelta, vAvgDelta;
    float tMin, tMax, tAvg;
    // Debounced / latched BMS results are separate from instantaneous limits.
    bool iso, selfTest, sense, uv, ov, ut, ot, imd;
    bool charging, balancing, negativeIr, positiveIr, forceClosed;
    bool vehicle, imdClosed, bmsClosed, msd, blip;
    bool belowV, aboveV, belowT, aboveT;
} SimStatus;

// Boot totals. A queued frame only confirms that the CAN driver accepted it.
typedef struct {
    bool started;
    unsigned queued, failed, invalid;
} SimEmeterStatus;

// Implemented by the existing CAN2 worker in emeter_thread.c.
SimEmeterStatus simEmeterStatus (void);

// EEPROM fields used to build the nominal half of a new profile.
typedef struct {
    bool ready;
    unsigned state, averageCount;
    float minV, maxV, minT, maxT, marginV, marginT, maxDie;
    const char* error;
} SimDiagnostics;

// Public calls below acquire peripheralMutex internally as needed.
// Never hold that mutex across shell output or a blocking CAN transmission.
SimDiagnostics simDiagnostics (void);
void simShellStart (void);
// Values are in 0.001 V or 0.001 C. NULL means the update was accepted.
const char* simSet (bool temperature, int maximum, int minimum, int band);
void simStop (void);
SimStatus simStatus (void);

// Vehicle thread only. Call simSample with peripheralMutex held.
bool simSample (void);
// Call after CAN1 processing, with peripheralMutex released.
void simPublish (void);

#endif
