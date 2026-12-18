#ifndef ACCUMULATOR_SIM_H
#define ACCUMULATOR_SIM_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    bool active, fault;
    unsigned limp, cycles;
    float pack, power, energy, vMin, vMax, vAvg, vDelta, vAvgDelta, tMin, tMax, tAvg;
    bool iso, selfTest, sense, uv, ov, ut, ot, imd;
    bool charging, balancing, negativeIr, positiveIr, forceClosed;
    bool vehicle, imdClosed, bmsClosed, msd, blip;
    bool belowV, aboveV, belowT, aboveT;
} SimStatus;

typedef struct {
    bool ready;
    unsigned state, averageCount;
    float minV, maxV, minT, maxT, marginV, marginT, maxDie;
    const char* error;
} SimDiagnostics;

SimDiagnostics simDiagnostics (void);
void simShellStart (void);
// Values are in 0.001 V or 0.001 C. NULL means the update was accepted.
const char* simSet (bool temperature, int maximum, int minimum, int band);
void simStop (void);
SimStatus simStatus (void);

// Vehicle thread only. Call simSample with peripheralMutex held.
bool simSample (void);
void simPublish (void);

#endif
