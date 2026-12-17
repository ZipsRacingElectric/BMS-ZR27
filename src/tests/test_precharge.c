// Header
#include "test_precharge.h"

// Includes
#include "peripherals.h"
#include "peripherals/precharge.h"

// ChibiOS
#include "chprintf.h"

// Functions ------------------------------------------------

static bool checkPrecharge (BaseSequentialStream* stream,
                            const char* name,
                            float accumulatorVoltage,
                            float inverterVoltage,
                            bool negativeIrClosed,
                            bool positiveIrClosed,
                            bool expected)
{
    // Inject simulated BMS states.
    shutdownMsdTsmsClosed = negativeIrClosed;
    positiveIrEnabled = positiveIrClosed;

    // Execute production precharge logic.
    bool result = prechargeCheck (
        accumulatorVoltage,
        inverterVoltage
    );

    bool passed = (result == expected);

    // Report test result.
    chprintf (stream, "[%s] %s\r\n",
              passed ? "PASS" : "FAIL",
              name);

    if (!passed)
    {
        chprintf (stream, "Expected: %d, Actual: %d\r\n",
                  expected, result);
    }

    return passed;
}

void testPrecharge (BaseSequentialStream* stream,
                    int argc, char* argv[])
{
    (void) argv;

    if (argc != 0)
    {
        chprintf (stream, "Usage: precharge\r\n");
        return;
    }

    // Save original BMS software states.
    bool previousShutdown = shutdownMsdTsmsClosed;
    bool previousPositiveIr = positiveIrEnabled;

    unsigned int passed = 0;
    unsigned int total = 0;

    chprintf (stream, "\r\nRunning precharge tests...\r\n\r\n");

    // Test 1: Negative isolation relay open.
    total++;
    passed += checkPrecharge (
        stream, "Negative IR open",
        400.0f, 400.0f, false, false, false
    );

    // Test 2: Inverter voltage below threshold.
    total++;
    passed += checkPrecharge (
        stream, "Voltage below threshold",
        400.0f, 370.0f, true, false, false
    );

    // Test 3: Inverter voltage exactly at threshold.
    total++;
    passed += checkPrecharge (
        stream, "Voltage at threshold",
        400.0f, 380.0f, true, false, false
    );

    // Test 4: Inverter voltage above threshold.
    total++;
    passed += checkPrecharge (
        stream, "Voltage above threshold",
        400.0f, 390.0f, true, false, true
    );

    // Test 5: Precharge remains complete under load.
    total++;
    passed += checkPrecharge (
        stream, "Precharge remains latched",
        400.0f, 350.0f, true, true, true
    );

    // Test 6: Shutdown loop opens after precharge.
    total++;
    passed += checkPrecharge (
        stream, "Shutdown loop opens",
        400.0f, 400.0f, false, true, false
    );

    // Restore original BMS software states.
    shutdownMsdTsmsClosed = previousShutdown;
    positiveIrEnabled = previousPositiveIr;

    // Report test summary.
    chprintf (stream, "\r\nTests passed: %u/%u\r\n",
              passed, total);

    chprintf (stream, "%s\r\n\r\n",
              passed == total ? "ALL TESTS PASSED"
                              : "TEST FAILURE");
}